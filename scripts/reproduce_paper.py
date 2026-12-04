#!/usr/bin/env python3
"""
Unified one-command reproduction harness for the DARM-DDG v4.3 paper.

Builds all historical comparison baselines from their exact frozen git tags /
upstream artifact commit via isolated git worktrees (leaving the working tree
untouched):
  - DARM_orig : commit e9bc05403 (upstream CGO'22 artifact)
  - v2        : tag v2.0-lagrangian-stage1
  - v3        : tag v3.0-unified-pipeline
  - v40c      : tag v4.0c-candidate (v4.0 hand-written W + v4.2a canonicalization)
  - v42d      : tag v4.2d-final (measured instruction-count ablation)
  - v43       : current checkout (release/v4.3-clean / v4.3-final, cycle model)

Supports:
  --all               Build/reuse all tag binaries, run 78 unit tests, generate
                      & verify all paper comparison IRs, run determinism check
                      (and optionally run GPU evaluation if --gpu-host is given).
  --build-tags        Build/cache tag binaries via isolated git worktrees.
  --unit              Run all 78 unit tests (26 test_b2b/*.ll x 3 modes).
  --generate-ir       Emit & opt-verify all paper variants + ablations on --ir-dir.
  --check-determinism 5x sequential + 8-way parallel byte-identity check.
  --list-versions     Print exact git refs and resolved binary paths.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent

# Exact frozen git refs for every historical comparison version in the paper.
TAG_SPECS = {
    "darm_orig": {
        "ref": "e9bc05403",
        "with_highs": False,
        "fallback_paths": [Path("/tmp/darm_cgo22_orig_build/bin/opt")],
        "desc": "Upstream CGO'22 DARM artifact (Smith-Waterman)",
    },
    "v2": {
        "ref": "v2.0-lagrangian-stage1",
        "with_highs": False,
        "fallback_paths": [],
        "desc": "Stage-1 LagFlow consolidation baseline",
    },
    "v3": {
        "ref": "v3.0-unified-pipeline",
        "with_highs": True,
        "fallback_paths": [],
        "desc": "Unified TreeDP + built-in HiGHS 2-way ILP + LagFlow",
    },
    "v40c": {
        "ref": "v4.0c-candidate",
        "with_highs": True,
        "fallback_paths": [Path("/tmp/opt_v40c")],
        "desc": "Historical hand-written W + v4.2a pre-canonicalization",
    },
    "v42d": {
        "ref": "v4.2d-final",
        "with_highs": True,
        "fallback_paths": [Path("/tmp/opt_v42d")],
        "desc": "Measured gfx906 instruction-count ablation",
    },
    "v43": {
        "ref": "v4.3-final",
        "with_highs": True,
        "fallback_paths": [],
        "desc": "Frozen v4.3 release (cycles + PGO + SpillChecker)",
    },
}

CANON_FLAGS = ["-sroa", "-early-cse", "-newgvn", "-instcombine"]
MAIN_FLAGS = ["-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-region-tree-dp"]

# Per-kernel real launch workgroup sizes (blockDim) for all 32 dev configs,
# verified from benchmark host launch statements (kernel=N,...).
CONFIG_WG_SIZE = {
    "athena_hlld": "athena_hlld_kernel=256",
    "cholla_exact": "cholla_exact_kernel=256",
    "cholla_hlld": "cholla_hlld_kernel=256",
    "opencv_hsv_lab": "opencv_hsv_lab_kernel=256",
    "quantlib_ivol": "quantlib_ivol_kernel=256",
    "rsbench_faddeeva": "rsbench_faddeeva_kernel=256",
    "su2_ausm_up": "su2_ausm_up_kernel=256",
    "bit_bs32": "_ZL11bitonicSortPi=32",
    "bit_bs64": "_ZL11bitonicSortPi=64",
    "bit_bs128": "_ZL11bitonicSortPi=128",
    "bit_bs256": "_ZL11bitonicSortPi=256",
    "dct_bs4": "_Z27CUDAkernelQuantizationShortPsi=16",
    "dct_bs8": "_Z27CUDAkernelQuantizationShortPsi=64",
    "dct_bs16": "_Z27CUDAkernelQuantizationShortPsi=256",
    "lud_bs8": "_Z12lud_diagonalPfii=8,_Z13lud_perimeterPfii=16,_Z12lud_internalPfii=64",
    "lud_bs16": "_Z12lud_diagonalPfii=16,_Z13lud_perimeterPfii=32,_Z12lud_internalPfii=256",
    "lud_bs32": "_Z12lud_diagonalPfii=32,_Z13lud_perimeterPfii=64,_Z12lud_internalPfii=1024",
    "lud_bs64": "_Z12lud_diagonalPfii=64,_Z13lud_perimeterPfii=128,_Z12lud_internalPfii=1024",
    "ms_bs32": "_Z13gpu_mergesortPlS_lllP4dim3S1_=32",
    "ms_bs64": "_Z13gpu_mergesortPlS_lllP4dim3S1_=64",
    "ms_bs128": "_Z13gpu_mergesortPlS_lllP4dim3S1_=128",
    "ms_bs256": "_Z13gpu_mergesortPlS_lllP4dim3S1_=256",
    "nqu_bs64": "_Z24solve_nqueen_cuda_kerneliiPjS_S_S_i=64",
    "nqu_bs96": "_Z24solve_nqueen_cuda_kerneliiPjS_S_S_i=96",
    "nqu_bs128": "_Z24solve_nqueen_cuda_kerneliiPjS_S_S_i=128",
    "nqu_bs256": "_Z24solve_nqueen_cuda_kerneliiPjS_S_S_i=256",
    "pcm_bs32": "_Z3pcmPi=32",
    "pcm_bs64": "_Z3pcmPi=64",
    "pcm_bs128": "_Z3pcmPi=128",
    "pcm_bs256": "_Z3pcmPi=256",
    "srad_bs16": "_Z11srad_cuda_1PfS_S_S_S_S_iif=256,_Z11srad_cuda_2PfS_S_S_S_S_iiff=256",
    "srad_bs32": "_Z11srad_cuda_1PfS_S_S_S_S_iif=1024,_Z11srad_cuda_2PfS_S_S_S_S_iiff=1024",
}


def run_cmd(cmd, cwd=None, timeout=600, check=True):
    p = subprocess.run(
        [str(c) for c in cmd],
        cwd=str(cwd) if cwd else None,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        timeout=timeout,
    )
    if check and p.returncode != 0:
        raise RuntimeError(
            f"Command failed (rc={p.returncode}): {' '.join(map(str, cmd))}\n"
            f"STDERR:\n{p.stderr[-1000:]}"
        )
    return p


def cpu_jobs():
    return str(os.cpu_count() or 8)


def ensure_current_v5(build_dir: Path, rebuild: bool = False):
    opt_bin = build_dir / "bin/opt"
    llc_bin = build_dir / "bin/llc"
    if rebuild or not opt_bin.exists() or not llc_bin.exists():
        print(f"[build] Building current HEAD v5 (opt + llc) in {build_dir}...", flush=True)
        if not (build_dir / "build.ninja").exists():
            run_cmd([
                "cmake", "-S", REPO_ROOT / "llvm", "-B", build_dir, "-G", "Ninja",
                "-DCMAKE_BUILD_TYPE=Release",
                "-DLLVM_TARGETS_TO_BUILD=AMDGPU",
                "-DDARM_WITH_HIGHS=ON",
            ], timeout=600)
        run_cmd(["ninja", "-C", build_dir, f"-j{cpu_jobs()}", "opt", "llc"], timeout=1800)
    return opt_bin, llc_bin


def ensure_tag_binary(name: str, cache_dir: Path, rebuild: bool = False) -> Path:
    spec = TAG_SPECS[name]
    cached = cache_dir / f"opt_{name}"
    if cached.exists() and not rebuild:
        return cached
    if not rebuild:
        for fb in spec["fallback_paths"]:
            if fb.exists() and os.access(fb, os.X_OK):
                cache_dir.mkdir(parents=True, exist_ok=True)
                shutil.copy2(fb, cached)
                print(f"[cache] Reused {fb} -> {cached} ({spec['ref']})", flush=True)
                return cached

    cache_dir.mkdir(parents=True, exist_ok=True)
    wt_dir = cache_dir / f"wt_{name}"
    bld_dir = cache_dir / f"bld_{name}"
    if wt_dir.exists():
        run_cmd(["git", "worktree", "remove", "--force", str(wt_dir)], cwd=REPO_ROOT, check=False)
        shutil.rmtree(wt_dir, ignore_errors=True)

    print(f"[build] Checking out {spec['ref']} into isolated worktree {wt_dir}...", flush=True)
    run_cmd(["git", "worktree", "add", "--detach", str(wt_dir), spec["ref"]], cwd=REPO_ROOT)
    try:
        cmake_cmd = [
            "cmake", "-S", wt_dir / "llvm", "-B", bld_dir, "-G", "Ninja",
            "-DCMAKE_BUILD_TYPE=Release",
            "-DLLVM_TARGETS_TO_BUILD=AMDGPU",
        ]
        if spec["with_highs"]:
            cmake_cmd.append("-DDARM_WITH_HIGHS=ON")
        run_cmd(cmake_cmd, timeout=600)
        run_cmd(["ninja", "-C", bld_dir, f"-j{cpu_jobs()}", "opt"], timeout=3600)
        shutil.copy2(bld_dir / "bin/opt", cached)
        print(f"[build] Built {name} ({spec['ref']}) -> {cached}", flush=True)
    finally:
        run_cmd(["git", "worktree", "remove", "--force", str(wt_dir)], cwd=REPO_ROOT, check=False)
        shutil.rmtree(wt_dir, ignore_errors=True)
        shutil.rmtree(bld_dir, ignore_errors=True)
    return cached


def run_unit_tests(opt_v43: Path):
    lls = sorted((REPO_ROOT / "test_b2b").glob("*.ll"))
    assert lls, "No test_b2b/*.ll files found"
    modes = [
        ("builtin-ILP", ["-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-wg-size=256"]),
        ("builtin-ILP+TreeDP", ["-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-region-tree-dp", "-darm-wg-size=256"]),
        ("LagFlow", ["-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-use-builtin-ilp=false", "-darm-wg-size=256"]),
    ]
    passed = 0
    total = len(lls) * len(modes)
    for ll in lls:
        is_multi_arch = (ll.name == "22_multi_arch_occupancy_profiles.ll")
        for mname, flags in modes:
            extra = ["-darm-cost-mode=insts"] if is_multi_arch else []
            run_cmd([opt_v43] + flags + extra + ["-verify", ll, "-disable-output"], timeout=120)
            passed += 1
        if is_multi_arch:
            p = run_cmd([opt_v43, "-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-wg-size=256",
                         "-darm-cost-mode=cycles", ll, "-disable-output"], timeout=120, check=False)
            assert p.returncode != 0 and "only calibrated for gfx906" in p.stderr, (
                f"Expected non-gfx906 fatal error in cycles mode on {ll.name}, got rc={p.returncode}\n{p.stderr[-400:]}"
            )
    print(f"[unit] {passed}/{total} PASS ({len(lls)} tests x 3 modes + non-gfx906 guard check)", flush=True)


def generate_all_irs(
    ir_dir: Path,
    prof_dir: Path,
    out_dir: Path,
    bins: dict,
    opt_v43: Path,
    llc_v43: Path,
    selected_variants: list,
    jobs: int,
):
    out_ir = out_dir / "ir"
    out_log = out_dir / "logs"
    out_ir.mkdir(parents=True, exist_ok=True)
    out_log.mkdir(parents=True, exist_ok=True)

    # Support either *.Base.ll or *.ll in ir_dir (excluding hydro_cal)
    base_lls = sorted(p for p in ir_dir.glob("*.Base.ll") if not p.name.startswith("hydro_cal"))
    if not base_lls:
        base_lls = sorted(p for p in ir_dir.glob("*.ll") if not p.name.startswith("hydro_cal"))
    assert base_lls, f"No input .ll files found in {ir_dir}"

    # 1. Pre-canonicalize Base_c for all configs
    base_c_map = {}
    for ll in base_lls:
        cid = ll.name[:-len(".Base.ll")] if ll.name.endswith(".Base.ll") else ll.stem
        out_bc = out_ir / f"{cid}.Base_c.ll"
        run_cmd([opt_v43, "-S"] + CANON_FLAGS + ["-verify", ll, "-o", out_bc])
        base_c_map[cid] = (ll, out_bc)

    spill_pin = [f"-darm-spill-llc={llc_v43}", f"-darm-spill-opt={opt_v43}"]

    # Variant specs: (bin_key, uses_base_c_input, flags, needs_profile)
    # Note: v40c/v42d/v43 run pre-canonicalization internally, so they take raw Base.ll;
    # DARM_orig/v2/v3 do not have internal v4.2a canonicalization, so they take Base_c.ll.
    all_specs = {
        "DARM_orig_c":  ("darm_orig", True,  ["-cfmelder"], False),
        "v2_c":         ("v2",        True,  ["-cfmelder", "-cfmelder-b2b-mode=ddg"], False),
        "v3_c":         ("v3",        True,  MAIN_FLAGS, False),
        "v40_static_c": ("v40c",      False, MAIN_FLAGS, False),
        "v40_PGO_c":    ("v40c",      False, MAIN_FLAGS, True),
        "v42d_static":  ("v42d",      False, MAIN_FLAGS + spill_pin + ["-darm-audit-spill"], False),
        "v42d_PGO":     ("v42d",      False, MAIN_FLAGS + spill_pin + ["-darm-audit-spill"], True),
        "v43_static":   ("v43",       False, MAIN_FLAGS + spill_pin + ["-darm-cost-mode=cycles", "-darm-audit-spill"], False),
        "v43_PGO":      ("v43",       False, MAIN_FLAGS + spill_pin + ["-darm-cost-mode=cycles", "-darm-audit-spill"], True),
        "v43_insts":    ("v43",       False, MAIN_FLAGS + spill_pin + ["-darm-cost-mode=insts", "-darm-audit-spill"], False),
        "v43_lagflow":  ("v43",       False, MAIN_FLAGS + spill_pin + ["-darm-use-builtin-ilp=false", "-darm-audit-spill"], False),
        "v43_greedy":   ("v43",       False, ["-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-region-tree-dp=false"] + spill_pin + ["-darm-audit-spill"], False),
        "v43_tier_l1":  ("v43",       False, MAIN_FLAGS + spill_pin + ["-darm-global-load-tier=l1", "-darm-audit-spill"], False),
        "v43_tier_hbm": ("v43",       False, MAIN_FLAGS + spill_pin + ["-darm-global-load-tier=hbm", "-darm-audit-spill"], False),
        "v5_main":      ("v5",        False, MAIN_FLAGS + ["-darm-cost-mode=cycles", "-darm-audit-occ"], False),
        "v5_insts":     ("v5",        False, MAIN_FLAGS + ["-darm-cost-mode=insts", "-darm-audit-occ"], False),
        "v5_lagflow":   ("v5",        False, MAIN_FLAGS + ["-darm-use-builtin-ilp=false", "-darm-audit-occ"], False),
        "v5_greedy":    ("v5",        False, ["-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-region-tree-dp=false", "-darm-audit-occ"], False),
        "v5_tier_l1":   ("v5",        False, MAIN_FLAGS + ["-darm-global-load-tier=l1", "-darm-audit-occ"], False),
        "v5_tier_hbm":  ("v5",        False, MAIN_FLAGS + ["-darm-global-load-tier=hbm", "-darm-audit-occ"], False),
    }

    active_variants = selected_variants or [
        "DARM_orig_c", "v2_c", "v3_c", "v40_static_c", "v40_PGO_c",
        "v42d_static", "v42d_PGO", "v43_static", "v43_PGO",
        "v43_insts", "v43_lagflow", "v43_greedy",
        "v5_main", "v5_insts", "v5_lagflow", "v5_greedy",
    ]

    def run_task(cid, vname):
        bkey, use_bc, vflags, need_pgo = all_specs[vname]
        if bkey not in bins:
            return {"config": cid, "variant": vname, "status": "SKIP(no_bin)"}
        raw_ll, bc_ll = base_c_map[cid]
        in_ll = bc_ll if use_bc else raw_ll
        extra = ["-run-cfmelding-on-function=mergesort", "-simplifycfg"] if cid.startswith("ms_") else []
        if bkey == "v5" and cid in CONFIG_WG_SIZE:
            extra = extra + [f"-darm-wg-size={CONFIG_WG_SIZE[cid]}"]
        pgo_flags = []
        if need_pgo:
            pf = prof_dir / f"{cid}.prof.json"
            if not pf.exists():
                return {"config": cid, "variant": vname, "status": "SKIP(no_prof)"}
            pgo_flags = [f"-darm-profile={pf}"]

        out_ll = out_ir / f"{cid}.{vname}.ll"
        log_f = out_log / f"{cid}.{vname}.log"
        cmd = [bins[bkey], "-S"] + vflags + pgo_flags + extra + [in_ll, "-o", out_ll]
        t0 = time.perf_counter()
        try:
            p = subprocess.run(
                [str(c) for c in cmd],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                timeout=180,
            )
            dt = time.perf_counter() - t0
            log_txt = (p.stdout or "") + "\n" + (p.stderr or "")
            log_f.write_text(log_txt)
            if p.returncode != 0:
                out_ll.unlink(missing_ok=True)
                return {"config": cid, "variant": vname, "status": f"FAIL(rc={p.returncode})", "wall_s": dt}
        except subprocess.TimeoutExpired:
            dt = time.perf_counter() - t0
            out_ll.unlink(missing_ok=True)
            return {"config": cid, "variant": vname, "status": "TIMEOUT", "wall_s": dt}

        pv = subprocess.run(
            [str(opt_v43), "-verify", "-disable-output", str(out_ll)],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        ver = "PASS" if pv.returncode == 0 else f"FAIL({pv.returncode})"
        sha12 = hashlib.sha256(out_ll.read_bytes()).hexdigest()[:12]
        llc_ms = sum(float(m) for m in re.findall(r"\bms=([0-9.]+)", log_txt))
        return {
            "config": cid,
            "variant": vname,
            "status": "OK",
            "verify": ver,
            "wall_s": round(dt, 4),
            "llc_s": round(llc_ms / 1000.0, 4),
            "sha12": sha12,
        }

    records = []
    work = [(cid, v) for cid in sorted(base_c_map) for v in active_variants]
    with ThreadPoolExecutor(max_workers=jobs) as ex:
        futs = [ex.submit(run_task, cid, v) for cid, v in work]
        for fut in as_completed(futs):
            records.append(fut.result())

    records.sort(key=lambda r: (r["variant"], r["config"]))
    summary_path = out_dir / "compile_summary.json"
    summary_path.write_text(json.dumps(records, indent=2))

    # Print concise per-variant summary
    print(f"\n[generate-ir] Summary across {len(base_c_map)} configs -> {summary_path}", flush=True)
    for v in active_variants:
        vr = [r for r in records if r["variant"] == v]
        ok = sum(1 for r in vr if r["status"] == "OK" and r.get("verify") == "PASS")
        fail = sum(1 for r in vr if r["status"].startswith("FAIL") or r["status"] == "TIMEOUT")
        tot_w = sum(r.get("wall_s", 0.0) for r in vr)
        tot_l = sum(r.get("llc_s", 0.0) for r in vr)
        print(f"  {v:14s}: {ok:2d}/{len(vr):2d} OK+verify  fail/to={fail}  wall={tot_w:6.2f}s  llc={tot_l:6.2f}s", flush=True)


def check_determinism(opt_v43: Path, ir_dir: Path):
    base_lls = sorted(p for p in ir_dir.glob("*.Base.ll") if not p.name.startswith("hydro_cal"))
    if not base_lls:
        base_lls = sorted((REPO_ROOT / "test_b2b").glob("*.ll"))[:8]
    sample = base_lls[:8]

    def run_hash(ll: Path):
        cid = ll.name[:-len(".Base.ll")] if ll.name.endswith(".Base.ll") else ll.stem
        ex = ["-run-cfmelding-on-function=mergesort", "-simplifycfg"] if cid.startswith("ms_") else []
        wg = CONFIG_WG_SIZE.get(cid, 256)
        ex = ex + [f"-darm-wg-size={wg}"]
        with tempfile.NamedTemporaryFile(suffix=".ll", delete=False) as tf:
            out = tf.name
        try:
            run_cmd([opt_v43, "-S"] + MAIN_FLAGS + ex + ["-verify", ll, "-o", out])
            return hashlib.sha256(Path(out).read_bytes()).hexdigest()
        finally:
            Path(out).unlink(missing_ok=True)

    refs = {}
    for ll in sample:
        hs = [run_hash(ll) for _ in range(5)]
        assert len(set(hs)) == 1, f"Sequential nondeterminism on {ll.name}"
        refs[ll] = hs[0]
    for w in range(5):
        with ThreadPoolExecutor(max_workers=8) as ex:
            futs = {ex.submit(run_hash, ll): ll for ll in sample}
            for fut in as_completed(futs):
                ll = futs[fut]
                assert fut.result() == refs[ll], f"Parallel nondeterminism wave {w} on {ll.name}"
    print(f"[determinism] PASS: 5x sequential + 5x 8-way parallel on {len(sample)} IRs (100% byte-identical)", flush=True)


def main():
    ap = argparse.ArgumentParser(description="One-command reproduction harness for DARM-DDG v4.3 paper.")
    ap.add_argument("--all", action="store_true", help="Run build-tags, unit, generate-ir (if --ir-dir), determinism")
    ap.add_argument("--build-tags", action="store_true", help="Build/cache opt binaries for all paper git tags")
    ap.add_argument("--rebuild", action="store_true", help="Force clean rebuild of tag binaries")
    ap.add_argument("--unit", action="store_true", help="Run all 78 unit tests")
    ap.add_argument("--generate-ir", action="store_true", help="Emit and verify all paper comparison IRs")
    ap.add_argument("--check-determinism", action="store_true", help="Run 5x sequential + 8-way parallel check")
    ap.add_argument("--list-versions", action="store_true", help="List frozen git refs and exit")
    ap.add_argument("--build-dir", type=Path, default=REPO_ROOT / "build")
    ap.add_argument("--cache-dir", type=Path, default=Path("/tmp/darm_paper_tag_bins"))
    ap.add_argument("--ir-dir", type=Path, default=None, help="Directory of *.Base.ll benchmark inputs")
    ap.add_argument("--prof-dir", type=Path, default=REPO_ROOT / "experiments/div_profiler/profiles_train")
    ap.add_argument("--out-dir", type=Path, default=Path("/tmp/darm_paper_repro_out"))
    ap.add_argument("--tags", nargs="*", default=None, help="Subset of tags to build (default: all)")
    ap.add_argument("--variants", nargs="*", default=None, help="Subset of variants for --generate-ir")
    ap.add_argument("--jobs", type=int, default=8)
    args = ap.parse_args()

    if args.list_versions:
        print("Paper reproduction versions (frozen git refs + HEAD):")
        for k, s in TAG_SPECS.items():
            print(f"  {k:10s} -> {s['ref']:26s} (HiGHS={s['with_highs']}) : {s['desc']}")
        print(f"  {'v5':10s} -> {'HEAD (exp/v5-core)':26s} (HiGHS=True)  : Simplified core method (cycles, production ROCm O_f)")
        return

    if not any([args.all, args.build_tags, args.unit, args.generate_ir, args.check_determinism]):
        ap.print_help()
        return

    opt_v5, llc_v5 = ensure_current_v5(args.build_dir, rebuild=args.rebuild)
    bins = {"v5": opt_v5}

    if args.all or args.build_tags:
        want = args.tags or list(TAG_SPECS.keys())
        for name in want:
            bins[name] = ensure_tag_binary(name, args.cache_dir, rebuild=args.rebuild)
    else:
        for name, spec in TAG_SPECS.items():
            c = args.cache_dir / f"opt_{name}"
            if c.exists():
                bins[name] = c
            else:
                for fb in spec["fallback_paths"]:
                    if fb.exists():
                        bins[name] = fb
                        break

    if args.all or args.unit:
        run_unit_tests(opt_v5)

    if args.all or args.generate_ir:
        if args.ir_dir is None:
            print("[generate-ir] Skipped (--ir-dir not provided).", flush=True)
        else:
            generate_all_irs(
                args.ir_dir, args.prof_dir, args.out_dir, bins,
                opt_v5, llc_v5, args.variants, args.jobs,
            )

    if args.all or args.check_determinism:
        check_determinism(opt_v5, args.ir_dir or (REPO_ROOT / "test_b2b"))


if __name__ == "__main__":
    main()
