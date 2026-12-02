#!/usr/bin/env python3
"""
Collect U2a wavefront profiles (BB counts, branch counts, B2R/R2R joint counts)
on z390 (gfx906, ROCm 6.3.4) across all 33 configs for BOTH:
  - train inputs (different problem size / RNG seed / simulation day)
  - test inputs  (exact timing inputs)
Outputs per-config JSON profile files ready for `opt -darm-profile=<file>`.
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

WORK = Path("/tmp/u2a_prof")
IR_DIR = WORK / "ir_inst"
BUILD_DIR = WORK / "build"
BUILD_DIR.mkdir(parents=True, exist_ok=True)
HOOK_HPP = WORK / "u2_prof_hook.hpp"

HIP_ENV = os.environ.copy()
HIP_ENV["ROCM_PATH"] = str(ROCM)
HIP_ENV["HIP_PATH"] = str(ROCM)


def run_cmd(cmd, cwd=None, env=None, timeout=300):
    p = subprocess.run(
        [str(c) for c in cmd], cwd=str(cwd) if cwd else None,
        env=env or HIP_ENV, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=timeout,
    )
    if p.returncode != 0:
        raise RuntimeError(f"FAIL: {cmd}\nSTDOUT:\n{p.stdout[-500:]}\nSTDERR:\n{p.stderr[-900:]}")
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
            new_c = new_c + ["--wrap=__hipUnregisterFatBinary", "--wrap=srand"]
        run_cmd(new_c, cwd=bdir)


def decode_profile(slot_txt, manifest, cid, mode):
    slots = {}
    for ln in slot_txt.splitlines():
        if ln.startswith("ERROR"):
            raise RuntimeError(f"{cid}({mode}) profiler error: {ln}")
        if ln.startswith("SLOT "):
            _, idx, val = ln.split()
            slots[int(idx)] = int(val)

    bb_base = manifest["bb_base"]
    br_base = manifest["br_base"]
    j_base = manifest["joint_base"]

    funcs = {}
    for b in manifest["bbs"]:
        fn = b["fn"]
        fobj = funcs.setdefault(fn, {"bb_counts": {}, "branches": {}, "joints": {}})
        fobj["bb_counts"][b["key"]] = slots.get(bb_base + b["bb_id"], 0)

    for br in manifest["branches"]:
        fn = br["fn"]
        fobj = funcs.setdefault(fn, {"bb_counts": {}, "branches": {}, "joints": {}})
        s0 = br_base + 3 * br["br_id"]
        t = slots.get(s0, 0)
        f = slots.get(s0 + 1, 0)
        b = slots.get(s0 + 2, 0)
        fobj["branches"][br["key"]] = {
            "only_T": t, "only_F": f, "both": b,
            "T_key": br["T_key"], "F_key": br["F_key"], "cond": br["cond"],
        }
        # Also populate direct B2B joint count from branch.both!
        pk = "|".join(sorted((br["T_key"], br["F_key"])))
        if pk not in fobj["joints"]:
            fobj["joints"][pk] = b

    for j in manifest["joints"]:
        fn = j["fn"]
        fobj = funcs.setdefault(fn, {"bb_counts": {}, "branches": {}, "joints": {}})
        pk = f"{j['b1_key']}|{j['b2_key']}"
        val = slots.get(j_base + j["joint_id"], 0)
        # Clamp to min(n(b1), n(b2)) for safety against any edge effects
        n1 = fobj["bb_counts"].get(j["b1_key"], val)
        n2 = fobj["bb_counts"].get(j["b2_key"], val)
        fobj["joints"][pk] = min(val, n1, n2)

    return {"version": 1, "config": cid, "mode": mode, "functions": funcs}


def build_oss_runner():
    runner_cpp = WORK / "runner_u2_prof.cpp"
    runner_bin = WORK / "runner_u2_prof"
    src = Path("/tmp/task2_gpu_eval/runner_oss_pr.cpp").read_text()
    # Allow overriding RNG seed via OSS_PROF_SEED env var
    src = src.replace(
        "uint64_t rng = 0x123456789abcdef0ULL;",
        "uint64_t rng = 0x123456789abcdef0ULL;\n"
        "  if (const char *es = getenv(\"OSS_PROF_SEED\")) if (*es) rng = strtoull(es, nullptr, 0);",
    )
    marker = "  // Warmup"
    inject = """
  // U2a profile readout (single launch)
  {
    hipDeviceptr_t d_prof = 0;
    size_t prof_sz = 0;
    if (hipModuleGetGlobal(&d_prof, &prof_sz, vars[0].mod, "__darm_u2_prof_buf") == hipSuccess && prof_sz >= 4608 * sizeof(uint64_t)) {
      std::vector<uint64_t> h_prof(4608, 0);
      HIP_CHECK(hipMemcpyDtoH(h_prof.data(), d_prof, 4608 * sizeof(uint64_t)));
      for (int i = 0; i < 4608; ++i) {
        if (h_prof[i]) printf("SLOT %d %llu\\n", i, (unsigned long long)h_prof[i]);
      }
      return 0;
    } else {
      fprintf(stderr, "ERROR: __darm_u2_prof_buf not found!\\n");
      return 2;
    }
  }
"""
    assert marker in src
    runner_cpp.write_text(src.replace(marker, inject + "\n" + marker, 1))
    run_cmd([HIPCC, "-O2", runner_cpp, "-o", runner_bin])
    return runner_bin


def profile_oss(selected, out_train, out_test):
    runner = build_oss_runner()
    cases = [
        ("athena_hlld",      262144, 65536),
        ("cholla_exact",     262144, 65536),
        ("cholla_hlld",      262144, 65536),
        ("opencv_hsv_lab",   524288, 65536),
        ("quantlib_ivol",    524288, 65536),
        ("rsbench_faddeeva", 262144, 65536),
        ("su2_ausm_up",      262144, 65536),
    ]
    for cid, n_test, n_train in cases:
        if selected and cid not in selected:
            continue
        cdir = BUILD_DIR / "oss" / cid
        cdir.mkdir(parents=True, exist_ok=True)
        hsaco = build_hsaco(IR_DIR / f"{cid}.u2inst.ll", cdir, cid, link_ocml=True)
        man = json.loads((IR_DIR / f"{cid}.u2man.json").read_text())

        # Test input
        pt = run_cmd([runner, cid, n_test, 1, 1, f"Inst:{hsaco}"])
        prof_test = decode_profile(pt.stdout, man, cid, "test")
        (out_test / f"{cid}.prof.json").write_text(json.dumps(prof_test, indent=2))

        # Train input (smaller N + different RNG seed)
        env_tr = dict(HIP_ENV, OSS_PROF_SEED="0xdeadbeefcafebabe")
        ptr = run_cmd([runner, cid, n_train, 1, 1, f"Inst:{hsaco}"], env=env_tr)
        prof_train = decode_profile(ptr.stdout, man, cid, "train")
        (out_train / f"{cid}.prof.json").write_text(json.dumps(prof_train, indent=2))
        print(f"  [OSS] {cid:18s}: train+test OK", flush=True)


def profile_hydro(selected, out_train, out_test):
    if selected and "hydro_cal" not in selected:
        return
    hydro_root = HOME / "hydro-cal-hip-5211752"
    work = BUILD_DIR / "hydro_cal"
    work.mkdir(parents=True, exist_ok=True)
    obj_dir = hydro_root / "fusion/osher-call-ablation/two-calls/build/CMakeFiles/hydro_cal.dir/src"
    objs = [str(p) for p in obj_dir.rglob("*.o") if "main" not in p.name and "functors" not in p.name]
    src_dir, data_dir = hydro_root / "SOURCE", hydro_root / "data"

    # Build test harness (bench_fast: day=0, steps 1..450 + 400x step 450)
    bfast_o = work / "bench_fast.o"
    run_cmd([HIPCC, "-O3", f"-I{src_dir}/include", f"--offload-arch={ARCH}", "-c",
             HOME / "cgo22ae-darm-code/benchmarks_oss/hydro_cal_bench_fast.cpp", "-o", bfast_o])

    # Build train harness (distinct simulation horizon: day=2, steps 1..120!)
    train_cpp = work / "hydro_cal_train.cpp"
    train_cpp.write_text("""
#include "functors.cuh"
#include "mesh/side.hpp"
#include "mesh/cell.hpp"
#include "mesh/mesh.hpp"
#include <string>
int main(int argc, char *argv[]) {
  std::string path = argv[1];
  if (path.back() != '/') path += '/';
  MeshData mesh_data(path);
  MeshView mesh_view(mesh_data);
  hipStream_t stream;
  HIP_CHECK(hipStreamCreateWithFlags(&stream, hipStreamNonBlocking));
  for (int step = 1; step <= 120; ++step) {
    CalculateFlux(mesh_view, step, 2, stream);
    UpdateCell(mesh_view, step, 2, stream);
  }
  HIP_CHECK(hipStreamSynchronize(stream));
  return 0;
}
""")
    train_o = work / "hydro_train.o"
    run_cmd([HIPCC, "-O3", f"-I{src_dir}/include", f"--offload-arch={ARCH}", "-c", train_cpp, "-o", train_o])

    hsaco = build_hsaco(IR_DIR / "hydro_cal.u2inst.ll", work, "dev", link_ocml=False)
    hipfb = work / "device.hipfb"
    run_cmd([ROCM_LLVM / "clang-offload-bundler", "-type=o", "-bundle-align=4096",
             f"-targets=host-x86_64-unknown-linux,hipv4-amdgcn-amd-amdhsa--{ARCH}",
             "-input=/dev/null", f"-input={hsaco}", f"-output={hipfb}"])
    host_o = work / "host.o"
    run_cmd([HIPCC, "-O3", f"-I{src_dir}/include", f"--offload-arch={ARCH}",
             "--cuda-host-only", "-Xclang", "-fcuda-include-gpubinary", "-Xclang", hipfb,
             "-include", HOOK_HPP, "-c", src_dir / "src/functors.hip", "-o", host_o])

    exe_test = work / "hydro_test_prof"
    exe_train = work / "hydro_train_prof"
    run_cmd([HIPCC, "-O3", "-Wl,--wrap=__hipUnregisterFatBinary", "-Wl,--wrap=srand", bfast_o, *objs, host_o, "-o", exe_test])
    run_cmd([HIPCC, "-O3", "-Wl,--wrap=__hipUnregisterFatBinary", "-Wl,--wrap=srand", train_o, *objs, host_o, "-o", exe_train])

    inp = work / "input"
    (inp / "OUTPUT").mkdir(parents=True, exist_ok=True)
    for item in data_dir.iterdir():
        if item.name != "OUTPUT" and not (inp / item.name).exists():
            (inp / item.name).symlink_to(item)

    man = json.loads((IR_DIR / "hydro_cal.u2man.json").read_text())
    for mode, exe, odir in [("test", exe_test, out_test), ("train", exe_train, out_train)]:
        pout = work / f"prof_{mode}.txt"
        env = dict(HIP_ENV, U2_PROF_OUT=str(pout))
        run_cmd([exe, "input/"], cwd=work, env=env)
        prof = decode_profile(pout.read_text(), man, "hydro_cal", mode)
        (odir / "hydro_cal.prof.json").write_text(json.dumps(prof, indent=2))
    print("  [HYD] hydro_cal         : train+test OK", flush=True)


def profile_fig7(selected, out_train, out_test):
    # (cid, btype, src, bs, opt_lvl, hipcc_extra, test_args, train_args, use_train_srand)
    cfgs = [
        ("pcm_bs32",  "PCM",  "pcm.hip.cpp",        32,  "-O3", [], [], [], True),
        ("pcm_bs64",  "PCM",  "pcm.hip.cpp",        64,  "-O3", [], [], [], True),
        ("pcm_bs128", "PCM",  "pcm.hip.cpp",        128, "-O3", [], [], [], True),
        ("pcm_bs256", "PCM",  "pcm.hip.cpp",        256, "-O3", [], [], [], True),
        ("lud_bs8",   "LUD",  "lud_kernel.hip.cpp", 8,   "-O2", [], ["-s", "4096"], ["-s", "1024"], False),
        ("lud_bs16",  "LUD",  "lud_kernel.hip.cpp", 16,  "-O2", [], ["-s", "4096"], ["-s", "1024"], False),
        ("lud_bs32",  "LUD",  "lud_kernel.hip.cpp", 32,  "-O2", [], ["-s", "4096"], ["-s", "1024"], False),
        ("lud_bs64",  "LUD",  "lud_kernel.hip.cpp", 64,  "-O2", [], ["-s", "4096"], ["-s", "1024"], False),
        ("srad_bs16", "SRAD", "srad.hip.cpp",       16,  "-O3", [], ["4096", "4096", "0", "127", "0", "127", "0.5", "2"], ["1024", "1024", "0", "127", "0", "127", "0.3", "2"], True),
        ("srad_bs32", "SRAD", "srad.hip.cpp",       32,  "-O3", [], ["4096", "4096", "0", "127", "0", "127", "0.5", "2"], ["1024", "1024", "0", "127", "0", "127", "0.3", "2"], True),
        ("nqu_bs64",  "NQU",  "nqueen.hip.cpp",     64,  "-O3", ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], ["-g", "15", "256"], ["-g", "12", "256"], False),
        ("nqu_bs96",  "NQU",  "nqueen.hip.cpp",     96,  "-O3", ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], ["-g", "15", "288"], ["-g", "12", "288"], False),
        ("nqu_bs128", "NQU",  "nqueen.hip.cpp",     128, "-O3", ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], ["-g", "15", "256"], ["-g", "12", "256"], False),
        ("nqu_bs256", "NQU",  "nqueen.hip.cpp",     256, "-O3", ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"], ["-g", "15", "512"], ["-g", "12", "512"], False),
        ("bit_bs32",  "BIT",  "bitonic_sort.cpp",   32,  "-O3", [], [], [], True),
        ("bit_bs64",  "BIT",  "bitonic_sort.cpp",   64,  "-O3", [], [], [], True),
        ("bit_bs128", "BIT",  "bitonic_sort.cpp",   128, "-O3", [], [], [], True),
        ("bit_bs256", "BIT",  "bitonic_sort.cpp",   256, "-O3", [], [], [], True),
        ("dct_bs4",   "DCT",  "dctq.cpp",           4,   "-O3", [], [], [], True),
        ("dct_bs8",   "DCT",  "dctq.cpp",           8,   "-O3", [], [], [], True),
        ("dct_bs16",  "DCT",  "dctq.cpp",           16,  "-O3", [], [], [], True),
        ("ms_bs32",   "MS",   "mergesort.cpp",      32,  "-O3", [], [], [], True),
        ("ms_bs64",   "MS",   "mergesort.cpp",      64,  "-O3", [], [], [], True),
        ("ms_bs128",  "MS",   "mergesort.cpp",      128, "-O3", [], [], [], True),
        ("ms_bs256",  "MS",   "mergesort.cpp",      256, "-O3", [], [], [], True),
    ]
    bench_root = HOME / "cgo22ae-darm-benchmarks/benchmarks"
    for cid, btype, src, bs, opt_lvl, hipcc_extra, test_args, train_args, use_srand in cfgs:
        if selected and cid not in selected:
            continue
        bdir = bench_root / btype
        cdir = BUILD_DIR / "fig7" / cid
        cdir.mkdir(parents=True, exist_ok=True)
        ll_p = IR_DIR / f"{cid}.u2inst.ll"
        if cid == "srad_bs32":
            ll_fix = cdir / "srad_bs32.fix.ll"
            ll_fix.write_text(ll_p.read_text().replace('"1,256"', '"1,1024"'))
            ll_p = ll_fix
        dev_o = cdir / "dev.o"
        run_cmd([ROCM_LLVM / "llc", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}", "-mattr=+sramecc,-xnack", opt_lvl, "-filetype=obj", ll_p, "-o", dev_o])
        exe = cdir / f"{cid}_u2prof"
        if btype == "LUD":
            common_o, host_o, kern_o = cdir / "common.o", cdir / "lud_host.o", cdir / "lud_kern.o"
            run_cmd(["gcc", "-O2", "-Icommon", "-c", "common/common.c", "-o", common_o], cwd=bdir)
            run_cmd([HIPCC, "-O2", f"--offload-arch={ARCH}", f"-DBLOCK_SIZE={bs}", "-Icommon", "-c", "lud.hip.cpp", "-o", host_o], cwd=bdir)
            build_via_hipcc_bridge_with_hook([HIPCC, "-###", "-O2", f"--offload-arch={ARCH}", f"-DBLOCK_SIZE={bs}", "-c", "lud_kernel.hip.cpp", "-o", kern_o], bdir, dev_o)
            run_cmd([HIPCC, "-O2", f"--offload-arch={ARCH}", "-Wl,--wrap=__hipUnregisterFatBinary", "-Wl,--wrap=srand", common_o, kern_o, host_o, "-o", exe, "-lm"], cwd=bdir)
        else:
            build_via_hipcc_bridge_with_hook([HIPCC, "-###", opt_lvl, f"--offload-arch={ARCH}", f"-DBLOCK_SIZE={bs}", *hipcc_extra, src, "-o", exe], bdir, dev_o)

        man = json.loads((IR_DIR / f"{cid}.u2man.json").read_text())
        # Test run
        pout_te = cdir / "prof_test.txt"
        run_cmd([exe, *test_args], cwd=bdir, env=dict(HIP_ENV, U2_PROF_OUT=str(pout_te)), timeout=240)
        (out_test / f"{cid}.prof.json").write_text(json.dumps(decode_profile(pout_te.read_text(), man, cid, "test"), indent=2))
        # Train run
        pout_tr = cdir / "prof_train.txt"
        env_tr = dict(HIP_ENV, U2_PROF_OUT=str(pout_tr))
        if use_srand:
            env_tr["DARM_TRAIN_SRAND"] = "1337"
        run_cmd([exe, *train_args], cwd=bdir, env=env_tr, timeout=240)
        (out_train / f"{cid}.prof.json").write_text(json.dumps(decode_profile(pout_tr.read_text(), man, cid, "train"), indent=2))
        print(f"  [FIG] {cid:18s}: train+test OK", flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--configs", default="")
    args = ap.parse_args()
    sel = set(c.strip() for c in args.configs.split(",") if c.strip()) if args.configs else set()
    out_train = WORK / "profiles_train"
    out_test = WORK / "profiles_test"
    out_train.mkdir(parents=True, exist_ok=True)
    out_test.mkdir(parents=True, exist_ok=True)
    profile_oss(sel, out_train, out_test)
    profile_hydro(sel, out_train, out_test)
    profile_fig7(sel, out_train, out_test)
    print("ALL DONE!", flush=True)


if __name__ == "__main__":
    main()
