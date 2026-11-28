#!/usr/bin/env python3
"""
One-Click Reproducible Evaluation Suite for Occupancy-Aware DDG-CFMelder (AMDGPU).

Compares Baseline (unmodified O3) vs original DARM-SW (-cfmelder) vs DDG-Ours
(-cfmelder -cfmelder-b2b-mode=ddg) on AMD ROCm GPUs (default: gfx906 / Radeon VII).

Suites:
  unit       : 26 IR & CodeGen invariant regression tests (test_b2b/)
  oss        : 7 self-contained open-source scientific GPU kernels (benchmarks_oss/)
               - cholla_exact    (cholla-hydro/cholla Exact Godunov Riemann)
               - cholla_hlld     (cholla-hydro/cholla 6-wave MHD HLLD Riemann)
               - athena_hlld     (PrincetonUniversity/athena 7-way MHD HLLD)
               - su2_ausm_up     (su2code/SU2 Aerospace CFD AUSM+-up)
               - quantlib_ivol   (lballabio/QuantLib Black-76 Implied Volatility)
               - rsbench_faddeeva(HeCBench / ANL ECP RSBench Faddeeva W(z))
               - opencv_hsv_lab  (OpenCV 6-sector HSV->RGB->CIE-Lab)
  hydro_cal  : Yangtze Estuary 2D Shallow-Water Osher solver (if dataset present)
  ced        : Canny Edge Detection kernel (if IR present)
  fig7       : Original 7 CGO'22 DARM Artifact benchmarks (if suite present)
  all        : Run unit + oss + any auto-detected external suites (hydro_cal, ced, fig7)
"""

import argparse
import csv
import json
import os
import re
import shutil
import statistics
import subprocess
import sys
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent


def run_cmd(cmd, cwd=None, env=None, timeout=180, check=True):
    p = subprocess.run(
        cmd,
        cwd=str(cwd) if cwd else None,
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        timeout=timeout,
    )
    if check and p.returncode != 0:
        raise RuntimeError(
            f"Command failed (rc={p.returncode}): {' '.join(map(str, cmd))}\n"
            f"STDOUT:\n{p.stdout[-1500:]}\nSTDERR:\n{p.stderr[-1500:]}"
        )
    return p


def detect_rocm(rocm_arg):
    candidates = [rocm_arg, os.environ.get("ROCM_PATH"), "/opt/rocm-6.3.3", "/opt/rocm"]
    for c in candidates:
        if not c:
            continue
        p = Path(c)
        if (p / "lib/llvm/bin/opt").exists():
            return p, p / "lib/llvm/bin", p / "bin/hipcc"
        if (p / "llvm/bin/opt").exists():
            return p, p / "llvm/bin", p / "bin/hipcc"
    raise FileNotFoundError("Could not locate ROCm installation (pass --rocm /opt/rocm-x.y.z)")


def estimate_occ_waves(vgpr, arch="gfx906"):
    """Target-aware AMDGPU waves/SIMD occupancy estimator matching DDGB2BMelder."""
    if arch.startswith(("gfx90a", "gfx94")):
        regs, gran, max_w = 512, 8, 8
    elif arch.startswith("gfx908"):
        regs, gran, max_w = 256, 4, 8
    elif arch.startswith("gfx11"):
        regs, gran, max_w = 1536, 12, 16
    elif arch.startswith("gfx10"):
        regs, gran, max_w = 1024, 8, (20 if arch.startswith("gfx101") else 16)
    else:
        regs, gran, max_w = 256, 4, 10
    if vgpr <= 0:
        return max_w
    alloc = ((vgpr + gran - 1) // gran) * gran
    if alloc > 256 or alloc > regs:
        return 1
    return min(max_w, max(1, regs // alloc))


def parse_amdgpu_isa(asm_path, kernel_name=None, arch="gfx906"):
    s = Path(asm_path).read_text()
    if kernel_name:
        m = re.search(rf"(?ms)^{re.escape(kernel_name)}:.*?\.Lfunc_end\d+:", s)
        fn = m.group(0) if m else s
        kb = re.search(
            rf"(?ms)\.name:\s+{re.escape(kernel_name)}\b.*?(?=\n  - \.args:|\n\.\.\.)",
            s,
        )
        meta = kb.group(0) if kb else s
    else:
        fn = s
        meta = s

    vgprs = [int(x) for x in re.findall(r"\.vgpr_count:\s*(\d+)", meta)]
    sgprs = [int(x) for x in re.findall(r"\.sgpr_count:\s*(\d+)", meta)]
    spills = [int(x) for x in re.findall(r"\.private_segment_fixed_size:\s*(\d+)", meta)]
    vgpr = max(vgprs) if vgprs else 0
    sgpr = max(sgprs) if sgprs else 0
    spill = max(spills) if spills else 0
    occ = estimate_occ_waves(vgpr, arch)

    exec_ops = len(
        re.findall(
            r"\bs_(?:and_saveexec|or_b64 exec|xor_b64|mov_b64 exec|andn2_b64 exec)",
            fn,
        )
    )
    isa_insts = len([l for l in fn.splitlines() if re.match(r"^\t[a-z]", l)])
    return {
        "vgpr": vgpr,
        "sgpr": sgpr,
        "spill": spill,
        "occ": occ,
        "exec": exec_ops,
        "isa": isa_insts,
    }


def compile_hip_to_llvm12_ir(hip_src, out_ll, rocm_path, rocm_llvm, arch, hip_env):
    """Emit native LLVM 12 typed-pointer device IR using LLVM 12 clang + hip_dev_shim.h."""
    l12_clang = REPO_ROOT / "build/bin/clang"
    shim = REPO_ROOT / "benchmarks_oss/hip_dev_shim.h"
    if not l12_clang.exists():
        raise RuntimeError(f"LLVM 12 clang not found at {l12_clang} (run: ninja -C build opt clang)")
    cmd = [
        str(l12_clang),
        "-x", "hip",
        "--cuda-device-only",
        f"--offload-arch={arch}",
        "-nogpulib", "-nogpuinc",
        "-fms-extensions",
        "-O3",
        "-include", str(shim),
        "-S", "-emit-llvm",
        str(hip_src),
        "-o", str(out_ll),
    ]
    run_cmd(cmd, env=hip_env)
    # Mirror ROCm's ocml.bc FunctionAttrs: pure scalar __ocml_* math functions
    # have no cross-lane/barrier ops (noconvergent + readnone), whereas Clang's
    # opaque CUDA/HIP extern declarations conservatively tag every call
    # `convergent` before bitcode linking.
    ir = Path(out_ll).read_text()
    ocml_syms = set(re.findall(r"declare\b[^\n]*@(__ocml_\w+)\(", ir))
    if ocml_syms:
        # Remove `convergent` on pure __ocml_* call sites and decls by rewriting
        # them onto a clean `nounwind readnone` attribute group.
        used_attrs = [int(x) for x in re.findall(r"attributes #(\d+) =", ir)]
        clean_id = (max(used_attrs) + 1) if used_attrs else 99
        for sym in ocml_syms:
            ir = re.sub(rf"(declare\b[^\n]*@{re.escape(sym)}\([^\n]*?)\s+#\d+", rf"\1 #{clean_id}", ir)
            ir = re.sub(rf"(call\b[^\n]*@{re.escape(sym)}\([^\n]*?\))\s+#\d+", rf"\1 #{clean_id}", ir)
        ir += f"\nattributes #{clean_id} = {{ nounwind readnone }}\n"
        Path(out_ll).write_text(ir)


def build_hsaco_from_ir(in_ll, work_dir, tag, rocm_path, rocm_llvm, arch, link_ocml=False, extra_llc=()):
    src_ll = Path(in_ll)
    if link_ocml:
        bc_dir = rocm_path / "amdgcn/bitcode"
        isa_num = re.sub(r"[^0-9]", "", arch)
        wf64_bc = (
            "oclc_wavefrontsize64_off.bc"
            if arch.startswith(("gfx10", "gfx11"))
            else "oclc_wavefrontsize64_on.bc"
        )
        bc_libs = [
            bc_dir / "ocml.bc",
            bc_dir / "ockl.bc",
            bc_dir / "oclc_daz_opt_off.bc",
            bc_dir / "oclc_correctly_rounded_sqrt_on.bc",
            bc_dir / "oclc_finite_only_off.bc",
            bc_dir / "oclc_unsafe_math_off.bc",
            bc_dir / wf64_bc,
            bc_dir / f"oclc_isa_version_{isa_num}.bc",
        ]
        linked_bc = work_dir / f"{tag}_linked.bc"
        link_cmd = [str(rocm_llvm / "llvm-link"), str(src_ll)]
        for lib in bc_libs:
            if lib.exists():
                link_cmd += ["-only-needed", str(lib)]
        link_cmd += ["-o", str(linked_bc)]
        run_cmd(link_cmd)
        src_ll = linked_bc

    o3_ll = work_dir / f"{tag}_o3.ll"
    asm_s = work_dir / f"{tag}.s"
    obj_o = work_dir / f"{tag}.o"
    hsaco = work_dir / f"{tag}.hsaco"
    run_cmd([
        str(rocm_llvm / "opt"), "-O3",
        "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={arch}",
        str(src_ll), "-S", "-o", str(o3_ll),
    ])
    run_cmd([
        str(rocm_llvm / "llc"),
        "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={arch}", "-O3",
        *extra_llc, str(o3_ll), "-o", str(asm_s),
    ])
    run_cmd([
        str(rocm_llvm / "llc"),
        "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={arch}", "-O3",
        *extra_llc, "-filetype=obj", str(o3_ll), "-o", str(obj_o),
    ])
    run_cmd([str(rocm_llvm / "ld.lld"), "-shared", str(obj_o), "-o", str(hsaco)])
    return hsaco, asm_s


def run_suite_unit():
    n_tests = len(list((REPO_ROOT / "test_b2b").glob("*.ll")))
    print("\n" + "=" * 78)
    print(f"[SUITE: unit] Running {n_tests} IR & CodeGen Invariant Tests")
    print("=" * 78)
    p = run_cmd([sys.executable, str(REPO_ROOT / "test_b2b/verify_codegen_invariants.py")], cwd=REPO_ROOT)
    print(p.stdout.strip())
    return {"passed": True}


OSS_CASES = [
    ("cholla_exact",     "cholla_exact.hip",     "cholla_exact_kernel",     262144, 15, "Astrophysics Hydro (Cholla Exact)"),
    ("cholla_hlld",      "cholla_hlld.hip",      "cholla_hlld_kernel",      262144, 20, "Astrophysics MHD (Cholla HLLD 6-wave)"),
    ("athena_hlld",      "athena_hlld.hip",      "athena_hlld_kernel",      262144, 20, "Astrophysics MHD (Athena++ HLLD 7-way)"),
    ("su2_ausm_up",      "su2_ausm_up.hip",      "su2_ausm_up_kernel",      524288, 30, "Aerospace CFD (SU2 AUSM+-up)"),
    ("quantlib_ivol",    "quantlib_ivol.hip",    "quantlib_ivol_kernel",    524288, 25, "Quant Finance (QuantLib ImpliedVol-RS)"),
    ("rsbench_faddeeva", "rsbench_faddeeva.hip", "rsbench_faddeeva_kernel", 262144, 20, "Nuclear Reactor (RSBench Faddeeva W)"),
    ("opencv_hsv_lab",   "opencv_hsv_lab.hip",   "opencv_hsv_lab_kernel",   1048576, 40, "Vision/Graphics (OpenCV HSV->RGB->Lab)"),
]


def run_suite_oss(args, rocm_path, rocm_llvm, hipcc, hip_env, out_dir):
    print("\n" + "=" * 78)
    print(f"[SUITE: oss] Running {len(OSS_CASES)} Open-Source Scientific GPU Kernels ({args.arch}, {args.rounds} interleaved rounds)")
    print("=" * 78)
    opt_bin = REPO_ROOT / "build/bin/opt"
    oss_dir = REPO_ROOT / "benchmarks_oss"
    work = out_dir / "oss"
    work.mkdir(parents=True, exist_ok=True)

    # Compile unified GPU runner
    runner_bin = work / "runner_oss"
    run_cmd([str(hipcc), "-O3", f"--offload-arch={args.arch}", str(oss_dir / "runner_oss.cpp"), "-o", str(runner_bin)], env=hip_env)

    rows = []
    for case_id, hip_file, ksym, n_elems, iters, desc in OSS_CASES:
        cdir = work / case_id
        cdir.mkdir(parents=True, exist_ok=True)
        base_ll = cdir / "base.ll"
        sw_ll = cdir / "sw.ll"
        ddg_ll = cdir / "ddg.ll"

        compile_hip_to_llvm12_ir(oss_dir / "kernels" / hip_file, base_ll, rocm_path, rocm_llvm, args.arch, hip_env)

        # DARM-SW (original)
        t0 = time.perf_counter()
        p_sw = run_cmd([str(opt_bin), "-S", "-cfmelder", str(base_ll), "-o", str(sw_ll)], timeout=60, check=False)
        sw_ms = (time.perf_counter() - t0) * 1000.0
        sw_ok = (p_sw.returncode == 0 and sw_ll.exists())

        # DDG-Ours (100% default flags)
        t0 = time.perf_counter()
        p_ddg = run_cmd([str(opt_bin), "-S", "-cfmelder", "-cfmelder-b2b-mode=ddg", str(base_ll), "-o", str(ddg_ll)], timeout=60, check=False)
        ddg_ms = (time.perf_counter() - t0) * 1000.0
        ddg_ok = (p_ddg.returncode == 0 and ddg_ll.exists())

        base_hsaco, base_s = build_hsaco_from_ir(base_ll, cdir, "base", rocm_path, rocm_llvm, args.arch, link_ocml=True)
        isa_base = parse_amdgpu_isa(base_s, ksym, arch=args.arch)

        variant_args = [f"Base:{base_hsaco}"]
        isa_sw = None
        if sw_ok:
            try:
                sw_hsaco, sw_s = build_hsaco_from_ir(sw_ll, cdir, "sw", rocm_path, rocm_llvm, args.arch, link_ocml=True)
                isa_sw = parse_amdgpu_isa(sw_s, ksym, arch=args.arch)
                variant_args.append(f"DARM-SW:{sw_hsaco}")
            except Exception:
                sw_ok = False
        isa_ddg = None
        if ddg_ok:
            ddg_hsaco, ddg_s = build_hsaco_from_ir(ddg_ll, cdir, "ddg", rocm_path, rocm_llvm, args.arch, link_ocml=True)
            isa_ddg = parse_amdgpu_isa(ddg_s, ksym, arch=args.arch)
            variant_args.append(f"DDG-Ours:{ddg_hsaco}")

        p_run = run_cmd([str(runner_bin), case_id, str(n_elems), str(iters), str(args.rounds), *variant_args], env=hip_env)
        parsed = {}
        for line in p_run.stdout.splitlines():
            if line.startswith("RESULT "):
                parts = line.split()
                vname = parts[2]
                kv = dict(tok.split("=", 1) for tok in parts[3:])
                parsed[vname] = {k: float(v) for k, v in kv.items()}

        row = {
            "case": case_id,
            "desc": desc,
            "base_ms": parsed["Base"]["med_ms"],
            "sw_ms": parsed["DARM-SW"]["med_ms"] if "DARM-SW" in parsed else None,
            "sw_spd": parsed["DARM-SW"]["spd"] if "DARM-SW" in parsed else None,
            "sw_err": parsed["DARM-SW"]["maxRel"] if "DARM-SW" in parsed else None,
            "ddg_ms": parsed["DDG-Ours"]["med_ms"] if "DDG-Ours" in parsed else None,
            "ddg_spd": parsed["DDG-Ours"]["spd"] if "DDG-Ours" in parsed else None,
            "ddg_vs_sw": (parsed["DARM-SW"]["med_ms"] / parsed["DDG-Ours"]["med_ms"]) if ("DARM-SW" in parsed and "DDG-Ours" in parsed) else None,
            "ddg_err": parsed["DDG-Ours"]["maxRel"] if "DDG-Ours" in parsed else None,
            "compile_ddg_ms": round(ddg_ms, 1),
            "isa_base": isa_base,
            "isa_sw": isa_sw,
            "isa_ddg": isa_ddg,
        }
        rows.append(row)
        sw_str = f"{row['sw_ms']:.3f}ms ({row['sw_spd']:.3f}x)" if row["sw_ms"] else "CRASH/FAIL"
        ddg_str = f"{row['ddg_ms']:.3f}ms ({row['ddg_spd']:.3f}x)" if row["ddg_ms"] else "FAIL"
        ddg_meta = (
            f"V={isa_ddg['vgpr']:2d},ISA={isa_ddg['isa']:4d}, err={row['ddg_err']:.1e}"
            if (isa_ddg and row["ddg_err"] is not None)
            else "FAILED"
        )
        print(
            f"  {case_id:18s} | Base {row['base_ms']:.3f}ms (V={isa_base['vgpr']:2d},ISA={isa_base['isa']:4d}) | "
            f"SW {sw_str:19s} | DDG {ddg_str:19s} ({ddg_meta})"
        )
    return rows


def run_suite_ced(args, rocm_path, rocm_llvm, hipcc, hip_env, out_dir):
    ced_dir = Path(args.ced_dir)
    base_ll = ced_dir / "baseline_l12.ll"
    if not base_ll.exists():
        print(f"\n[SUITE: ced] Skipped (not found: {base_ll})")
        return None
    print("\n" + "=" * 78)
    print(f"[SUITE: ced] Canny Edge Detection ({args.arch})")
    print("=" * 78)
    opt_bin = REPO_ROOT / "build/bin/opt"
    work = out_dir / "ced"
    work.mkdir(parents=True, exist_ok=True)
    sw_ll = work / "sw.ll"
    ddg_ll = work / "ddg.ll"
    run_cmd([str(opt_bin), "-S", "-cfmelder", str(base_ll), "-o", str(sw_ll)], timeout=60)
    run_cmd([str(opt_bin), "-S", "-cfmelder", "-cfmelder-b2b-mode=ddg", str(base_ll), "-o", str(ddg_ll)], timeout=60)
    base_hsaco, base_s = build_hsaco_from_ir(base_ll, work, "base", rocm_path, rocm_llvm, args.arch)
    sw_hsaco, sw_s = build_hsaco_from_ir(sw_ll, work, "sw", rocm_path, rocm_llvm, args.arch)
    ddg_hsaco, ddg_s = build_hsaco_from_ir(ddg_ll, work, "ddg", rocm_path, rocm_llvm, args.arch)
    isa = {
        "Base": parse_amdgpu_isa(base_s, arch=args.arch),
        "DARM-SW": parse_amdgpu_isa(sw_s, arch=args.arch),
        "DDG-Ours": parse_amdgpu_isa(ddg_s, arch=args.arch),
    }
    for k, m in isa.items():
        print(f"  {k:10s} | VGPR={m['vgpr']:2d} SGPR={m['sgpr']:2d} Spill={m['spill']:2d} Occ={m['occ']} EXEC={m['exec']:2d} ISA={m['isa']:3d}")
    # Also run GPU timing harness if present in ced_dir
    bench_bin = ced_dir / "bench_ced_all"
    if bench_bin.exists():
        p = run_cmd([str(bench_bin), str(base_hsaco), str(sw_hsaco), str(ddg_hsaco)], cwd=ced_dir, env=hip_env, check=False)
        if p.returncode == 0 and p.stdout.strip():
            for line in p.stdout.strip().splitlines()[-8:]:
                print("  " + line)
    return {"isa": isa}


def run_suite_hydro_cal(args, rocm_path, rocm_llvm, hipcc, hip_env, out_dir):
    hydro_root = Path(args.hydro_cal_dir)
    orig_ll = hydro_root / "device-llvm12.ll"
    if not orig_ll.exists():
        print(f"\n[SUITE: hydro_cal] Skipped (not found: {orig_ll})")
        return None
    print("\n" + "=" * 78)
    print(f"[SUITE: hydro_cal] Yangtze Estuary 2D Shallow-Water Osher ({args.arch}, {args.rounds} interleaved rounds)")
    print("=" * 78)

    opt_bin = REPO_ROOT / "build/bin/opt"
    work = out_dir / "hydro_cal"
    work.mkdir(parents=True, exist_ok=True)

    main_o = hydro_root / "fusion/osher-fix/main-one.o"
    obj_dir = hydro_root / "fusion/osher-call-ablation/two-calls/build/CMakeFiles/hydro_cal.dir/src"
    objs = [str(p) for p in obj_dir.rglob("*.o") if "main" not in p.name and "functors" not in p.name]
    src_dir = hydro_root / "SOURCE"
    data_dir = hydro_root / "data"

    # Compile bench_fast.o on-the-fly from repository source (no /tmp dependency!)
    bfast_src = REPO_ROOT / "benchmarks_oss/hydro_cal_bench_fast.cpp"
    bfast_o = work / "bench_fast.o"
    if bfast_src.exists():
        run_cmd([
            str(hipcc), "-O3", f"-I{src_dir}/include", f"--offload-arch={args.arch}",
            "-c", str(bfast_src), "-o", str(bfast_o),
        ], env=hip_env)

    # Run DDG-Ours single-pass default flags on unmodified device-llvm12.ll
    ddg_ll = work / "ddg.ll"
    t0 = time.perf_counter()
    run_cmd([str(opt_bin), "-S", "-cfmelder", "-cfmelder-b2b-mode=ddg", str(orig_ll), "-o", str(ddg_ll)], timeout=60)
    compile_ms = (time.perf_counter() - t0) * 1000.0

    variants = [("Base", orig_ll), ("DDG-Ours", ddg_ll)]
    dp2_ll = hydro_root / "fusion/after-manual-osher.eeDDdd/dp2/final.ll"
    if dp2_ll.exists():
        variants.append(("dp2_rocm63", dp2_ll))

    built = {}
    for vname, ll_path in variants:
        vdir = work / vname
        vdir.mkdir(parents=True, exist_ok=True)
        hsaco, asm_s = build_hsaco_from_ir(ll_path, vdir, "dev", rocm_path, rocm_llvm, args.arch, link_ocml=False)
        hipfb = vdir / "device.hipfb"
        run_cmd([
            str(rocm_llvm / "clang-offload-bundler"),
            "-type=o", "-bundle-align=4096",
            f"-targets=host-x86_64-unknown-linux,hipv4-amdgcn-amd-amdhsa--{args.arch}",
            "-input=/dev/null", f"-input={hsaco}", f"-output={hipfb}",
        ])
        host_o = vdir / "host.o"
        run_cmd([
            str(hipcc), "-O3", f"-I{src_dir}/include", f"--offload-arch={args.arch}",
            "--cuda-host-only", "-Xclang", "-fcuda-include-gpubinary", "-Xclang", str(hipfb),
            "-c", str(src_dir / "src/functors.hip"), "-o", str(host_o),
        ], env=hip_env)
        exe_full = vdir / "hydro_cal"
        run_cmd([str(hipcc), "-O3", str(main_o), *objs, str(host_o), "-o", str(exe_full)], env=hip_env)
        exe_bf = None
        if bfast_o.exists():
            exe_bf = vdir / "bench_fast"
            run_cmd([str(hipcc), "-O3", str(bfast_o), *objs, str(host_o), "-o", str(exe_bf)], env=hip_env)
        # Prepare input dir
        inp = vdir / "input"
        (inp / "OUTPUT").mkdir(parents=True, exist_ok=True)
        for item in data_dir.iterdir():
            if item.name == "OUTPUT":
                continue
            dst = inp / item.name
            if not dst.exists():
                dst.symlink_to(item)
        built[vname] = {
            "exe_full": exe_full,
            "exe_bf": exe_bf,
            "vdir": vdir,
            "isa": parse_amdgpu_isa(asm_s, "_Z19CalculateFluxKernel8MeshViewii", arch=args.arch),
        }

    # Benchmark bench_fast (interleaved)
    res = {"compile_ddg_ms": round(compile_ms, 1), "variants": {}}
    vnames = list(built.keys())
    if all(built[v]["exe_bf"] for v in vnames):
        for v in vnames:
            run_cmd([str(built[v]["exe_bf"]), "input/"], cwd=built[v]["vdir"], env=hip_env)
        flux = {v: [] for v in vnames}
        step = {v: [] for v in vnames}
        for r in range(args.rounds):
            order = vnames[r % len(vnames):] + vnames[:r % len(vnames)]
            for v in order:
                p = run_cmd([str(built[v]["exe_bf"]), "input/"], cwd=built[v]["vdir"], env=hip_env)
                flux[v].append(float(re.search(r"FLUX_US=([\d.]+)", p.stdout).group(1)))
                step[v].append(float(re.search(r"STEP_US=([\d.]+)", p.stdout).group(1)))
        base_f = statistics.median(flux["Base"])
        base_s = statistics.median(step["Base"])
        for v in vnames:
            fm, sm = statistics.median(flux[v]), statistics.median(step[v])
            res["variants"][v] = {
                "flux_us": round(fm, 2),
                "flux_spd": round(base_f / fm, 3),
                "step_us": round(sm, 2),
                "step_spd": round(base_s / sm, 3),
                "isa": built[v]["isa"],
            }

    # 3-round full 1-day simulation
    comp = {v: [] for v in vnames}
    for r in range(3):
        order = vnames[r % len(vnames):] + vnames[:r % len(vnames)]
        for v in order:
            p = run_cmd([str(built[v]["exe_full"]), "input/"], cwd=built[v]["vdir"], env=hip_env)
            comp[v].append(float(re.search(r"Compute:\s*([\d.]+)\s*s", p.stdout).group(1)))
    base_c = statistics.median(comp["Base"])
    for v in vnames:
        cm = statistics.median(comp[v])
        res["variants"].setdefault(v, {"isa": built[v]["isa"]})
        res["variants"][v]["day1_s"] = round(cm, 4)
        res["variants"][v]["day1_spd"] = round(base_c / cm, 3)
        info = res["variants"][v]
        isa = info["isa"]
        print(
            f"  {v:12s} | Flux={info.get('flux_us',0):6.2f}us ({info.get('flux_spd',0):.3f}x) | "
            f"Step={info.get('step_us',0):6.2f}us ({info.get('step_spd',0):.3f}x) | "
            f"1-Day={info['day1_s']:.4f}s ({info['day1_spd']:.3f}x) | "
            f"VGPR={isa['vgpr']} SGPR={isa['sgpr']} ISA={isa['isa']}"
        )
    # Optional strict IEEE-754 (-fp-contract=off) bit-exactness check
    if args.verify_strict:
        strict_dirs = {}
        for vname, ll_path in [("Base_nc", orig_ll), ("DDG_nc", ddg_ll)]:
            vdir = work / vname
            vdir.mkdir(parents=True, exist_ok=True)
            nc_ll = vdir / "nc.ll"
            nc_ll.write_text(Path(ll_path).read_text().replace(" contract ", " "))
            hsaco, _ = build_hsaco_from_ir(nc_ll, vdir, "dev", rocm_path, rocm_llvm, args.arch, extra_llc=("-fp-contract=off",))
            hipfb = vdir / "device.hipfb"
            run_cmd([
                str(rocm_llvm / "clang-offload-bundler"), "-type=o", "-bundle-align=4096",
                f"-targets=host-x86_64-unknown-linux,hipv4-amdgcn-amd-amdhsa--{args.arch}",
                "-input=/dev/null", f"-input={hsaco}", f"-output={hipfb}",
            ])
            host_o = vdir / "host.o"
            run_cmd([
                str(hipcc), "-O3", f"-I{src_dir}/include", f"--offload-arch={args.arch}",
                "--cuda-host-only", "-Xclang", "-fcuda-include-gpubinary", "-Xclang", str(hipfb),
                "-c", str(src_dir / "src/functors.hip"), "-o", str(host_o),
            ], env=hip_env)
            exe_nc = vdir / "hydro_cal"
            run_cmd([str(hipcc), "-O3", str(main_o), *objs, str(host_o), "-o", str(exe_nc)], env=hip_env)
            inp = vdir / "input"
            (inp / "OUTPUT").mkdir(parents=True, exist_ok=True)
            for item in data_dir.iterdir():
                if item.name == "OUTPUT":
                    continue
                dst = inp / item.name
                if not dst.exists():
                    dst.symlink_to(item)
            run_cmd([str(exe_nc), "input/"], cwd=vdir, env=hip_env)
            strict_dirs[vname] = inp / "OUTPUT"
        strict_res = {}
        for fn in ("H2U2V2.OUT", "ZUV.OUT"):
            r_toks = (strict_dirs["Base_nc"] / fn).read_text().split()
            o_toks = (strict_dirs["DDG_nc"] / fn).read_text().split()
            assert len(r_toks) == len(o_toks) and len(r_toks) > 0
            diffs = sum(1 for a, b in zip(r_toks, o_toks) if a != b)
            strict_res[fn] = {"diffs": diffs, "total": len(r_toks)}
            print(f"  [STRICT -fp-contract=off] {fn}: diffs={diffs}/{len(r_toks)}")
        res["strict_verify"] = strict_res
    return res


def run_suite_fig7(args, out_dir, full_sweep=False):
    script_name = "test_b2b/run_fig7_sweep.py" if full_sweep else "test_b2b/run_all_artifacts.py"
    fig7_script = REPO_ROOT / script_name
    darm_bench = Path(args.darm_benchmarks_dir)
    if not fig7_script.exists() or not darm_bench.exists():
        print(f"\n[SUITE: fig7] Skipped (requires {darm_bench})")
        return None
    label = "Full 25-Config Paper Sweep" if full_sweep else "All 7 Original Benchmarks"
    print("\n" + "=" * 78)
    print(f"[SUITE: fig7] CGO'22 DARM Artifact Benchmarks ({label})")
    print("=" * 78)
    env = dict(os.environ)
    env.setdefault("NRUNS", "3")
    env.setdefault("OUT_ROOT", str(out_dir / "fig7_work"))
    fig7_json = out_dir / "darm_fig7_results.json"
    env.setdefault("OUT_JSON", str(fig7_json))
    env["GPU_ARCH"] = args.arch
    env["DARM_BENCHMARKS_DIR"] = str(darm_bench)
    env["LLVM12_BIN"] = str(REPO_ROOT / "build/bin")
    if args.rocm:
        env["ROCM_PATH"] = str(args.rocm)
    else:
        try:
            rocm_path, _, _ = detect_rocm(None)
            env["ROCM_PATH"] = str(rocm_path)
        except FileNotFoundError:
            pass
    p = subprocess.run(
        [sys.executable, "-u", str(fig7_script)],
        cwd=str(REPO_ROOT),
        env=env,
        timeout=2400 if full_sweep else 900,
    )
    if p.returncode != 0:
        raise RuntimeError(f"{script_name} failed with rc={p.returncode}")
    return {"completed": True, "full_sweep": full_sweep, "json": str(fig7_json) if full_sweep else None}


def main():
    ap = argparse.ArgumentParser(description="One-Click Reproducible Evaluation Suite for DDG-CFMelder")
    ap.add_argument("--suite", choices=["all", "unit", "oss", "ced", "hydro_cal", "fig7", "fig7_full"], default="all")
    ap.add_argument("--arch", default="gfx906", help="Target AMDGPU offload-arch (default: gfx906)")
    ap.add_argument("--rounds", type=int, default=15, help="Interleaved GPU timing rounds (default: 15)")
    ap.add_argument("--rocm", default=None, help="ROCm path (auto-detected if omitted)")
    ap.add_argument("--hydro-cal-dir", default="/data/home/chh/hydro-cal-hip-5211752")
    ap.add_argument("--ced-dir", default="/tmp/ced_eval")
    ap.add_argument("--darm-benchmarks-dir", default="/data/home/chh/cgo22ae-darm-benchmarks")
    ap.add_argument("--verify-strict", action="store_true", help="Also run -fp-contract=off bit-exactness check on hydro_cal")
    ap.add_argument("--plot", action="store_true", help="Generate PNG charts via scripts/plot_results.py after running")
    ap.add_argument("--out-dir", default="/tmp/ddg_cfmelder_repro")
    args = ap.parse_args()

    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    summary = {"arch": args.arch, "rounds": args.rounds}
    if args.suite in ("all", "unit"):
        summary["unit"] = run_suite_unit()

    if args.suite in ("all", "oss", "ced", "hydro_cal"):
        rocm_path, rocm_llvm, hipcc = detect_rocm(args.rocm)
        hip_env = dict(os.environ)
        hip_env["ROCM_PATH"] = str(rocm_path)
        hip_env["HIP_PLATFORM"] = "amd"

        if args.suite in ("all", "oss"):
            summary["oss"] = run_suite_oss(args, rocm_path, rocm_llvm, hipcc, hip_env, out_dir)
        if args.suite in ("all", "ced"):
            summary["ced"] = run_suite_ced(args, rocm_path, rocm_llvm, hipcc, hip_env, out_dir)
        if args.suite in ("all", "hydro_cal"):
            summary["hydro_cal"] = run_suite_hydro_cal(args, rocm_path, rocm_llvm, hipcc, hip_env, out_dir)

    if args.suite in ("all", "fig7"):
        summary["fig7"] = run_suite_fig7(args, out_dir, full_sweep=False)
    elif args.suite == "fig7_full":
        summary["fig7_full"] = run_suite_fig7(args, out_dir, full_sweep=True)

    json_out = out_dir / "results_summary.json"
    json_out.write_text(json.dumps(summary, indent=2))
    print(f"\n[DONE] Structured results written to: {json_out}")

    if "oss" in summary and summary["oss"]:
        csv_out = out_dir / "oss_results.csv"
        with open(csv_out, "w", newline="") as f:
            w = csv.writer(f)
            w.writerow(["case", "domain", "base_ms", "sw_ms", "sw_spd", "ddg_ms", "ddg_spd", "ddg_vs_sw", "ddg_maxRel", "vgpr_base", "vgpr_ddg", "isa_base", "isa_ddg"])
            for r in summary["oss"]:
                w.writerow([
                    r["case"], r["desc"], f"{r['base_ms']:.4f}",
                    f"{r['sw_ms']:.4f}" if r["sw_ms"] else "FAIL",
                    f"{r['sw_spd']:.4f}" if r["sw_spd"] else "FAIL",
                    f"{r['ddg_ms']:.4f}" if r["ddg_ms"] else "FAIL",
                    f"{r['ddg_spd']:.4f}" if r["ddg_spd"] else "FAIL",
                    f"{r['ddg_vs_sw']:.4f}" if r["ddg_vs_sw"] else "N/A",
                    f"{r['ddg_err']:.2e}" if r["ddg_err"] is not None else "N/A",
                    r["isa_base"]["vgpr"], r["isa_ddg"]["vgpr"] if r["isa_ddg"] else -1,
                    r["isa_base"]["isa"], r["isa_ddg"]["isa"] if r["isa_ddg"] else -1,
                ])
        print(f"[DONE] Open-source CSV written to:    {csv_out}")

    if args.plot:
        plot_script = REPO_ROOT / "scripts/plot_results.py"
        if plot_script.exists():
            plot_cmd = [
                sys.executable, str(plot_script),
                "--summary", str(json_out),
                "--out-dir", str(out_dir / "plots"),
            ]
            cand_fig7 = out_dir / "darm_fig7_results.json"
            if cand_fig7.exists():
                plot_cmd += ["--fig7", str(cand_fig7)]
            subprocess.run(plot_cmd, check=False)


if __name__ == "__main__":
    main()
