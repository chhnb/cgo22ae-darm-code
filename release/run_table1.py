#!/usr/bin/env python3
"""Table 1: Reproduce all 26 CGO'22 DARM Artifact benchmarks (Base vs DARM vs Ours)."""
from array import array
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import argparse
import csv
import fcntl
import filecmp
import hashlib
import json
import math
import os
import re
import runpy
import shlex
import statistics
import subprocess
import time

ROLES = ("Base", "DARM", "Ours")


def save_json(path: Path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n")
    tmp.replace(path)


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def geomean(vals):
    return math.exp(sum(math.log(v) for v in vals) / len(vals)) if vals else None


def cfg_for(name: str, bs: int) -> str:
    return f"{name.lower()}_bs{bs}"


def run_logged(cmd, cwd, env, log_path: Path, timeout=600):
    argv = [str(x) for x in cmd]
    log_path.parent.mkdir(parents=True, exist_ok=True)
    log_path.with_suffix(log_path.suffix + ".argv").write_text(shlex.join(argv) + "\n")
    t0 = time.monotonic()
    p = subprocess.run(argv, cwd=str(cwd), env=env, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, text=True, timeout=timeout)
    dt = time.monotonic() - t0
    log_path.write_text(p.stdout)
    if p.returncode != 0:
        raise RuntimeError(f"Exit {p.returncode}: {shlex.join(argv)}\nLog: {log_path}\n{p.stdout[-800:]}")
    return p.stdout, dt


def compare_d2h(reference, candidate, floating):
    if not reference or len(reference) != len(candidate):
        return {"ok": False, "reason": "device-to-host transfer count mismatch"}
    exact = True
    outside = 0
    largest_abs = largest_rel = 0.0
    for expected, actual in zip(reference, candidate):
        if expected.stat().st_size != actual.stat().st_size:
            return {"ok": False, "reason": "device-to-host transfer size mismatch"}
        if filecmp.cmp(expected, actual, shallow=False):
            continue
        exact = False
        if not floating:
            return {"ok": False, "reason": "integer buffers differ"}
        with expected.open("rb") as base, actual.open("rb") as result:
            while first := base.read(1 << 20):
                second = result.read(len(first))
                if first == second:
                    continue
                for i, (a, b) in enumerate(zip(array("f", first), array("f", second))):
                    if a == b or first[i * 4:i * 4 + 4] == second[i * 4:i * 4 + 4]:
                        continue
                    if not math.isfinite(a) or not math.isfinite(b):
                        outside += 1
                        continue
                    delta = abs(a - b)
                    rel = delta / max(abs(a), 1e-12)
                    largest_abs = max(largest_abs, delta)
                    largest_rel = max(largest_rel, rel)
                    outside += delta > 1e-4 or rel > 1e-4
    return {"ok": outside == 0, "bit_exact": exact, "outside_tolerance": outside,
            "max_abs": largest_abs, "max_rel": largest_rel}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--ours-opt", type=Path, required=True)
    ap.add_argument("--darm-opt", type=Path, default=None)
    ap.add_argument("--results-root", type=Path, default=Path("/home/chh/v7-results"))
    ap.add_argument("--rocm63", type=Path, default=Path("/opt/rocm-6.3.4"))
    ap.add_argument("--out-dir", type=Path, required=True)
    ap.add_argument("--rounds", type=int, default=5)
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--filter", type=str, default="", help="Comma-separated case names e.g. BIT-bs64,PCM-bs32")
    ap.add_argument("--build-only", action="store_true")
    args = ap.parse_args()

    out = args.out_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    results_root = args.results_root.resolve()
    ab_rerun = results_root / "2026-12-06-v702-ab-rerun"
    baseline = results_root / "2026-12-06-darm-artifact-baseline"
    legacy = results_root / "2026-12-06-nqu-rocm42"
    rocm42_bin = legacy / "toolchain/opt/rocm-4.2.0/llvm/bin"
    hipcc63 = str(args.rocm63 / "bin/hipcc")
    darm_opt = (args.darm_opt or (baseline / "provenance/darm-opt")).resolve()
    ours_opt = args.ours_opt.resolve()
    lock_file = results_root / "gfx906.lock"

    suite = runpy.run_path(str(baseline / "artifact_ablation.py"))
    state = suite["measure"].__globals__
    state["out"] = out
    state["repo"] = ab_rerun / "published/cgo22ae-darm-benchmarks"
    cases = list(suite["cases"])
    assert len(cases) == 26
    if args.filter:
        keep = {x.strip() for x in args.filter.split(",") if x.strip()}
        cases = [c for c in cases if f"{c[0]}-bs{c[1]}" in keep or c[0] in keep]
        if not cases:
            raise SystemExit(f"No Table 1 cases matched filter: {args.filter}")

    env_base = dict(os.environ, HIP_VISIBLE_DEVICES="0", ROCR_VISIBLE_DEVICES="0")
    env_base["LD_LIBRARY_PATH"] = ":".join(map(str, (
        legacy / "toolchain/lib/x86_64-linux-gnu",
        baseline / "provenance",
        env_base.get("LD_LIBRARY_PATH", ""),
    )))

    def build_one(case, role: str):
        name, bs, device_src, _, level, flags = case
        cfg = cfg_for(name, bs)
        frozen_case = ab_rerun / "build" / cfg
        info = json.loads((frozen_case / "input-provenance.json").read_text())
        canonical = frozen_case / "cfmelder-input.ll"
        source_dir = suite["source_dir"](name)

        target = out / f"{name}-bs{bs}" / role
        target.mkdir(parents=True, exist_ok=True)
        record = target / "build.json"
        if record.exists() and json.loads(record.read_text()).get("status") == "PASS":
            return

        env = dict(env_base, TMPDIR=str(target), HIP_PATH=str(args.rocm63), ROCM_PATH=str(args.rocm63))
        after_ll = target / "after.ll"
        lower_ll = target / "lower-input.ll"
        dev_o = target / "device.o"
        isa_s = target / "isa.s"
        exe = target / "run"

        try:
            opt_flags = ["-gvn", "-mem2reg"] if cfg.startswith("ms_") else []
            if role == "DARM":
                opt_flags += ["-cfmelder", "-stats"]
                if cfg != "gpu_ex_bs32":
                    opt_flags += ["--cf-merging-similarity-threshold=0.2"]
            elif role == "Ours":
                opt_flags += ["-cfmelder", "-darm-pre-canonicalize=false"]
            if cfg.startswith("ms_"):
                if role != "Base":
                    opt_flags += ["-run-cfmelding-on-function=mergesort"]
                opt_flags += ["-simplifycfg"]

            opt_bin = ours_opt if role == "Ours" else darm_opt
            if role == "Base" and not opt_flags:
                after_ll.write_text(canonical.read_text())
                opt_secs = 0.0
            else:
                _, opt_secs = run_logged(
                    [opt_bin, *opt_flags, "-verify", "-S", canonical, "-o", after_ll],
                    source_dir, env, target / "opt.log", timeout=900,
                )

            txt = after_ll.read_text()
            if info.get("g1_adaptation"):
                dl = next(l for l in txt.splitlines() if l.startswith("target datalayout"))
                if "-G1" not in dl:
                    txt = txt.replace(dl, dl.replace("-ni:", "-G1-ni:"), 1)
            lower_ll.write_text(txt)

            llc_flags = ["-amdgpu-function-calls=0"] if cfg.startswith("ms_") else []
            llc_base = [rocm42_bin / "llc", info["backend_optimization"],
                        "-mtriple=amdgcn-amd-amdhsa", "-mcpu=gfx906", *llc_flags, lower_ll]
            run_logged([*llc_base, "-filetype=obj", "-o", dev_o], source_dir, env, target / "llc-obj.log")
            run_logged([*llc_base, "-filetype=asm", "-o", isa_s], source_dir, env, target / "llc-asm.log")

            block = [] if name == "GPU_EX" else [f"-DBLOCK_SIZE={bs}"]
            host = [hipcc63, level, "--offload-arch=gfx906"]

            def bridge(cmd):
                plan_txt, _ = run_logged(cmd, source_dir, env, target / "hipcc-plan.log")
                plan = [shlex.split(s) for s in plan_txt.splitlines() if s.lstrip().startswith('"')]
                compiler, = [c for c in plan if "-cc1" in c and c[c.index("-triple") + 1] == "amdgcn-amd-amdhsa"]
                placeholder = compiler[compiler.index("-o") + 1]
                for idx, c in enumerate(plan):
                    if c != compiler:
                        run_logged([str(dev_o) if a == placeholder else a for a in c],
                                   source_dir, env, target / f"host-link-{idx}.log")

            if name == "LUD":
                run_logged(["gcc", "-O2", "-Icommon", "-c", "common/common.c", "-o", target / "common.o"],
                           source_dir, env, target / "lud-common.log")
                run_logged([*host, *block, "-Icommon", "-c", "lud.hip.cpp", "-o", target / "host.o"],
                           source_dir, env, target / "lud-host.log")
                bridge([hipcc63, "-###", *host[1:], *block, "-c", device_src, "-o", target / "kern.o"])
                run_logged([*host, target / "common.o", target / "kern.o", target / "host.o", "-lm", "-o", exe],
                           source_dir, env, target / "lud-link.log")
            else:
                bridge([hipcc63, "-###", *host[1:], *block, *flags, device_src, "-o", exe])

            save_json(record, {
                "status": "PASS",
                "configuration": cfg,
                "shared_ir_sha256": info["input_sha256"],
                "after_ir_sha256": sha256(after_ll),
                "device_sha256": sha256(dev_o),
                "opt_seconds": round(opt_secs, 4),
            })
            print(f"[T1 BUILD] {name}-bs{bs:<3d} {role:4s} PASS ({opt_secs:.2f}s)", flush=True)
        except Exception as exc:
            save_json(record, {"status": "FAIL", "configuration": cfg, "error": repr(exc)})
            print(f"[T1 BUILD] {name}-bs{bs:<3d} {role:4s} FAIL: {exc}", flush=True)

    def sample_one(case, role: str, label: str, verify: bool = False):
        res = suite["sample"](case, role, label, verify=verify)
        folder = out / f"{case[0]}-bs{case[1]}" / role
        log = (folder / f"{label}.log").read_text()
        if res["status"] == "PASS" and re.search(r"\b(?:FAIL(?:ED)?|MISMATCH|INCORRECT)\b", log, re.I):
            res.update(status="ORACLE_FAIL", error="benchmark reported a failed check")
        return res

    def measure_one(case):
        name, bs, *_ = case
        parent = out / f"{name}-bs{bs}"
        if (parent / "samples.json").exists():
            return
        enabled = [r for r in ROLES if json.loads((parent / r / "build.json").read_text())["status"] == "PASS"]
        oracle = {}
        ref_dumps = None
        for r in enabled:
            res = sample_one(case, r, "warmup-oracle", verify=True)
            dumps = sorted((parent / r).glob("oracle.d2h*.bin"))
            if r == "Base":
                ref_dumps = dumps
                res["d2h_compare"] = {"ok": bool(dumps), "bit_exact": True}
            else:
                cmp = compare_d2h(ref_dumps, dumps, floating=(name in {"DCT", "LUD", "SRAD"}))
                res["d2h_compare"] = cmp
                if res["status"] == "PASS" and not cmp["ok"]:
                    res["status"] = "MISMATCH"
            oracle[r] = res
        save_json(parent / "oracle.json", oracle)

        passing = [r for r in enabled if oracle[r]["status"] == "PASS"]
        samples = []
        for rd in range(args.rounds):
            order = passing[rd % len(passing):] + passing[:rd % len(passing)] if passing else []
            for r in order:
                s = sample_one(case, r, f"r{rd:02d}", verify=False)
                s["role"] = r
                s["round"] = rd
                samples.append(s)
        save_json(parent / "samples.json", samples)
        meds = {}
        for r in ROLES:
            vals = [s["ms"] for s in samples if s["role"] == r and s["status"] == "PASS"]
            if vals:
                meds[r] = statistics.median(vals)
        if all(r in meds for r in ROLES):
            print(f"[T1 GPU] {name}-bs{bs:<3d} Base={meds['Base']:.4f}ms DARM={meds['DARM']:.4f}ms ({meds['Base']/meds['DARM']:.4f}x) Ours={meds['Ours']:.4f}ms ({meds['Base']/meds['Ours']:.4f}x Base, {meds['DARM']/meds['Ours']:.4f}x DARM)", flush=True)
        else:
            print(f"[T1 GPU] {name}-bs{bs:<3d} incomplete: {oracle}", flush=True)

    # 1. Parallel CPU build
    print(f"=== Table 1: Building {len(cases)} configs x 3 roles (jobs={args.jobs}) ===", flush=True)
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futs = [pool.submit(build_one, c, r) for c in cases for r in ROLES]
        for f in as_completed(futs):
            f.result()

    if args.build_only:
        return

    # 2. Exclusive GPU benchmark
    print(f"=== Table 1: Measuring {len(cases)} configs ({args.rounds} interleaved rounds) under {lock_file} ===", flush=True)
    with lock_file.open("w") as lk:
        fcntl.flock(lk, fcntl.LOCK_EX)
        for c in cases:
            measure_one(c)

    # 3. Summarize CSV + Geomeans
    rows = []
    for c in cases:
        name, bs, *_ = c
        parent = out / f"{name}-bs{bs}"
        builds = {r: json.loads((parent / r / "build.json").read_text()) for r in ROLES}
        oracle = json.loads((parent / "oracle.json").read_text())
        samples = json.loads((parent / "samples.json").read_text())
        shas = {builds[r].get("shared_ir_sha256") for r in ROLES}
        assert len(shas) == 1, f"Shared IR SHA mismatch on {name}-bs{bs}: {shas}"

        meds = {}
        for r in ROLES:
            vals = [s["ms"] for s in samples if s["role"] == r and s["status"] == "PASS"]
            meds[r] = statistics.median(vals) if vals else None
        row = {
            "benchmark": name,
            "block_size": bs,
            "shared_ir_sha256": next(iter(shas)),
            "Base_ms": f"{meds['Base']:.6f}" if meds["Base"] else "",
            "DARM_ms": f"{meds['DARM']:.6f}" if meds["DARM"] else "",
            "Ours_ms": f"{meds['Ours']:.6f}" if meds["Ours"] else "",
            "DARM_vs_Base": f"{meds['Base']/meds['DARM']:.4f}" if meds["Base"] and meds["DARM"] else "",
            "Ours_vs_Base": f"{meds['Base']/meds['Ours']:.4f}" if meds["Base"] and meds["Ours"] else "",
            "Ours_vs_DARM": f"{meds['DARM']/meds['Ours']:.4f}" if meds["DARM"] and meds["Ours"] else "",
            "status": "PASS" if all(oracle.get(r, {}).get("status") == "PASS" for r in ROLES) else "FAIL",
        }
        rows.append(row)

    csv_path = out / "table1_cgo22.csv"
    with csv_path.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)

    all_db = [float(r["DARM_vs_Base"]) for r in rows if r["DARM_vs_Base"]]
    all_ob = [float(r["Ours_vs_Base"]) for r in rows if r["Ours_vs_Base"]]
    all_od = [float(r["Ours_vs_DARM"]) for r in rows if r["Ours_vs_DARM"]]
    fig7 = [r for r in rows if not (r["benchmark"] == "SRAD" and r["block_size"] in (16, 32)) and r["benchmark"] != "GPU_EX"]
    fig7_db = [float(r["DARM_vs_Base"]) for r in fig7 if r["DARM_vs_Base"]]
    fig7_ob = [float(r["Ours_vs_Base"]) for r in fig7 if r["Ours_vs_Base"]]
    fig7_od = [float(r["Ours_vs_DARM"]) for r in fig7 if r["Ours_vs_DARM"]]
    summary = {
        "n_all": len(rows),
        "all_DARM_vs_Base": round(geomean(all_db), 4) if all_db else None,
        "all_Ours_vs_Base": round(geomean(all_ob), 4) if all_ob else None,
        "all_Ours_vs_DARM": round(geomean(all_od), 4) if all_od else None,
        "n_fig7": len(fig7),
        "fig7_DARM_vs_Base": round(geomean(fig7_db), 4) if fig7_db else None,
        "fig7_Ours_vs_Base": round(geomean(fig7_ob), 4) if fig7_ob else None,
        "fig7_Ours_vs_DARM": round(geomean(fig7_od), 4) if fig7_od else None,
    }
    save_json(out / "table1_geomeans.json", summary)
    print("=== Table 1 Geomeans ===", json.dumps(summary, indent=2), flush=True)


if __name__ == "__main__":
    main()
