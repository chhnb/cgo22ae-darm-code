#!/usr/bin/env python3
"""
Generate publication-quality speedup & ISA charts from reproduce_all.py outputs.

Usage:
  python3 scripts/plot_results.py \
      --summary /tmp/ddg_cfmelder_repro/results_summary.json \
      --fig7 /tmp/darm_fig7_results.json \
      --out-dir /tmp/ddg_cfmelder_repro/plots
"""

import argparse
import json
import math
from collections import OrderedDict
from pathlib import Path


def geomean(vals):
    vals = [v for v in vals if v and v > 0]
    return math.exp(sum(math.log(v) for v in vals) / len(vals)) if vals else 1.0


def plot_oss_and_apps(summary, out_dir, plt, np):
    labels, sw_v, ddg_v = [], [], []
    if summary.get("oss"):
        for r in summary["oss"]:
            labels.append(r["case"].replace("_", "\n"))
            sw_v.append(r["sw_spd"] if r.get("sw_spd") else np.nan)
            ddg_v.append(r["ddg_spd"] if r.get("ddg_spd") else 1.0)
    if summary.get("hydro_cal") and summary["hydro_cal"].get("variants", {}).get("DDG-Ours"):
        hc = summary["hydro_cal"]["variants"]["DDG-Ours"]
        labels.append("hydro-cal\n(Flux)")
        sw_v.append(np.nan)
        ddg_v.append(hc["flux_spd"])

    if not labels:
        return None

    labels.append("GeoMean")
    sw_clean = [v for v in sw_v if not np.isnan(v)]
    sw_v.append(geomean(sw_clean) if sw_clean else np.nan)
    ddg_v.append(geomean(ddg_v))

    fig, ax = plt.subplots(figsize=(12.5, 4.5), dpi=180)
    x = np.arange(len(labels))
    w = 0.34
    ax.bar(x - w / 2, [0 if np.isnan(v) else v for v in sw_v], width=w,
           label="DARM-SW (CGO'22)", color="#f97316", edgecolor="#222", linewidth=0.5)
    ax.bar(x + w / 2, ddg_v, width=w,
           label="DDG-Ours (Default)", color="#0ea5e9", edgecolor="#222", linewidth=0.5)
    ax.axhline(1.0, color="#666", linestyle="--", linewidth=0.9)
    ax.axvline(len(labels) - 1.5, color="#888", linestyle=":", linewidth=1.0)
    for i, v in enumerate(sw_v):
        if np.isnan(v):
            ax.text(x[i] - w / 2, 0.80, "N/A", ha="center", va="bottom", fontsize=7.5, color="#b91c1c")
        else:
            ax.text(x[i] - w / 2, v + 0.008, f"{v:.2f}x", ha="center", va="bottom", fontsize=7.5, color="#9a3412")
    for i, v in enumerate(ddg_v):
        ax.text(x[i] + w / 2, v + 0.008, f"{v:.2f}x", ha="center", va="bottom", fontsize=7.5, fontweight="bold", color="#0369a1")

    ax.set_xticks(x)
    ax.set_xticklabels(labels, fontsize=8.5)
    ax.set_ylabel("Speedup over Baseline (higher is better)")
    ax.set_title(f"Open-Source Scientific & Real-World GPU Speedups ({summary.get('arch', 'gfx906')})")
    ax.set_ylim(0.78, max(ddg_v) + 0.10)
    ax.grid(axis="y", linestyle=":", alpha=0.5)
    ax.legend(loc="upper left", fontsize=9)
    plt.tight_layout()
    out = out_dir / "oss_and_apps_speedups.png"
    plt.savefig(out)
    plt.close(fig)
    return out


def plot_fig7(fig7_rows, out_dir, plt, np):
    grouped = OrderedDict()
    for r in fig7_rows:
        grouped.setdefault((r["bench"], r["bs"]), {})[r["mode"]] = r

    labels, sw_v, ddg_v = [], [], []
    for (bench, bs), m in grouped.items():
        if not all(k in m for k in ("Base", "DARM-SW", "DDG-B2B")):
            continue
        bt = m["Base"]["time_ms"]
        labels.append(f"{bench}-{bs}")
        sw_v.append(bt / m["DARM-SW"]["time_ms"])
        ddg_v.append(bt / m["DDG-B2B"]["time_ms"])

    if not labels:
        return None

    labels.append(f"GeoMean\n({len(labels)} cfg)")
    sw_v.append(geomean(sw_v))
    ddg_v.append(geomean(ddg_v))

    fig, ax = plt.subplots(figsize=(15.0, 4.8), dpi=180)
    x = np.arange(len(labels))
    w = 0.36
    ax.bar(x - w / 2, sw_v, width=w, label="DARM-SW (CGO'22)", color="#f97316", edgecolor="#222", linewidth=0.45)
    ax.bar(x + w / 2, ddg_v, width=w, label="DDG-Ours (Default)", color="#0ea5e9", edgecolor="#222", linewidth=0.45)
    ax.axhline(1.0, color="#666", linestyle="--", linewidth=0.9)
    ax.axvline(len(labels) - 1.5, color="#888", linestyle=":", linewidth=1.0)
    for i, v in enumerate(ddg_v):
        if v > 1.12 or i == len(labels) - 1:
            ax.text(x[i] + w / 2, v + 0.01, f"{v:.2f}x", ha="center", va="bottom", fontsize=7, fontweight="bold", color="#0369a1")

    ax.set_xticks(x)
    ax.set_xticklabels(labels, rotation=45, ha="right", fontsize=8)
    ax.set_ylabel("Speedup over Baseline (higher is better)")
    ax.set_title("CGO'22 DARM Figure 7 Multi-Block-Size Sweep")
    ax.set_ylim(0.85, max(ddg_v) + 0.10)
    ax.grid(axis="y", linestyle=":", alpha=0.5)
    ax.legend(loc="upper right", fontsize=9)
    plt.tight_layout()
    out = out_dir / "fig7_speedups.png"
    plt.savefig(out)
    plt.close(fig)
    return out


def main():
    ap = argparse.ArgumentParser(description="Plot DDG-CFMelder evaluation charts")
    ap.add_argument("--summary", default="/tmp/ddg_cfmelder_repro/results_summary.json")
    ap.add_argument("--fig7", default="/tmp/darm_fig7_results.json")
    ap.add_argument("--out-dir", default="/tmp/ddg_cfmelder_repro/plots")
    args = ap.parse_args()

    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        import numpy as np
    except ImportError as exc:
        print(f"[PLOT] Skipped chart generation ({exc}; install matplotlib & numpy to enable)")
        return

    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    summary_p = Path(args.summary)
    if summary_p.exists():
        p = plot_oss_and_apps(json.loads(summary_p.read_text()), out_dir, plt, np)
        if p:
            print(f"[PLOT] {p}")

    fig7_p = Path(args.fig7)
    if not fig7_p.exists():
        fallback = Path(__file__).resolve().parent.parent / "test_b2b/darm_fig7_results.json"
        if fallback.exists():
            fig7_p = fallback
    if fig7_p.exists():
        p = plot_fig7(json.loads(fig7_p.read_text()), out_dir, plt, np)
        if p:
            print(f"[PLOT] {p}")


if __name__ == "__main__":
    main()
