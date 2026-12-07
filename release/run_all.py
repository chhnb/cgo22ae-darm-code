#!/usr/bin/env python3
"""Unified 1-command entrypoint to reproduce Table 1 (26 CGO'22) + Table 2 (10 Native GPU)."""
from pathlib import Path
import argparse
import csv
import json
import math
import subprocess
import sys

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent


def geomean(vals):
    return math.exp(sum(math.log(v) for v in vals) / len(vals))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--suite", choices=("table1", "table2", "all"), default="all")
    ap.add_argument("--ours-opt", type=Path, default=REPO_ROOT / "build/bin/opt")
    ap.add_argument("--darm-opt", type=Path, default=Path("/home/chh/v7-results/2026-12-06-darm-artifact-baseline/provenance/darm-opt"))
    ap.add_argument("--results-root", type=Path, default=Path("/home/chh/v7-results"))
    ap.add_argument("--rocm63", type=Path, default=Path("/opt/rocm-6.3.4"))
    ap.add_argument("--out-dir", type=Path, default=REPO_ROOT / "release_out")
    ap.add_argument("--rounds", type=int, default=5)
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--filter-t1", type=str, default="")
    ap.add_argument("--filter-t2", type=str, default="")
    ap.add_argument("--build-only", action="store_true")
    args = ap.parse_args()

    out = args.out_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    common = [
        "--ours-opt", str(args.ours_opt),
        "--darm-opt", str(args.darm_opt),
        "--results-root", str(args.results_root),
        "--rocm63", str(args.rocm63),
        "--rounds", str(args.rounds),
        "--jobs", str(args.jobs),
    ]
    if args.build_only:
        common.append("--build-only")

    if args.suite in ("table1", "all"):
        cmd = [sys.executable, str(SCRIPT_DIR / "run_table1.py"), *common, "--out-dir", str(out / "table1")]
        if args.filter_t1:
            cmd += ["--filter", args.filter_t1]
        subprocess.run(cmd, check=True)

    if args.suite in ("table2", "all"):
        cmd = [sys.executable, str(SCRIPT_DIR / "run_table2.py"), *common, "--out-dir", str(out / "table2")]
        if args.filter_t2:
            cmd += ["--filter", args.filter_t2]
        subprocess.run(cmd, check=True)

    if args.build_only:
        return

    # Merge CSVs if both tables ran
    t1_csv = out / "table1/table1_cgo22.csv"
    t2_csv = out / "table2/table2_native_gpu.csv"
    if t1_csv.exists() and t2_csv.exists():
        rows = []
        with t1_csv.open() as f:
            for r in csv.DictReader(f):
                rows.append({
                    "table": "Table1_CGO22", "benchmark": f"{r['benchmark']}-bs{r['block_size']}",
                    "unit": "ms", "Base": r["Base_ms"], "DARM": r["DARM_ms"], "Ours": r["Ours_ms"],
                    "DARM_vs_Base": r["DARM_vs_Base"], "Ours_vs_Base": r["Ours_vs_Base"],
                    "Ours_vs_DARM": r["Ours_vs_DARM"], "status": r["status"],
                })
        with t2_csv.open() as f:
            for r in csv.DictReader(f):
                rows.append({
                    "table": "Table2_NativeGPU", "benchmark": r["benchmark"],
                    "unit": r["unit"], "Base": r["Base"], "DARM": r["DARM"], "Ours": r["Ours"],
                    "DARM_vs_Base": r["DARM_vs_Base"], "Ours_vs_Base": r["Ours_vs_Base"],
                    "Ours_vs_DARM": r["Ours_vs_DARM"], "status": r["status"],
                })
        merged = out / "all_36_results.csv"
        with merged.open("w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
            w.writeheader()
            w.writerows(rows)

        ob_all = [float(r["Ours_vs_Base"]) for r in rows if r["Ours_vs_Base"]]
        db_pair = [float(r["DARM_vs_Base"]) for r in rows if r["DARM_vs_Base"]]
        ob_pair = [float(r["Ours_vs_Base"]) for r in rows if r["DARM_vs_Base"] and r["Ours_vs_Base"]]
        od_pair = [float(r["Ours_vs_DARM"]) for r in rows if r["Ours_vs_DARM"]]
        comb = {
            "n_all": len(rows),
            "all_Ours_vs_Base": round(geomean(ob_all), 4),
            "n_paired": len(db_pair),
            "paired_DARM_vs_Base": round(geomean(db_pair), 4),
            "paired_Ours_vs_Base": round(geomean(ob_pair), 4),
            "paired_Ours_vs_DARM": round(geomean(od_pair), 4),
        }
        (out / "combined_geomeans.json").write_text(json.dumps(comb, indent=2) + "\n")
        print("=== Combined Geomeans ===", json.dumps(comb, indent=2), flush=True)
        print(f"Consolidated CSV: {merged}", flush=True)


if __name__ == "__main__":
    main()
