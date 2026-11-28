#!/usr/bin/env python3
"""Plot CGO'22 DARM Figure 7 multi-block-size comparison (BF vs DARM-SW vs DDG-B2B)
and print full summary statistics."""

import json
import math
import os
import shutil
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
JSON_PATH = os.path.join(SCRIPT_DIR, "darm_fig7_results.json")
OUT_PNG = os.path.join(SCRIPT_DIR, "fig7_speedups_gfx906.png")
ARTIFACT_PNG = "/Users/chh/.gemini/antigravity/brain/99d8a37e-4ab6-4ba1-98a8-0766f7e6616d/fig7_speedups_gfx906.png"


def geomean(vals):
    return math.exp(sum(math.log(v) for v in vals) / len(vals))


def main():
    data = json.load(open(JSON_PATH))
    by_key = {}
    keys = []
    for r in data:
        by_key[(r["bench"], r["bs"], r["mode"])] = r
        k = (r["bench"], r["bs"])
        if k not in keys:
            keys.append(k)

    print(f"{'Config':<10} | {'Base(ms)':>9} | {'BF':>7} {'SW':>7} {'DDG':>7} {'DDG/SW':>7} | {'VGPR(SW->DDG)':>13} | {'EXEC(SW->DDG)':>13} | {'Mask(SW->DDG)':>13} | {'ISA(SW->DDG)':>12}")
    print("-" * 124)

    labels = []
    bf_vals, sw_vals, ddg_vals = [], [], []
    per_bench = {}

    for b, bs in keys:
        rb = by_key[(b, bs, "Base")]
        rbf = by_key[(b, bs, "BF")]
        rsw = by_key[(b, bs, "DARM-SW")]
        rddg = by_key[(b, bs, "DDG-B2B")]

        sp_bf = rbf["speedup_vs_base"]
        sp_sw = rsw["speedup_vs_base"]
        sp_ddg = rddg["speedup_vs_base"]
        ddg_over_sw = rsw["time_ms"] / rddg["time_ms"]

        lbl = f"{b}-{bs}"
        labels.append(lbl)
        bf_vals.append(sp_bf)
        sw_vals.append(sp_sw)
        ddg_vals.append(sp_ddg)
        per_bench.setdefault(b, []).append((sp_bf, sp_sw, sp_ddg, ddg_over_sw))

        print(
            f"{lbl:<10} | {rb['time_ms']:>9.2f} | "
            f"{sp_bf:>6.3f}x {sp_sw:>6.3f}x {sp_ddg:>6.3f}x {ddg_over_sw:>6.3f}x | "
            f"{rsw['isa']['vgpr']:>5} -> {rddg['isa']['vgpr']:<5} | "
            f"{rsw['isa']['exec']:>5} -> {rddg['isa']['exec']:<5} | "
            f"{rsw['isa']['mask']:>5} -> {rddg['isa']['mask']:<5} | "
            f"{rsw['isa']['isa']:>5} -> {rddg['isa']['isa']:<5}"
        )

    print("-" * 124)
    gm_bf = geomean(bf_vals)
    gm_sw = geomean(sw_vals)
    gm_ddg = geomean(ddg_vals)
    print(f"{'GEOMEAN-25':<10} | {'-':>9} | {gm_bf:>6.3f}x {gm_sw:>6.3f}x {gm_ddg:>6.3f}x {gm_ddg/gm_sw:>6.3f}x")

    active_idx = [
        i for i, (b, bs) in enumerate(keys)
        if by_key[(b, bs, "DARM-SW")]["stats"]["meld"] > 0 or by_key[(b, bs, "DDG-B2B")]["stats"]["meld"] > 0
    ]
    agm_bf = geomean([bf_vals[i] for i in active_idx])
    agm_sw = geomean([sw_vals[i] for i in active_idx])
    agm_ddg = geomean([ddg_vals[i] for i in active_idx])
    print(f"{'ACTIVE-21':<10} | {'-':>9} | {agm_bf:>6.3f}x {agm_sw:>6.3f}x {agm_ddg:>6.3f}x {agm_ddg/agm_sw:>6.3f}x")

    print("\nPer-Benchmark Geometric Mean:")
    for b, rows in per_bench.items():
        gbf = geomean([r[0] for r in rows])
        gsw = geomean([r[1] for r in rows])
        gddg = geomean([r[2] for r in rows])
        print(f"  {b:<5}: BF={gbf:.4f}x | DARM-SW={gsw:.4f}x | DDG-B2B={gddg:.4f}x | DDG/SW={gddg/gsw:.4f}x")

    # Append GeoMean bar to plot
    plot_labels = labels + ["GeoMean\n(All 25)"]
    plot_bf = bf_vals + [gm_bf]
    plot_sw = sw_vals + [gm_sw]
    plot_ddg = ddg_vals + [gm_ddg]

    # Build a crisp 2-panel Figure 7 chart
    fig, (ax1, ax2) = plt.subplots(
        2, 1, figsize=(16, 8.8), gridspec_kw={"height_ratios": [1.55, 1.0]}, constrained_layout=True
    )

    x = np.arange(len(plot_labels))
    w = 0.27

    ax1.axhline(1.0, color="#555555", linestyle="--", linewidth=1.0, zorder=1)
    b1 = ax1.bar(x - w, plot_bf, w, label="Branch Fusion (BF)", color="#94A3B8", edgecolor="#475569", linewidth=0.6, zorder=3)
    b2 = ax1.bar(x, plot_sw, w, label="DARM-SW (Original Smith-Waterman)", color="#3B82F6", edgecolor="#1D4ED8", linewidth=0.6, zorder=3)
    b3 = ax1.bar(x + w, plot_ddg, w, label="DDG-B2B (Ours: DDG + AMDGPU NetGain + 3-State)", color="#10B981", edgecolor="#047857", linewidth=0.6, zorder=3)

    # Highlight separators between benchmark groups
    group_ends = [3.5, 7.5, 10.5, 14.5, 18.5, 20.5, 24.5]
    for gx in group_ends:
        ax1.axvline(gx, color="#CBD5E1", linestyle=":", linewidth=1.0, zorder=2)

    # Annotate notable wins on top of DDG-B2B bars
    for i, val in enumerate(plot_ddg):
        if val >= 1.10 or i == len(plot_ddg) - 1:
            ax1.text(x[i] + w, val + 0.012, f"{val:.2f}×", ha="center", va="bottom", fontsize=7.5, fontweight="bold", color="#065F46")

    ax1.set_xticks(x)
    ax1.set_xticklabels(plot_labels, rotation=38, ha="right", fontsize=8.5)
    ax1.set_ylabel("Speedup over Baseline (higher is better)", fontsize=10, fontweight="bold")
    ax1.set_ylim(0.88, 1.49)
    ax1.set_title(
        "CGO'22 DARM Artifact Full Multi-Block-Size Speedup Comparison on AMD Radeon VII (gfx906, ROCm 6.3.3)",
        fontsize=12.5, fontweight="bold", pad=10,
    )
    ax1.grid(axis="y", linestyle="--", alpha=0.35, zorder=0)
    ax1.legend(loc="upper right", frameon=True, fontsize=9.5, ncol=3)

    # Panel 2: EXEC Mask Switches & ISA Size Reduction (DDG-B2B relative to DARM-SW) on key B2B-heavy configs
    focus_keys = [
        ("PCM", 32), ("PCM", 64), ("PCM", 128), ("PCM", 256),
        ("LUD", 8), ("LUD", 16), ("LUD", 32), ("LUD", 64),
        ("SRAD", 16), ("SRAD", 32),
    ]
    f_labels = [f"{b}-{bs}" for b, bs in focus_keys]
    exec_ratio = []
    mask_ratio = []
    isa_ratio = []
    for b, bs in focus_keys:
        rsw = by_key[(b, bs, "DARM-SW")]["isa"]
        rddg = by_key[(b, bs, "DDG-B2B")]["isa"]
        exec_ratio.append(100.0 * rddg["exec"] / max(1, rsw["exec"]))
        mask_ratio.append(100.0 * rddg["mask"] / max(1, rsw["mask"]))
        isa_ratio.append(100.0 * rddg["isa"] / max(1, rsw["isa"]))

    fx = np.arange(len(f_labels))
    fw = 0.25
    ax2.axhline(100.0, color="#EF4444", linestyle="--", linewidth=1.0, label="DARM-SW = 100%", zorder=1)
    exec_plot = [min(v, 210.0) for v in exec_ratio]
    mask_plot = [min(v, 210.0) for v in mask_ratio]
    isa_plot = [min(v, 210.0) for v in isa_ratio]
    ax2.bar(fx - fw, exec_plot, fw, label="EXEC Mask Ops (% of DARM-SW)", color="#6366F1", edgecolor="#4338CA", linewidth=0.6, zorder=3)
    ax2.bar(fx, mask_plot, fw, label="v_cndmask Ops (% of DARM-SW)", color="#F59E0B", edgecolor="#B45309", linewidth=0.6, zorder=3)
    ax2.bar(fx + fw, isa_plot, fw, label="Total gfx906 ISA (% of DARM-SW)", color="#14B8A6", edgecolor="#0F766E", linewidth=0.6, zorder=3)

    for i in range(len(f_labels)):
        ax2.text(fx[i] - fw, exec_plot[i] + 3, f"{exec_ratio[i]:.0f}%", ha="center", va="bottom", fontsize=7, color="#312E81")
        ax2.text(fx[i], mask_plot[i] + 3, f"{mask_ratio[i]:.0f}%", ha="center", va="bottom", fontsize=7, color="#92400E")
        ax2.text(fx[i] + fw, isa_plot[i] + 3, f"{isa_ratio[i]:.0f}%", ha="center", va="bottom", fontsize=7, color="#115E59")

    ax2.set_xticks(fx)
    ax2.set_xticklabels(f_labels, fontsize=9)
    ax2.set_ylabel("% of DARM-SW (lower is better)", fontsize=10, fontweight="bold")
    ax2.set_ylim(0, 235)
    ax2.set_title("AMDGPU (gfx906) Static Code Quality: DDG-B2B vs DARM-SW on B2B-Heavy Benchmarks (PCM, LUD, SRAD)", fontsize=11, fontweight="bold")
    ax2.grid(axis="y", linestyle="--", alpha=0.35, zorder=0)
    ax2.legend(loc="upper right", frameon=True, fontsize=8.5, ncol=4)

    fig.savefig(OUT_PNG, dpi=180)
    print(f"\nSaved chart to:\n  {OUT_PNG}")
    if os.path.isdir(os.path.dirname(ARTIFACT_PNG)):
        shutil.copyfile(OUT_PNG, ARTIFACT_PNG)
        print(f"  {ARTIFACT_PNG}")


if __name__ == "__main__":
    main()
