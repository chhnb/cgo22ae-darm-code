#!/usr/bin/env python3
"""Table 2: Reproduce all 10 Native Open-Source GPU Benchmarks (Base vs DARM vs Ours)."""
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import argparse
import csv
import fcntl
import hashlib
import json
import math
import os
import re
import runpy
import statistics
import subprocess
import time

SCRIPT_DIR = Path(__file__).resolve().parent
BENCH_DIR = SCRIPT_DIR / "benchmarks"
GCC14_FIX = SCRIPT_DIR / "gcc14_fix.h"

# 6 frozen-IR / fixture cases from results-root (2026-12-05-release & 2026-12-06-v702-ab-rerun)
FROZEN_SPECS = [
    # (display_name, cfg_id, kernel_sym, runner_kind, darm_no_rep, source_label)
    ("TPACF",            "OOD_TPACF",        "ACFKernel",                                     "tpacf",  False, "HeCBench tpacf-hip"),
    ("vLLM_quant",       "OOD_vLLM",         "cache_eval",                                    "replay", True,  "vllm-project/vllm (KV-Cache FP4, 64K)"),
    ("cholla_exact",     "cholla_exact",     "cholla_exact_kernel",                           "oss",    False, "cholla-hydro/cholla exact"),
    ("rsbench_faddeeva", "rsbench_faddeeva", "rsbench_faddeeva_kernel",                       "oss",    False, "HeCBench rsbench-hip"),
    ("HLLD",             "OOD_HLLD",         "_ZN3mhd26Calculate_HLLD_Fluxes_CUDAEPKdS1_S1_Pdidii", "replay", False, "cholla-hydro/cholla hlld_cuda.cu"),
    ("CED-NMS",          "OOD_CED-NMS",      "_Z19non_max_supp_kernelPKhPhS0_ii",             "replay", False, "HeCBench ced-hip"),
]

# 4 source-built cases bundled directly in release/benchmarks/
SOURCE_SPECS = [
    ("TIGRE_Siddon", "CERN/TIGRE Siddon_projection.cu"),
    ("clink",        "HeCBench / CGO'24 clink-hip (LSTM)"),
    ("XSBench",      "ANL XSBench / CGO'24"),
    ("Quicksort",    "HeCBench / CGO'24 quicksort-hip"),
]

ALL_NAMES = [s[0] for s in FROZEN_SPECS] + [s[0] for s in SOURCE_SPECS]


def save_json(path: Path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(obj, indent=2, sort_keys=True) + "\n")
    tmp.replace(path)


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def geomean(vals):
    return math.exp(sum(math.log(v) for v in vals) / len(vals))


def run_cmd(cmd, env=None, cwd=None, log_path: Path = None, timeout=900, check=True):
    argv = [str(x) for x in cmd]
    p = subprocess.run(argv, cwd=str(cwd) if cwd else None, env=env,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       text=True, timeout=timeout)
    if log_path is not None:
        log_path.parent.mkdir(parents=True, exist_ok=True)
        log_path.write_text(p.stdout)
    if check and p.returncode != 0:
        raise RuntimeError(f"Exit {p.returncode}: {' '.join(argv)}\n{p.stdout[-800:]}")
    return p.returncode, p.stdout


def strip_for_llvm12(src_ll: Path, dst_ll: Path):
    txt = src_ll.read_text()
    txt = re.sub(r"-G1-ni:", "-ni:", txt)
    txt = re.sub(r"\bpoison\b", "undef", txt)
    txt = txt.replace(" mustprogress", "")
    dst_ll.write_text(txt)


def restore_g1_for_rocm63(src_ll: Path, dst_ll: Path):
    txt = src_ll.read_text()
    txt = re.sub(r"-ni:7", "-G1-ni:7", txt)
    dst_ll.write_text(txt)


def lower_to_hsaco(rocm63: Path, in_ll: Path, out_dir: Path, name: str, env):
    llc_ll = out_dir / f"{name}.llc.ll"
    dev_o = out_dir / f"{name}.dev.o"
    co = out_dir / f"{name}.hsaco"
    restore_g1_for_rocm63(in_ll, llc_ll)
    run_cmd([
        rocm63 / "llvm/bin/llc", "-O3",
        "-mtriple=amdgcn-amd-amdhsa", "-mcpu=gfx906",
        "-mattr=+sramecc,-xnack", "--amdhsa-code-object-version=5",
        "-filetype=obj", llc_ll, "-o", dev_o,
    ], env=env, log_path=out_dir / f"{name}.llc.log")
    run_cmd([
        rocm63 / "llvm/bin/ld.lld", "-flavor", "gnu", "--no-undefined", "-shared",
        "-o", co, dev_o,
    ], env=env, log_path=out_dir / f"{name}.lld.log")
    return dev_o, co


def bundle_and_link_hip(rocm63: Path, co: Path, main_cu: Path, inc_dir: Path,
                        out_dir: Path, name: str, env, extra_host_objs=None,
                        openmp=False, extra_flags=None):
    hipfb = out_dir / f"{name}.hipfb"
    host_o = out_dir / f"{name}.host.o"
    exe = out_dir / f"exe_{name}"
    run_cmd([
        rocm63 / "llvm/bin/clang-offload-bundler",
        "-type=o", "-bundle-align=4096",
        "-targets=host-x86_64-unknown-linux,hipv4-amdgcn-amd-amdhsa--gfx906",
        "-input=/dev/null", f"-input={co}", f"-output={hipfb}",
    ], env=env, log_path=out_dir / f"{name}.bundle.log")
    omp = ["-fopenmp"] if openmp else []
    ef = list(extra_flags or [])
    run_cmd([
        rocm63 / "llvm/bin/clang++", "-x", "hip", "--cuda-host-only",
        "--offload-arch=gfx906", f"--rocm-path={rocm63}",
        f"-I{rocm63}/include", f"-I{inc_dir}", "-D__HIP_PLATFORM_AMD__",
        "-O3", "-std=c++17", *omp, *ef,
        "-Xclang", "-fcuda-include-gpubinary", "-Xclang", hipfb,
        "-c", main_cu, "-o", host_o,
    ], env=env, log_path=out_dir / f"{name}.host.log")
    objs = [host_o] + list(extra_host_objs or [])
    run_cmd([
        rocm63 / "llvm/bin/clang++", "-O3", *omp, *objs,
        f"-L{rocm63}/lib", f"-Wl,-rpath,{rocm63}/lib", "-lamdhip64", "-lm",
        "-o", exe,
    ], env=env, log_path=out_dir / f"{name}.link.log")
    return exe


def compile_rocm42_device_ir(rocm42: Path, cu_file: Path, inc_dir: Path,
                             out_ll: Path, env, log_path: Path):
    raw_ll = out_ll.with_suffix(".raw.ll")
    run_cmd([
        rocm42 / "llvm/bin/clang++", "-x", "hip", "--cuda-device-only",
        "--offload-arch=gfx906", f"--rocm-path={rocm42}",
        f"--rocm-device-lib-path={rocm42}/amdgcn/bitcode",
        f"-I{rocm42}/hip/include", f"-I{rocm42}/include", f"-I{inc_dir}",
        "-D__HIP_PLATFORM_AMD__", "-O3", "-std=c++17",
        "-include", GCC14_FIX,
        "-S", "-emit-llvm", cu_file, "-o", raw_ll,
    ], env=env, log_path=log_path)
    strip_for_llvm12(raw_ll, out_ll)
    return out_ll


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--ours-opt", type=Path, required=True)
    ap.add_argument("--darm-opt", type=Path, default=None)
    ap.add_argument("--results-root", type=Path, default=Path("/home/chh/v7-results"))
    ap.add_argument("--rocm63", type=Path, default=Path("/opt/rocm-6.3.4"))
    ap.add_argument("--out-dir", type=Path, required=True)
    ap.add_argument("--rounds", type=int, default=5)
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--filter", type=str, default="", help="Comma-separated names from Table 2")
    ap.add_argument("--build-only", action="store_true")
    args = ap.parse_args()

    out = args.out_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    results = args.results_root.resolve()
    ab_rerun = results / "2026-12-06-v702-ab-rerun"
    release_dir = results / "2026-12-05-release"
    baseline = results / "2026-12-06-darm-artifact-baseline"
    legacy = results / "2026-12-06-nqu-rocm42"
    rocm42 = legacy / "toolchain/opt/rocm-4.2.0"
    darm_opt = (args.darm_opt or (baseline / "provenance/darm-opt")).resolve()
    ours_opt = args.ours_opt.resolve()
    lock_file = results / "gfx906.lock"

    selected = set(ALL_NAMES)
    if args.filter:
        selected = {x.strip() for x in args.filter.split(",") if x.strip()}
        unknown = selected - set(ALL_NAMES)
        if unknown:
            raise SystemExit(f"Unknown Table 2 benchmark(s): {sorted(unknown)}. Valid: {ALL_NAMES}")

    env = dict(os.environ, HIP_VISIBLE_DEVICES="0", ROCR_VISIBLE_DEVICES="0")
    env["LD_LIBRARY_PATH"] = ":".join(map(str, (
        legacy / "toolchain/lib/x86_64-linux-gnu",
        baseline / "provenance",
        env.get("LD_LIBRARY_PATH", ""),
    )))

    # Helpers for Group A (frozen-IR / fixture benchmarks)
    build_mod = runpy.run_path(str(ab_rerun / "release_artifact_build.py"))
    bench_mod = runpy.run_path(str(release_dir / "release-bench.py"))
    bench_mod["run"].__globals__["OUT"] = out
    build_mod["lower"].__globals__["out"] = out
    for sym in ("oss-runner", "libhip-samples.so"):
        dst = out / sym
        if not dst.exists():
            dst.symlink_to(release_dir / sym)
    with (release_dir / "benchmark.csv").open() as f:
        rel_rows = list(csv.DictReader(f))

    # --- Group A builder ---
    def build_frozen_case(spec):
        disp, cfg, kern, rkind, darm_no_rep, _ = spec
        src_case = ab_rerun / "build" / cfg
        dst_case = out / "build" / cfg
        dst_case.mkdir(parents=True, exist_ok=True)
        info = json.loads((src_case / "input-provenance.json").read_text())
        can = src_case / "cfmelder-input.ll"
        (dst_case / "input-provenance.json").write_text(json.dumps(info, indent=2) + "\n")

        for role in ("Base", "DARM", "Ours"):
            target = dst_case / role
            target.mkdir(parents=True, exist_ok=True)
            rec = target / "build.json"
            if rec.exists() and "ok" in json.loads(rec.read_text()):
                continue
            aft = target / "input.ll"
            t0 = time.monotonic()
            try:
                if role == "Base":
                    aft.write_text(can.read_text())
                elif role == "DARM":
                    flags = ["-cfmelder", "-stats", "--cf-merging-similarity-threshold=0.2"]
                    if darm_no_rep:
                        flags.append("-disable-region-replication")
                    timeout_s = 120 if cfg == "OOD_CED-NMS" else 900
                    rc, _ = run_cmd([darm_opt, *flags, "-verify", "-S", can, "-o", aft],
                                    env=env, log_path=target / "opt.log", timeout=timeout_s, check=False)
                    if rc != 0:
                        save_json(rec, {"ok": False, "stage": "opt", "rc": rc, "shared_ir_sha256": info["input_sha256"]})
                        print(f"[T2 BUILD] {disp:16s} {role:4s} BUILD_FAIL (rc={rc})", flush=True)
                        continue
                else:
                    rc, _ = run_cmd([ours_opt, "-cfmelder", "-darm-pre-canonicalize=false",
                                     "-verify", "-S", can, "-o", aft],
                                    env=env, log_path=target / "opt.log", timeout=900, check=False)
                    if rc != 0:
                        save_json(rec, {"ok": False, "stage": "opt", "rc": rc, "shared_ir_sha256": info["input_sha256"]})
                        print(f"[T2 BUILD] {disp:16s} {role:4s} FAIL (opt rc={rc})", flush=True)
                        continue
            except subprocess.TimeoutExpired:
                save_json(rec, {"ok": False, "stage": "opt", "error": "TIMEOUT", "shared_ir_sha256": info["input_sha256"]})
                print(f"[T2 BUILD] {disp:16s} {role:4s} BUILD_FAIL (TIMEOUT)", flush=True)
                continue

            try:
                build_mod["lower"](info, cfg, target, aft, False)
                ok = (target / "kernel.hsaco").exists()
                dt = time.monotonic() - t0
                save_json(rec, {
                    "ok": bool(ok),
                    "stage": "done" if ok else "backend",
                    "shared_ir_sha256": info["input_sha256"],
                    "seconds": round(dt, 3),
                })
                print(f"[T2 BUILD] {disp:16s} {role:4s} {'PASS' if ok else 'FAIL'} ({dt:.2f}s)", flush=True)
            except Exception as exc:
                save_json(rec, {"ok": False, "stage": "backend", "error": repr(exc), "shared_ir_sha256": info["input_sha256"]})
                print(f"[T2 BUILD] {disp:16s} {role:4s} FAIL (backend): {exc}", flush=True)

    # --- Group B builders (4 bundled native GPU benchmarks) ---
    def build_source_case(name: str):
        bdir = out / "src_build" / name
        bdir.mkdir(parents=True, exist_ok=True)
        rec = bdir / "build.json"
        if rec.exists() and json.loads(rec.read_text()).get("ok"):
            return

        if name == "TIGRE_Siddon":
            sdir = BENCH_DIR / "tigre_siddon"
            clean_ll = bdir / "clean.ll"
            strip_for_llvm12(sdir / "input.ll", clean_ll)
            ir_sha = sha256(clean_ll)
            cos = {}
            for role in ("Base", "DARM", "Ours"):
                rll = bdir / f"{role}.ll"
                if role == "Base":
                    rll.write_text(clean_ll.read_text())
                elif role == "DARM":
                    run_cmd([darm_opt, "-cfmelder", "-stats", "--cf-merging-similarity-threshold=0.2",
                             "-verify", "-S", clean_ll, "-o", rll], env=env, log_path=bdir / "DARM.opt.log")
                else:
                    run_cmd([ours_opt, "-cfmelder", "-darm-pre-canonicalize=false",
                             "-verify", "-S", clean_ll, "-o", rll], env=env, log_path=bdir / "Ours.opt.log")
                _, co = lower_to_hsaco(args.rocm63, rll, bdir, role, env)
                cos[role] = str(co)
            runner = bdir / "run_tigre_ab"
            run_cmd([
                args.rocm63 / "bin/hipcc", "-O3", f"-I{sdir}",
                sdir / "run_tigre_ab.hip", "-o", runner,
            ], env=env, log_path=bdir / "runner.log")
            save_json(rec, {"ok": True, "shared_ir_sha256": ir_sha, "runner": str(runner), "cos": cos})
            print(f"[T2 BUILD] {name:16s} Base/DARM/Ours PASS", flush=True)

        elif name in ("clink", "Quicksort"):
            sdir = BENCH_DIR / ("clink" if name == "clink" else "quicksort")
            main_cu = sdir / ("main.cu" if name == "clink" else "quicksort.cu")
            clean_ll = compile_rocm42_device_ir(rocm42, main_cu, sdir, bdir / "clean.ll", env, bdir / "fe.log")
            ir_sha = sha256(clean_ll)
            exes = {}
            for role in ("Base", "DARM", "Ours"):
                rll = bdir / f"{role}.ll"
                if role == "Base":
                    rll.write_text(clean_ll.read_text())
                elif role == "DARM":
                    run_cmd([darm_opt, "-cfmelder", "-stats", "--cf-merging-similarity-threshold=0.2",
                             "-verify", "-S", clean_ll, "-o", rll], env=env, log_path=bdir / "DARM.opt.log")
                else:
                    run_cmd([ours_opt, "-cfmelder", "-darm-pre-canonicalize=false",
                             "-verify", "-S", clean_ll, "-o", rll], env=env, log_path=bdir / "Ours.opt.log")
                _, co = lower_to_hsaco(args.rocm63, rll, bdir, role, env)
                exe = bundle_and_link_hip(args.rocm63, co, main_cu, sdir, bdir, role, env,
                                          openmp=(name == "clink"))
                exes[role] = str(exe)
            save_json(rec, {"ok": True, "shared_ir_sha256": ir_sha, "exes": exes, "cwd": str(sdir)})
            print(f"[T2 BUILD] {name:16s} Base/DARM/Ours PASS", flush=True)

        elif name == "XSBench":
            sdir = BENCH_DIR / "xsbench"
            clean_ll = compile_rocm42_device_ir(rocm42, sdir / "Simulation.cpp", sdir,
                                                bdir / "clean.ll", env, bdir / "fe.log")
            ir_sha = sha256(clean_ll)
            host_objs = []
            for src in ("Main.cpp", "io.cpp", "GridInit.cpp", "XSutils.cpp", "Materials.cpp"):
                ho = bdir / f"host_{src}.o"
                run_cmd([
                    args.rocm63 / "llvm/bin/clang++", "-O3", "-std=c++17",
                    f"-I{args.rocm63}/include", f"-I{sdir}", "-D__HIP_PLATFORM_AMD__",
                    "-c", sdir / src, "-o", ho,
                ], env=env, log_path=bdir / f"host_{src}.log")
                host_objs.append(ho)
            exes = {}
            for role in ("Base", "DARM", "Ours"):
                rll = bdir / f"{role}.ll"
                if role == "Base":
                    rll.write_text(clean_ll.read_text())
                elif role == "DARM":
                    run_cmd([darm_opt, "-cfmelder", "-stats", "--cf-merging-similarity-threshold=0.2",
                             "-verify", "-S", clean_ll, "-o", rll], env=env, log_path=bdir / "DARM.opt.log")
                else:
                    run_cmd([ours_opt, "-cfmelder", "-darm-pre-canonicalize=false",
                             "-verify", "-S", clean_ll, "-o", rll], env=env, log_path=bdir / "Ours.opt.log")
                _, co = lower_to_hsaco(args.rocm63, rll, bdir, role, env)
                exe = bundle_and_link_hip(args.rocm63, co, sdir / "Simulation.cpp", sdir, bdir, role, env,
                                          extra_host_objs=host_objs)
                exes[role] = str(exe)
            save_json(rec, {"ok": True, "shared_ir_sha256": ir_sha, "exes": exes, "cwd": str(sdir)})
            print(f"[T2 BUILD] {name:16s} Base/DARM/Ours PASS", flush=True)

    # --- Group A GPU measurement ---
    def measure_frozen_case(spec):
        disp, cfg, kern, rkind, darm_no_rep, src_lbl = spec
        dest = out / "gpu" / cfg
        dest.mkdir(parents=True, exist_ok=True)
        res_file = dest / "result.json"
        if res_file.exists():
            return json.loads(res_file.read_text())

        roles = []
        shas = set()
        for r in ("Base", "DARM", "Ours"):
            b = json.loads((out / "build" / cfg / r / "build.json").read_text())
            shas.add(b["shared_ir_sha256"])
            if b.get("ok"):
                roles.append(r)
        assert len(shas) == 1

        if rkind == "tpacf":
            manifest = dest / "variants.txt"
            manifest.write_text("".join(f"{v} {bench_mod['hsaco'](cfg, v)}\n" for v in roles))
            sub = dest / "ACFKernel"
            rc = 0
            if not (sub / "samples.csv").exists():
                rc, _ = bench_mod["timed"]([
                    release_dir / "frozen-runners/tpacf", "--kernel", manifest,
                    "--input", release_dir / "frozen-fixtures/ACFKernel", "--mode", "benchmark",
                    "--warmup", 2, "--repeat", 50, "--output", sub,
                ], sub.with_suffix(".log"), timeout=900)
            raw = bench_mod["replay_rows"](sub, None, "ACFKernel", rc)
        elif rkind == "replay":
            saved = json.loads((release_dir / "benchmark-fixtures-frozen.json").read_text())
            fixture = Path(saved[cfg])
            fn = next(line.split()[1] for line in fixture.read_text().splitlines() if line.startswith("kernel "))
            raw = []
            count = 2 if all(x["Base_median_us"] and float(x["Base_median_us"]) >= 100
                             for x in rel_rows if x["configuration"] == cfg) else 5
            for i in range(5):
                if i == count:
                    vals_by_r = defaultdict(list)
                    for row in raw:
                        if row["status"] == "PASS":
                            vals_by_r[row["role"]].extend(row["times_us"].values())
                    if all(len(vals_by_r[v]) >= 20 and statistics.median(vals_by_r[v]) >= 100 for v in roles):
                        break
                for v in bench_mod["rotate"](roles, i):
                    sub = dest / f"{i:02}-{v}"
                    rc = 0
                    if not (sub / "samples.csv").exists():
                        rc, _ = bench_mod["timed"]([
                            release_dir / "frozen-runners/replay", "--kernel", bench_mod["hsaco"](cfg, v),
                            "--input", fixture, "--mode", "benchmark", "--warmup", 1, "--repeat", 10,
                            "--output", sub,
                        ], sub.with_suffix(".log"), timeout=900)
                    raw.extend(bench_mod["replay_rows"](sub, v, fn, rc))
        else:
            raw = bench_mod["measure_oss"](cfg, roles, dest)

        meds = {}
        for r in ("Base", "DARM", "Ours"):
            vals = [x["times_us"][kern] for x in raw if x["role"] == r and x["status"] == "PASS" and kern in x["times_us"]]
            meds[r] = statistics.median(vals) if vals else None

        res = {
            "benchmark": disp, "source": src_lbl, "unit": "us",
            "shared_ir_sha256": next(iter(shas)),
            "Base": meds["Base"], "DARM": meds["DARM"], "Ours": meds["Ours"],
            "note": ("DARM -disable-region-replication" if darm_no_rep else ("DARM BUILD_FAIL" if meds["DARM"] is None else "PASS")),
            "status": "PASS" if (meds["Base"] and meds["Ours"]) else "FAIL",
        }
        save_json(res_file, res)
        print_row(res)
        return res

    # --- Group B GPU measurement ---
    def measure_source_case(spec):
        name, src_lbl = spec
        bdir = out / "src_build" / name
        meta = json.loads((bdir / "build.json").read_text())
        res_file = bdir / "result.json"
        if res_file.exists():
            return json.loads(res_file.read_text())

        if name == "TIGRE_Siddon":
            _, txt = run_cmd([meta["runner"], meta["cos"]["Base"], meta["cos"]["DARM"], meta["cos"]["Ours"]],
                             env=env, log_path=bdir / "gpu.log")
            ok = ("bit_diffs=0" in txt)
            meds = {}
            for lbl, key in (("Base", "Base"), ("DARM", "DARM"), ("fix12", "Ours")):
                m = re.search(rf"TIMING\s+{lbl}\s+\(n=\d+\):\s+median=([0-9.]+)\s+ms", txt)
                meds[key] = float(m.group(1)) if m else None
            res = {
                "benchmark": name, "source": src_lbl, "unit": "ms",
                "shared_ir_sha256": meta["shared_ir_sha256"],
                "Base": meds["Base"], "DARM": meds["DARM"], "Ours": meds["Ours"],
                "note": "PASS, 0 bit diff" if ok else "FAIL",
                "status": "PASS" if ok and all(meds.values()) else "FAIL",
            }
        elif name == "clink":
            samples = {r: [] for r in ("Base", "DARM", "Ours")}
            ok = True
            for rd in range(args.rounds):
                for r in ("Base", "DARM", "Ours"):
                    _, txt = run_cmd([meta["exes"][r], "5"], cwd=meta["cwd"], env=env,
                                     log_path=bdir / f"gpu_r{rd}_{r}.log")
                    if txt.count("PASS") < 2 or "FAIL" in txt:
                        ok = False
                    m = re.search(r"Average kernel time:\s+([0-9.]+)\s+ms", txt)
                    if m:
                        samples[r].append(float(m.group(1)))
            res = {
                "benchmark": "clink (LSTM)", "source": src_lbl, "unit": "ms",
                "shared_ir_sha256": meta["shared_ir_sha256"],
                "Base": statistics.median(samples["Base"]),
                "DARM": statistics.median(samples["DARM"]),
                "Ours": statistics.median(samples["Ours"]),
                "note": "PASS" if ok else "FAIL",
                "status": "PASS" if ok else "FAIL",
            }
        elif name == "XSBench":
            samples = {r: [] for r in ("Base", "DARM", "Ours")}
            ok = True
            for rd in range(args.rounds):
                for r in ("Base", "DARM", "Ours"):
                    _, txt = run_cmd([meta["exes"][r], "-m", "event", "-s", "large"], cwd=meta["cwd"], env=env,
                                     log_path=bdir / f"gpu_r{rd}_{r}.log")
                    if "(Valid)" not in txt:
                        ok = False
                    m = re.search(r"Runtime:\s+([0-9.]+)\s+seconds", txt)
                    if m:
                        samples[r].append(float(m.group(1)))
            res = {
                "benchmark": "XSBench", "source": src_lbl, "unit": "s",
                "shared_ir_sha256": meta["shared_ir_sha256"],
                "Base": statistics.median(samples["Base"]),
                "DARM": statistics.median(samples["DARM"]),
                "Ours": statistics.median(samples["Ours"]),
                "note": "PASS" if ok else "FAIL",
                "status": "PASS" if ok else "FAIL",
            }
        elif name == "Quicksort":
            samples = {r: [] for r in ("Base", "DARM", "Ours")}
            ok = True
            for rd in range(args.rounds):
                for r in ("Base", "DARM", "Ours"):
                    _, txt = run_cmd([meta["exes"][r], "5", "2048", "2048"], cwd=meta["cwd"], env=env,
                                     log_path=bdir / f"gpu_r{rd}_{r}.log")
                    if "FAIL" in txt or "Incorrect" in txt:
                        ok = False
                    # Match the double test section time
                    m = re.search(r"Testing\s+double.*?(?:Average|Kernel).*?([0-9.]+)\s*(ms|s|us)", txt, re.S | re.I)
                    if not m:
                        # Fallback: last "Average kernel execution time" line (double is 3rd)
                        ms = re.findall(r"Average kernel execution time:\s+([0-9.]+)\s*\(?(ms|s|us)\)?", txt, re.I)
                        if ms:
                            val, u = float(ms[-1][0]), ms[-1][1].lower()
                            samples[r].append(val * 1000.0 if u == "s" else (val / 1000.0 if u == "us" else val))
                    else:
                        val, u = float(m.group(1)), m.group(2).lower()
                        samples[r].append(val * 1000.0 if u == "s" else (val / 1000.0 if u == "us" else val))
            res = {
                "benchmark": "Quicksort", "source": src_lbl, "unit": "ms",
                "shared_ir_sha256": meta["shared_ir_sha256"],
                "Base": statistics.median(samples["Base"]) if samples["Base"] else None,
                "DARM": statistics.median(samples["DARM"]) if samples["DARM"] else None,
                "Ours": statistics.median(samples["Ours"]) if samples["Ours"] else None,
                "note": "PASS" if ok else "FAIL",
                "status": "PASS" if ok and samples["Ours"] else "FAIL",
            }
        save_json(res_file, res)
        print_row(res)
        return res

    def print_row(r):
        b, d, o, u = r["Base"], r["DARM"], r["Ours"], r["unit"]
        if b and o and d:
            print(f"[T2 GPU] {r['benchmark']:16s} Base={b:.4f}{u} DARM={d:.4f}{u} ({b/d:.4f}x) Ours={o:.4f}{u} ({b/o:.4f}x Base, {d/o:.4f}x DARM) [{r['note']}]", flush=True)
        elif b and o:
            print(f"[T2 GPU] {r['benchmark']:16s} Base={b:.4f}{u} DARM=BUILD_FAIL Ours={o:.4f}{u} ({b/o:.4f}x Base) [{r['note']}]", flush=True)
        else:
            print(f"[T2 GPU] {r['benchmark']:16s} INCOMPLETE: {r}", flush=True)

    # 1. Build all selected Table 2 benchmarks
    frozen_sel = [s for s in FROZEN_SPECS if s[0] in selected]
    source_sel = [s for s in SOURCE_SPECS if s[0] in selected]
    print(f"=== Table 2: Building {len(frozen_sel) + len(source_sel)} native GPU apps (jobs={args.jobs}) ===", flush=True)
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futs = [pool.submit(build_frozen_case, s) for s in frozen_sel]
        futs += [pool.submit(build_source_case, s[0]) for s in source_sel]
        for f in as_completed(futs):
            f.result()

    if args.build_only:
        return

    # 2. Measure under exclusive GPU lock
    print(f"=== Table 2: Measuring under {lock_file} ===", flush=True)
    results_list = []
    with lock_file.open("w") as lk:
        fcntl.flock(lk, fcntl.LOCK_EX)
        for s in frozen_sel:
            results_list.append(measure_frozen_case(s))
        for s in source_sel:
            results_list.append(measure_source_case(s))

    # 3. Write CSV + Geomeans
    csv_rows = []
    for r in results_list:
        b, d, o = r["Base"], r["DARM"], r["Ours"]
        csv_rows.append({
            "benchmark": r["benchmark"],
            "source": r["source"],
            "unit": r["unit"],
            "shared_ir_sha256": r["shared_ir_sha256"],
            "Base": f"{b:.6f}" if b else "",
            "DARM": f"{d:.6f}" if d else "BUILD_FAIL",
            "Ours": f"{o:.6f}" if o else "",
            "DARM_vs_Base": f"{b/d:.4f}" if b and d else "",
            "Ours_vs_Base": f"{b/o:.4f}" if b and o else "",
            "Ours_vs_DARM": f"{d/o:.4f}" if d and o else "",
            "status": r["status"],
            "note": r["note"],
        })

    csv_path = out / "table2_native_gpu.csv"
    with csv_path.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(csv_rows[0].keys()))
        w.writeheader()
        w.writerows(csv_rows)

    ob_all = [float(r["Ours_vs_Base"]) for r in csv_rows if r["Ours_vs_Base"]]
    db_pair = [float(r["DARM_vs_Base"]) for r in csv_rows if r["DARM_vs_Base"]]
    ob_pair = [float(r["Ours_vs_Base"]) for r in csv_rows if r["DARM_vs_Base"] and r["Ours_vs_Base"]]
    od_pair = [float(r["Ours_vs_DARM"]) for r in csv_rows if r["Ours_vs_DARM"]]
    summary = {
        "n_all": len(csv_rows),
        "all_Ours_vs_Base": round(geomean(ob_all), 4) if ob_all else None,
        "n_paired": len(db_pair),
        "paired_DARM_vs_Base": round(geomean(db_pair), 4) if db_pair else None,
        "paired_Ours_vs_Base": round(geomean(ob_pair), 4) if ob_pair else None,
        "paired_Ours_vs_DARM": round(geomean(od_pair), 4) if od_pair else None,
    }
    save_json(out / "table2_geomeans.json", summary)
    print("=== Table 2 Geomeans ===", json.dumps(summary, indent=2), flush=True)


if __name__ == "__main__":
    main()
