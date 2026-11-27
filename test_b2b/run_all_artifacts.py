#!/usr/bin/env python3
"""Run all 7 CGO 2022 DARM Artifact Benchmarks on ROCm 6.3.3 (AMD Radeon VII / gfx906)
comparing Baseline vs BranchFusion (BF) vs DARM-SW vs DDG-B2B."""

import os
import re
import shlex
import statistics
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LLVM12 = os.environ.get("LLVM12_BIN", os.path.join(REPO_ROOT, "build/bin"))
ROCM = os.environ.get(
    "ROCM_PATH",
    "/opt/rocm-6.3.3" if os.path.exists("/opt/rocm-6.3.3") else "/opt/rocm",
)
ROCM_LLVM = (
    f"{ROCM}/lib/llvm/bin"
    if os.path.exists(f"{ROCM}/lib/llvm/bin/llc")
    else f"{ROCM}/llvm/bin"
)
DARM_BENCH_DIR = os.environ.get(
    "DARM_BENCHMARKS_DIR", "/data/home/chh/cgo22ae-darm-benchmarks"
)
BENCH_ROOT = os.path.join(DARM_BENCH_DIR, "benchmarks")
_default_shim = os.path.join(DARM_BENCH_DIR, "hip_dev_shim.h")
SHIM = (
    _default_shim
    if os.path.exists(_default_shim)
    else os.path.join(REPO_ROOT, "benchmarks_oss/hip_dev_shim.h")
)
ARCH = os.environ.get("GPU_ARCH", "gfx906")
OUT_ROOT = os.environ.get("OUT_ROOT", "/tmp/darm_artifact_eval")
NRUNS = int(os.environ.get("NRUNS", "5"))


def run(cmd, cwd=None, check=True):
    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if check and p.returncode != 0:
        raise RuntimeError(f"CMD FAILED: {cmd}\nSTDOUT:\n{p.stdout[-1500:]}\nSTDERR:\n{p.stderr[-1500:]}")
    return p


def parse_isa_metrics(isa_text):
    vgprs = [int(x) for x in re.findall(r"\.amdhsa_next_free_vgpr\s+(\d+)", isa_text)]
    sgprs = [int(x) for x in re.findall(r"\.amdhsa_next_free_sgpr\s+(\d+)", isa_text)]
    spills = [int(x) for x in re.findall(r"\.amdhsa_private_segment_fixed_size\s+(\d+)", isa_text)]
    vgpr = max(vgprs) if vgprs else 0
    sgpr = max(sgprs) if sgprs else 0
    spill = max(spills) if spills else 0

    exec_ops = 0
    cndmask = 0
    vmem = 0
    total_isa = 0
    in_code = False
    for line in isa_text.splitlines():
        s = line.strip()
        if s.startswith(".type") and "@function" in s:
            in_code = True
            continue
        if s.startswith(".Lfunc_end"):
            in_code = False
            continue
        if not in_code or not s or s.startswith(";") or s.startswith(".") or s.endswith(":"):
            continue
        instr = s.split(";")[0].strip()
        if not instr:
            continue
        op = instr.split()[0]
        total_isa += 1
        if "exec" in instr and op.startswith(
            ("s_and_saveexec", "s_or_b64", "s_or_b32", "s_xor_b64", "s_xor_b32", "s_andn2_b64", "s_andn2_b32")
        ):
            exec_ops += 1
        if op.startswith("v_cndmask"):
            cndmask += 1
        if op.startswith(
            ("global_load", "global_store", "flat_load", "flat_store", "buffer_load", "buffer_store")
        ):
            vmem += 1
    return {"vgpr": vgpr, "sgpr": sgpr, "spill": spill, "exec": exec_ops, "mask": cndmask, "vmem": vmem, "isa": total_isa}


def parse_cfmelder_stats(stderr_text):
    def get_stat(pattern):
        m = re.search(pattern, stderr_text)
        return int(m.group(1)) if m else 0
    total = get_stat(r"(\d+)\s+cfmelder\s+-\s+Number of profitable meldings performed")
    b2b = get_stat(r"(\d+)\s+cfmelder\s+-\s+Number of profitable basic block to basic block meldings")
    b2r = get_stat(r"(\d+)\s+cfmelder\s+-\s+Number of profitable basic block to region meldings")
    r2r = get_stat(r"(\d+)\s+cfmelder\s+-\s+Number of profitable region to region meldings")
    return {"meld": total, "b2b": b2b, "b2r": b2r, "r2r": r2r}


def extract_device_src(bench_name, bdir):
    if bench_name == "BIT":
        src = open(f"{bdir}/bitonic_sort.cpp").read()
        return re.sub(r"#include\s*<[^>]+>\s*\n", "", src.split("void initialize_data")[0])
    elif bench_name == "PCM":
        src = open(f"{bdir}/pcm.hip.cpp").read()
        return re.sub(r"#include\s*<[^>]+>\s*\n", "", src.split("bool check_sort")[0])
    elif bench_name == "DCT":
        src = open(f"{bdir}/dctq.cpp").read()
        return re.sub(r"#include\s*<[^>]+>\s*\n", "", src.split("void init_data")[0])
    elif bench_name == "MS":
        src = open(f"{bdir}/mergesort.cpp").read()
        dev = "#define min(a, b) ((a) < (b) ? (a) : (b))\n" + src.split("// GPU helper function")[1]
        return dev
    elif bench_name == "LUD":
        src = open(f"{bdir}/lud_kernel.hip.cpp").read()
        dev = src.split("void lud_cuda")[0]
        dev = re.sub(r'#include\s*[<"].*hip_runtime\.h[>"]\s*\n', "", dev)
        dev = re.sub(r"#include\s*<[^>]+>\s*\n", "", dev)
        return dev
    elif bench_name == "NQU":
        src = open(f"{bdir}/nqueen.hip.cpp").read()
        body = src.split("__global__ void solve_nqueen_cuda_kernel")[1].split("long long solve_nqueen_cuda")[0]
        return (
            "#ifndef BLOCK_SIZE\n#define BLOCK_SIZE 64\n#endif\n"
            "#define THREAD_NUM BLOCK_SIZE\n"
            "__global__ void solve_nqueen_cuda_kernel" + body
        )
    elif bench_name == "SRAD":
        src = open(f"{bdir}/srad_kernel.cu").read()
        dev = re.sub(r"#include\s*<[^>]+>\s*\n", "", src)
        return dev
    raise ValueError(bench_name)


def compile_device_ir_and_obj(bench_name, bdir, dev_src_code, defs, extra_inc, mode, opt_flags, opt_level="-O3", use_ms_o0_pipeline=False):
    tmp = f"{OUT_ROOT}/{bench_name}_{mode}"
    os.makedirs(tmp, exist_ok=True)
    dev_src = f"{tmp}/dev.hip"
    open(dev_src, "w").write(dev_src_code)

    dev_ll = f"{tmp}/dev.ll"
    if use_ms_o0_pipeline:
        clang_opt = ["-O0", "-Xclang", "-disable-O0-optnone"]
    else:
        clang_opt = [opt_level]

    clang_cmd = (
        [
            f"{LLVM12}/clang", "-x", "hip", "--cuda-device-only", f"--offload-arch={ARCH}",
            "-nogpulib", "-nogpuinc", "-fms-extensions",
        ]
        + clang_opt
        + ["-include", SHIM, "-I", bdir]
        + extra_inc
        + defs
        + ["-S", "-emit-llvm", dev_src, "-o", dev_ll]
    )
    run(clang_cmd, cwd=bdir)

    opt_ll = f"{tmp}/after.ll"
    if use_ms_o0_pipeline:
        if opt_flags:
            full_opt = ["-gvn", "-mem2reg"] + opt_flags + ["-run-cfmelding-on-function=mergesort", "-simplifycfg"]
        else:
            full_opt = ["-gvn", "-mem2reg", "-simplifycfg"]
    else:
        full_opt = opt_flags

    p_opt = run([f"{LLVM12}/opt", "-S"] + full_opt + ["-verify", dev_ll, "-o", opt_ll])
    stats = parse_cfmelder_stats(p_opt.stderr)

    dev_o = f"{tmp}/dev.o"
    dev_s = f"{tmp}/dev.s"
    llc_base = [
        f"{ROCM_LLVM}/llc", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}",
    ]
    if ARCH.startswith("gfx9"):
        llc_base.append("-mattr=+sramecc,-xnack")
    llc_base.append(opt_level)
    run(llc_base + ["-filetype=obj", opt_ll, "-o", dev_o])
    run(llc_base + ["-filetype=asm", opt_ll, "-o", dev_s])
    isa = parse_isa_metrics(open(dev_s).read())
    return tmp, dev_o, stats, isa


def build_via_hipcc_bridge(hipcc_cmd, bdir, dev_o):
    p_hash = run(hipcc_cmd, cwd=bdir)
    cmds = [shlex.split(line.strip()) for line in p_hash.stderr.splitlines() if line.strip().startswith('"')]
    dev_idx = None
    for i, c in enumerate(cmds):
        if "amdgcn-amd-amdhsa" in c and "-cc1" in c:
            dev_idx = i
            break
    if dev_idx is None:
        raise RuntimeError(f"Could not find device cc1 command in hipcc -###:\n{p_hash.stderr}")
    orig_dev_o = cmds[dev_idx][cmds[dev_idx].index("-o") + 1]
    for i, c in enumerate(cmds):
        if i == dev_idx:
            continue
        c2 = [dev_o if tok == orig_dev_o else tok for tok in c]
        run(c2, cwd=bdir)


def parse_time_ms(bench_name, output):
    if bench_name in ("BIT", "PCM", "DCT", "MS", "SRAD"):
        m = re.search(r"execution time\s*=\s*([0-9.]+)", output)
        if m:
            return float(m.group(1))
        nums = re.findall(r"([0-9]+\.[0-9]+)", output)
        if nums:
            return float(nums[-1])
    elif bench_name == "LUD":
        m = re.search(r"Time consumed\(ms\):\s*([0-9.]+)", output)
        if m:
            return float(m.group(1))
    elif bench_name == "NQU":
        m = re.search(r"GPU:.*time\s*=\s*([0-9.]+)\s*msec", output)
        if m:
            return float(m.group(1))
    raise RuntimeError(f"Cannot parse time for {bench_name} from:\n{output}")


def check_correctness(bench_name, output):
    if "FAIL" in output or "MISMATCH" in output:
        return False
    if bench_name == "NQU" and "15 queen = 2279184" not in output:
        return False
    return True


def build_benchmark(cfg, mode, opt_flags):
    name = cfg["name"]
    bdir = f"{BENCH_ROOT}/{name}"
    dev_code = extract_device_src(name, bdir)
    defs = [f"-DBLOCK_SIZE={cfg['block_size']}"] + cfg.get("extra_defs", [])
    extra_inc = cfg.get("extra_inc", [])
    opt_lvl = cfg.get("opt_level", "-O3")
    tmp, dev_o, stats, isa = compile_device_ir_and_obj(
        name, bdir, dev_code, defs, extra_inc, mode, opt_flags, opt_lvl,
        use_ms_o0_pipeline=(name == "MS"),
    )
    exe = f"{tmp}/{name.lower()}_{mode}"

    if name == "LUD":
        common_o = f"{tmp}/common.o"
        host_o = f"{tmp}/lud_host.o"
        kern_o = f"{tmp}/lud_kern.o"
        run(["gcc", "-O2", "-Icommon", "-c", "common/common.c", "-o", common_o], cwd=bdir)
        run(
            [f"{ROCM}/bin/hipcc", "-O2", f"--offload-arch={ARCH}", f"-DBLOCK_SIZE={cfg['block_size']}", "-Icommon", "-c", "lud.hip.cpp", "-o", host_o],
            cwd=bdir,
        )
        hipcc_cmd = [
            f"{ROCM}/bin/hipcc", "-###", "-O2", f"--offload-arch={ARCH}",
            f"-DBLOCK_SIZE={cfg['block_size']}", "-c", "lud_kernel.hip.cpp", "-o", kern_o,
        ]
        build_via_hipcc_bridge(hipcc_cmd, bdir, dev_o)
        run(
            [f"{ROCM}/bin/hipcc", "-O2", f"--offload-arch={ARCH}", common_o, kern_o, host_o, "-o", exe, "-lm"],
            cwd=bdir,
        )
    else:
        hipcc_cmd = (
            [f"{ROCM}/bin/hipcc", "-###", opt_lvl, f"--offload-arch={ARCH}", f"-DBLOCK_SIZE={cfg['block_size']}"]
            + cfg.get("hipcc_extra", [])
            + [cfg["src"], "-o", exe]
        )
        build_via_hipcc_bridge(hipcc_cmd, bdir, dev_o)

    return exe, stats, isa


def main():
    os.makedirs(OUT_ROOT, exist_ok=True)

    benchmarks = [
        {"name": "BIT",  "src": "bitonic_sort.cpp",  "block_size": 64, "args": []},
        {"name": "PCM",  "src": "pcm.hip.cpp",       "block_size": 64, "args": []},
        {"name": "DCT",  "src": "dctq.cpp",          "block_size": 8,  "args": []},
        {"name": "MS",   "src": "mergesort.cpp",     "block_size": 64, "args": []},
        {"name": "LUD",  "src": "lud_kernel.hip.cpp","block_size": 16, "opt_level": "-O2", "args": ["-s", "4096"]},
        {"name": "NQU",  "src": "nqueen.hip.cpp",    "block_size": 64, "hipcc_extra": ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], "args": ["-g", "15"]},
        {"name": "SRAD", "src": "srad.hip.cpp",      "block_size": 16, "args": ["4096", "4096", "0", "127", "0", "127", "0.5", "2"]},
    ]

    if len(sys.argv) > 1:
        want = set(sys.argv[1:])
        benchmarks = [b for b in benchmarks if b["name"] in want]

    modes = [
        ("Base",    []),
        ("BF",      ["-cfmelder", "--run-branch-fusion-only", "-stats"]),
        ("DARM-SW", ["-cfmelder", "-cfmelder-b2b-mode=sw", "--cf-merging-similarity-threshold=0.2", "-stats"]),
        ("DDG-B2B", ["-cfmelder", "-cfmelder-b2b-mode=ddg", "--cf-merging-similarity-threshold=0.2", "-stats"]),
    ]

    print(f"=== CGO'22 DARM Artifact Full Evaluation ({ARCH}, median of {NRUNS} runs) ===\n")
    hdr = (
        f"{'Bench':<6} {'BS':>3} {'Mode':<8} | "
        f"{'Meld':>4} {'B2B':>3} {'R2R':>3} {'B2R':>3} | "
        f"{'VGPR':>4} {'SGPR':>4} {'Spill':>5} {'EXEC':>4} {'Mask':>4} {'VMEM':>4} {'ISA':>5} | "
        f"{'Time(ms)':>9} {'vsBase':>7} {'vsSW':>7} {'Check':>5}"
    )
    print(hdr)
    print("-" * len(hdr))

    for cfg in benchmarks:
        bdir = f"{BENCH_ROOT}/{cfg['name']}"
        base_t = None
        sw_t = None
        for mname, flags in modes:
            try:
                exe, st, isa = build_benchmark(cfg, mname, flags)
                times = []
                ok = True
                run([exe] + cfg["args"], cwd=bdir)  # warmup
                for _ in range(NRUNS):
                    p = run([exe] + cfg["args"], cwd=bdir)
                    if not check_correctness(cfg["name"], p.stdout):
                        ok = False
                    times.append(parse_time_ms(cfg["name"], p.stdout))
                med_t = statistics.median(times)
                if mname == "Base":
                    base_t = med_t
                if mname == "DARM-SW":
                    sw_t = med_t
                sp_base = f"{base_t / med_t:.3f}x" if base_t and med_t > 0 else "  -  "
                sp_sw = f"{sw_t / med_t:.3f}x" if sw_t and med_t > 0 else "  -  "
                print(
                    f"{cfg['name']:<6} {cfg['block_size']:>3} {mname:<8} | "
                    f"{st['meld']:>4} {st['b2b']:>3} {st['r2r']:>3} {st['b2r']:>3} | "
                    f"{isa['vgpr']:>4} {isa['sgpr']:>4} {isa['spill']:>5} {isa['exec']:>4} {isa['mask']:>4} {isa['vmem']:>4} {isa['isa']:>5} | "
                    f"{med_t:>9.3f} {sp_base:>7} {sp_sw:>7} {'PASS' if ok else 'FAIL':>5}",
                    flush=True,
                )
            except Exception as e:
                first_err = str(e).splitlines()
                msg = first_err[0]
                if len(first_err) > 1:
                    msg += " :: " + first_err[-1]
                print(f"{cfg['name']:<6} {cfg['block_size']:>3} {mname:<8} | ERROR: {msg}", flush=True)
        print("-" * len(hdr), flush=True)


if __name__ == "__main__":
    main()
