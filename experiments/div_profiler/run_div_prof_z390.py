#!/usr/bin/env python3
"""
Run wavefront branch divergence profiling on z390 (gfx906, ROCm 6.3.4) across
all 33 benchmark configs using the exact same runtime inputs as GPU timing runs.
"""
import argparse
import json
import os
import shlex
import subprocess
from pathlib import Path

HOME = Path.home()
ROCM = Path("/opt/rocm")
ROCM_LLVM = ROCM / "llvm/bin"
HIPCC = ROCM / "bin/hipcc"
ARCH = "gfx906"

WORK = Path("/tmp/u1d_div_prof")
IR_DIR = WORK / "ir_inst"
BUILD_DIR = WORK / "build"
BUILD_DIR.mkdir(parents=True, exist_ok=True)
HOOK_HPP = WORK / "div_prof_hook.hpp"

HIP_ENV = os.environ.copy()
HIP_ENV["ROCM_PATH"] = str(ROCM)
HIP_ENV["HIP_PATH"] = str(ROCM)


def run_cmd(cmd, cwd=None, env=None, timeout=300):
    p = subprocess.run(
        [str(c) for c in cmd], cwd=str(cwd) if cwd else None,
        env=env or HIP_ENV, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=timeout,
    )
    if p.returncode != 0:
        raise RuntimeError(f"FAIL: {cmd}\nSTDOUT:\n{p.stdout[-600:]}\nSTDERR:\n{p.stderr[-1000:]}")
    return p


def build_hsaco(in_ll, work_dir, tag, link_ocml=True):
    src_ll = Path(in_ll)
    if link_ocml:
        bc_dir = ROCM / "amdgcn/bitcode"
        bc_libs = [
            bc_dir / "ocml.bc", bc_dir / "ockl.bc",
            bc_dir / "oclc_daz_opt_off.bc", bc_dir / "oclc_correctly_rounded_sqrt_on.bc",
            bc_dir / "oclc_finite_only_off.bc", bc_dir / "oclc_unsafe_math_off.bc",
            bc_dir / "oclc_wavefrontsize64_on.bc", bc_dir / "oclc_isa_version_906.bc",
        ]
        linked_bc = work_dir / f"{tag}_linked.bc"
        cmd = [ROCM_LLVM / "llvm-link", src_ll]
        for lib in bc_libs:
            if lib.exists():
                cmd += ["-only-needed", lib]
        cmd += ["-o", linked_bc]
        run_cmd(cmd)
        src_ll = linked_bc
    o3_ll = work_dir / f"{tag}_o3.ll"
    obj_o = work_dir / f"{tag}.o"
    hsaco = work_dir / f"{tag}.hsaco"
    run_cmd([ROCM_LLVM / "opt", "-O3", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}", src_ll, "-S", "-o", o3_ll])
    run_cmd([ROCM_LLVM / "llc", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}", "-O3", "-filetype=obj", o3_ll, "-o", obj_o])
    run_cmd([ROCM_LLVM / "ld.lld", "-shared", obj_o, "-o", hsaco])
    return hsaco


def build_via_hipcc_bridge_with_hook(hipcc_cmd, bdir, dev_o):
    p_hash = run_cmd(hipcc_cmd, cwd=bdir)
    cmds = [shlex.split(line.strip()) for line in p_hash.stderr.splitlines() if line.strip().startswith('"')]
    dev_idx = next((i for i, c in enumerate(cmds) if "amdgcn-amd-amdhsa" in c and "-cc1" in c), None)
    orig_dev_o = cmds[dev_idx][cmds[dev_idx].index("-o") + 1]
    for i, c in enumerate(cmds):
        if i == dev_idx:
            continue
        new_c = [str(dev_o) if tok == orig_dev_o else tok for tok in c]
        if "-cc1" in new_c and "-fcuda-include-gpubinary" in new_c:
            new_c = new_c + ["-include", str(HOOK_HPP)]
        elif i == len(cmds) - 1 and any(tok.endswith("ld") or "lld" in tok for tok in new_c[:2]):
            new_c = new_c + ["--wrap=__hipUnregisterFatBinary"]
        run_cmd(new_c, cwd=bdir)


def parse_prof_text(txt, manifest):
    counts = {}
    for ln in txt.splitlines():
        if ln.startswith("ERROR"):
            raise RuntimeError(f"Profiler runtime error: {ln}")
        if ln.startswith("PROF "):
            _, bid, t, f, b = ln.split()
            counts[int(bid)] = (int(t), int(f), int(b))
    rows = []
    for entry in manifest:
        bid = entry["br_id"]
        only_T, only_F, both = counts.get(bid, (0, 0, 0))
        tot = only_T + only_F + both
        row = dict(entry)
        row["only_T"] = only_T
        row["only_F"] = only_F
        row["both"] = both
        row["total_wf"] = tot
        if tot > 0:
            row["p_only_T"] = round(only_T / tot, 6)
            row["p_only_F"] = round(only_F / tot, 6)
            row["p_both"] = round(both / tot, 6)
            row["p_L"] = round((only_T + both) / tot, 6)
            row["p_R"] = round((only_F + both) / tot, 6)
        else:
            row["p_only_T"] = row["p_only_F"] = row["p_both"] = row["p_L"] = row["p_R"] = None
        rows.append(row)
    return rows


def profile_oss(selected):
    cases = [
        ("athena_hlld",      262144),
        ("cholla_exact",     262144),
        ("cholla_hlld",      262144),
        ("opencv_hsv_lab",   524288),
        ("quantlib_ivol",    524288),
        ("rsbench_faddeeva", 262144),
        ("su2_ausm_up",      262144),
    ]
    out = {}
    runner = WORK / "runner_oss_prof"
    for cid, n_elems in cases:
        if selected and cid not in selected:
            continue
        cdir = BUILD_DIR / "oss" / cid
        cdir.mkdir(parents=True, exist_ok=True)
        hsaco = build_hsaco(IR_DIR / f"{cid}.inst.ll", cdir, cid, link_ocml=True)
        p = run_cmd([runner, cid, n_elems, 1, 1, f"Inst:{hsaco}"])
        manifest = json.loads((IR_DIR / f"{cid}.manifest.json").read_text())
        rows = parse_prof_text(p.stdout, manifest)
        out[cid] = rows
        nz = sum(1 for r in rows if r["total_wf"] > 0)
        print(f"  [OSS] {cid:18s}: {nz}/{len(rows)} executed branches", flush=True)
    return out


def profile_hydro(selected):
    if selected and "hydro_cal" not in selected:
        return {}
    hydro_root = HOME / "hydro-cal-hip-5211752"
    work = BUILD_DIR / "hydro_cal"
    work.mkdir(parents=True, exist_ok=True)
    obj_dir = hydro_root / "fusion/osher-call-ablation/two-calls/build/CMakeFiles/hydro_cal.dir/src"
    objs = [str(p) for p in obj_dir.rglob("*.o") if "main" not in p.name and "functors" not in p.name]
    src_dir, data_dir = hydro_root / "SOURCE", hydro_root / "data"
    bfast_o = work / "bench_fast.o"
    run_cmd([HIPCC, "-O3", f"-I{src_dir}/include", f"--offload-arch={ARCH}", "-c",
             HOME / "cgo22ae-darm-code/benchmarks_oss/hydro_cal_bench_fast.cpp", "-o", bfast_o])
    hsaco = build_hsaco(IR_DIR / "hydro_cal.inst.ll", work, "dev", link_ocml=False)
    hipfb = work / "device.hipfb"
    run_cmd([ROCM_LLVM / "clang-offload-bundler", "-type=o", "-bundle-align=4096",
             f"-targets=host-x86_64-unknown-linux,hipv4-amdgcn-amd-amdhsa--{ARCH}",
             "-input=/dev/null", f"-input={hsaco}", f"-output={hipfb}"])
    host_o = work / "host.o"
    run_cmd([HIPCC, "-O3", f"-I{src_dir}/include", f"--offload-arch={ARCH}",
             "--cuda-host-only", "-Xclang", "-fcuda-include-gpubinary", "-Xclang", hipfb,
             "-include", HOOK_HPP, "-c", src_dir / "src/functors.hip", "-o", host_o])
    exe = work / "bench_fast_prof"
    run_cmd([HIPCC, "-O3", "-Wl,--wrap=__hipUnregisterFatBinary", bfast_o, *objs, host_o, "-o", exe])
    inp = work / "input"
    (inp / "OUTPUT").mkdir(parents=True, exist_ok=True)
    for item in data_dir.iterdir():
        if item.name != "OUTPUT" and not (inp / item.name).exists():
            (inp / item.name).symlink_to(item)
    prof_out = work / "prof.txt"
    env = dict(HIP_ENV)
    env["DIV_PROF_OUT"] = str(prof_out)
    run_cmd([exe, "input/"], cwd=work, env=env)
    manifest = json.loads((IR_DIR / "hydro_cal.manifest.json").read_text())
    rows = parse_prof_text(prof_out.read_text(), manifest)
    nz = sum(1 for r in rows if r["total_wf"] > 0)
    print(f"  [HYD] {'hydro_cal':18s}: {nz}/{len(rows)} executed branches", flush=True)
    return {"hydro_cal": rows}


def profile_fig7(selected):
    cfgs = [
        ("pcm_bs32",  "PCM",  "pcm.hip.cpp",        32,  "-O3", [], []),
        ("pcm_bs64",  "PCM",  "pcm.hip.cpp",        64,  "-O3", [], []),
        ("pcm_bs128", "PCM",  "pcm.hip.cpp",        128, "-O3", [], []),
        ("pcm_bs256", "PCM",  "pcm.hip.cpp",        256, "-O3", [], []),
        ("lud_bs8",   "LUD",  "lud_kernel.hip.cpp", 8,   "-O2", [], ["-s", "4096"]),
        ("lud_bs16",  "LUD",  "lud_kernel.hip.cpp", 16,  "-O2", [], ["-s", "4096"]),
        ("lud_bs32",  "LUD",  "lud_kernel.hip.cpp", 32,  "-O2", [], ["-s", "4096"]),
        ("lud_bs64",  "LUD",  "lud_kernel.hip.cpp", 64,  "-O2", [], ["-s", "4096"]),
        ("srad_bs16", "SRAD", "srad.hip.cpp",       16,  "-O3", [], ["4096", "4096", "0", "127", "0", "127", "0.5", "2"]),
        ("srad_bs32", "SRAD", "srad.hip.cpp",       32,  "-O3", [], ["4096", "4096", "0", "127", "0", "127", "0.5", "2"]),
        ("nqu_bs64",  "NQU",  "nqueen.hip.cpp",     64,  "-O3", ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], ["-g", "15", "256"]),
        ("nqu_bs96",  "NQU",  "nqueen.hip.cpp",     96,  "-O3", ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], ["-g", "15", "256"]),
        ("nqu_bs128", "NQU",  "nqueen.hip.cpp",     128, "-O3", ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], ["-g", "15", "256"]),
        ("nqu_bs256", "NQU",  "nqueen.hip.cpp",     256, "-O3", ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], ["-g", "15", "256"]),
        ("bit_bs32",  "BIT",  "bitonic_sort.cpp",   32,  "-O3", [], []),
        ("bit_bs64",  "BIT",  "bitonic_sort.cpp",   64,  "-O3", [], []),
        ("bit_bs128", "BIT",  "bitonic_sort.cpp",   128, "-O3", [], []),
        ("bit_bs256", "BIT",  "bitonic_sort.cpp",   256, "-O3", [], []),
        ("dct_bs4",   "DCT",  "dctq.cpp",           4,   "-O3", [], []),
        ("dct_bs8",   "DCT",  "dctq.cpp",           8,   "-O3", [], []),
        ("dct_bs16",  "DCT",  "dctq.cpp",           16,  "-O3", [], []),
        ("ms_bs32",   "MS",   "mergesort.cpp",      32,  "-O3", [], []),
        ("ms_bs64",   "MS",   "mergesort.cpp",      64,  "-O3", [], []),
        ("ms_bs128",  "MS",   "mergesort.cpp",      128, "-O3", [], []),
        ("ms_bs256",  "MS",   "mergesort.cpp",      256, "-O3", [], []),
    ]
    bench_root = HOME / "cgo22ae-darm-benchmarks/benchmarks"
    out = {}
    for cid, btype, src, bs, opt_lvl, hipcc_extra, args in cfgs:
        if selected and cid not in selected:
            continue
        bdir = bench_root / btype
        cdir = BUILD_DIR / "fig7" / cid
        cdir.mkdir(parents=True, exist_ok=True)
        ll_p = IR_DIR / f"{cid}.inst.ll"
        dev_o = cdir / "dev.o"
        try:
            llc_cmd = [ROCM_LLVM / "llc", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}", "-mattr=+sramecc,-xnack", opt_lvl, "-filetype=obj", ll_p, "-o", dev_o]
            run_cmd(llc_cmd)
            exe = cdir / f"{cid}_prof"
            if btype == "LUD":
                common_o, host_o, kern_o = cdir / "common.o", cdir / "lud_host.o", cdir / "lud_kern.o"
                run_cmd(["gcc", "-O2", "-Icommon", "-c", "common/common.c", "-o", common_o], cwd=bdir)
                run_cmd([HIPCC, "-O2", f"--offload-arch={ARCH}", f"-DBLOCK_SIZE={bs}", "-Icommon", "-c", "lud.hip.cpp", "-o", host_o], cwd=bdir)
                build_via_hipcc_bridge_with_hook([HIPCC, "-###", "-O2", f"--offload-arch={ARCH}", f"-DBLOCK_SIZE={bs}", "-c", "lud_kernel.hip.cpp", "-o", kern_o], bdir, dev_o)
                run_cmd([HIPCC, "-O2", f"--offload-arch={ARCH}", "-Wl,--wrap=__hipUnregisterFatBinary", common_o, kern_o, host_o, "-o", exe, "-lm"], cwd=bdir)
            else:
                build_via_hipcc_bridge_with_hook([HIPCC, "-###", opt_lvl, f"--offload-arch={ARCH}", f"-DBLOCK_SIZE={bs}", *hipcc_extra, src, "-o", exe], bdir, dev_o)
            prof_out = cdir / "prof.txt"
            env = dict(HIP_ENV)
            env["DIV_PROF_OUT"] = str(prof_out)
            run_cmd([exe, *args], cwd=bdir, env=env, timeout=180)
            manifest = json.loads((IR_DIR / f"{cid}.manifest.json").read_text())
            rows = parse_prof_text(prof_out.read_text(), manifest)
            out[cid] = rows
            nz = sum(1 for r in rows if r["total_wf"] > 0)
            print(f"  [FIG] {cid:18s}: {nz}/{len(rows)} executed branches", flush=True)
        except Exception as e:
            print(f"  [ERR] {cid:18s}: {e}", flush=True)
            out[cid] = {"error": str(e)}
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--configs", default="")
    ap.add_argument("--out", default=str(WORK / "div_prof_all33.json"))
    args = ap.parse_args()
    sel = set(c.strip() for c in args.configs.split(",") if c.strip()) if args.configs else set()
    res = {}
    res.update(profile_oss(sel))
    res.update(profile_hydro(sel))
    res.update(profile_fig7(sel))
    Path(args.out).write_text(json.dumps(res, indent=2))
    print(f"Saved results for {len(res)} configs to {args.out}", flush=True)


if __name__ == "__main__":
    main()
