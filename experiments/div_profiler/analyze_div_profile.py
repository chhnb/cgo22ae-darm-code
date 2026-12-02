#!/usr/bin/env python3
"""
Analyze wavefront branch divergence profiles across all 33 benchmark configs
(experiments/div_profiler/div_prof_all33.json) and evaluate the probability-weighted
expected-cost formula on all regressed and gained branches.
"""
import glob
import json
import os
import re
from pathlib import Path

ROOT = Path("/Users/chh/.gemini/antigravity/scratch/cgo22ae-darm-code")
PROF_JSON = ROOT / "experiments/div_profiler/div_prof_all33.json"
U1_DIR = Path("/tmp/u1d_solo_audit")
PLANS_DIR = Path("/tmp/u1d_div_prof/plans")


def parse_u1_branches(ll_path):
    txt = Path(ll_path).read_text()
    out = set()
    fn, bb, in_fn = None, None, False
    for line in txt.splitlines():
        if line.startswith("define "):
            m = re.search(r"@([^\s(]+)\(", line)
            fn = m.group(1) if m else "?"
            in_fn, bb = True, "__entry__"
        elif in_fn and line.startswith("}"):
            in_fn = False
        elif in_fn:
            m1 = re.match(r'^([^;\s][^:]*):', line)
            m2 = re.match(r'^;\s*<label>:(\d+):', line)
            if m1:
                bb = m1.group(1).strip()
            elif m2:
                bb = m2.group(1)
            else:
                mb = re.match(r'\s*br\s+i1\s+([^,]+),\s+label\s+%([^,\s]+),\s+label\s+%([^\s,]+)', line)
                if mb:
                    out.add((fn, bb, mb.group(2).strip(), mb.group(3).strip()))
    return out


def is_loop_latch_or_bounds(row):
    c = row["cond"]
    if "exitcond" in c:
        return True
    # Entry thread-bounds checks (tid < N -> cleanup/exit)
    if row["bb"] in ("entry", "__entry__") and row["F"] in ("cleanup", "if.end", "exit", "5558", "438"):
        return True
    return False


def main():
    prof = json.loads(PROF_JSON.read_text())

    # 1. Distribution of p_both across ALL merged divergent branches in all 33 configs
    merged_exec = []
    merged_zero = []
    per_cfg = {}

    for cid, rows in sorted(prof.items()):
        u1_ll = U1_DIR / f"{cid}.ll"
        u1_set = parse_u1_branches(u1_ll)
        c_exec, c_zero = [], []
        for r in rows:
            changed = (r["fn"], r["bb"], r["T"], r["F"]) not in u1_set
            if not changed:
                continue
            if is_loop_latch_or_bounds(r):
                continue
            # Also exclude loop backedges whose target is an earlier block name starting with for.body / while.cond / while.body
            if r["T"] in ("for.body", "for.body61", "for.body166", "for.body18", "while.cond", "while.body", "199") or \
               r["F"] in ("for.body", "for.body61", "for.body166", "for.body18", "while.cond", "while.body", "199"):
                if "inc" in r["bb"] or "latch" in r["bb"] or "end218" in r["bb"] or r["bb"] == "5559":
                    continue
            item = dict(r, cid=cid)
            if r["total_wf"] > 0:
                merged_exec.append(item)
                c_exec.append(item)
            else:
                merged_zero.append(item)
                c_zero.append(item)
        if c_exec or c_zero:
            per_cfg[cid] = (c_exec, c_zero)

    print(f"=== 33-Config Merged Divergent Branch p_both Distribution ===")
    print(f"Total merged non-latch branches: {len(merged_exec) + len(merged_zero)} "
          f"(executed={len(merged_exec)}, never-reached={len(merged_zero)})")

    buckets = [
        ("p_both == 0.00 (purely coherent)", lambda p: p == 0.0),
        ("0.00 < p_both <= 0.05 (highly coherent)", lambda p: 0.0 < p <= 0.05),
        ("0.05 < p_both <= 0.20 (mostly coherent)", lambda p: 0.05 < p <= 0.20),
        ("0.20 < p_both <= 0.50 (mixed)", lambda p: 0.20 < p <= 0.50),
        ("0.50 < p_both <= 0.80 (divergent)", lambda p: 0.50 < p <= 0.80),
        ("0.80 < p_both <  1.00 (highly divergent)", lambda p: 0.80 < p < 1.0),
        ("p_both == 1.00 (100% divergent)", lambda p: p == 1.0),
    ]
    print("\n--- Histogram (all executed merged branches) ---")
    for label, fn in buckets:
        cnt = sum(1 for x in merged_exec if fn(x["p_both"]))
        pct = 100.0 * cnt / len(merged_exec) if merged_exec else 0.0
        print(f"  {label:42s}: {cnt:4d} ({pct:5.1f}%)")

    # Per-config summary
    print("\n--- Per-Config Merged Branch p_both Summary ---")
    print(f"{'config':18s} {'exec':>4s} {'zero':>4s} {'min':>7s} {'med':>7s} {'max':>7s} {'<=0.05':>6s} {'<=0.20':>6s} {'>=0.80':>6s}")
    for cid, (ce, cz) in sorted(per_cfg.items()):
        ps = sorted(x["p_both"] for x in ce)
        if ps:
            mn, md, mx = ps[0], ps[len(ps)//2], ps[-1]
            c05 = sum(1 for p in ps if p <= 0.05)
            c20 = sum(1 for p in ps if p <= 0.20)
            c80 = sum(1 for p in ps if p >= 0.80)
            print(f"{cid:18s} {len(ce):4d} {len(cz):4d} {mn:7.4f} {md:7.4f} {mx:7.4f} {c05:6d} {c20:6d} {c80:6d}")
        else:
            print(f"{cid:18s} {len(ce):4d} {len(cz):4d}     N/A     N/A     N/A      0      0      0")

    # Print all low-p_both (<= 0.20) executed merged branches across NON-BIT/NON-PCM-unrolled configs
    print("\n--- Notable Low-p_both (<= 0.20) Executed Merged Branches (sample per config) ---")
    for cid, (ce, _) in sorted(per_cfg.items()):
        low = [x for x in ce if x["p_both"] <= 0.20]
        if not low:
            continue
        print(f"  {cid} ({len(low)} branches <= 0.20):")
        for x in sorted(low, key=lambda r: r["p_both"])[:6]:
            print(f"    bb={x['bb']:18s} cond={x['cond']:14s} pL={x['p_L']:.4f} pR={x['p_R']:.4f} p_both={x['p_both']:.4f} (wf={x['total_wf']})")

    # 2. Exact Probability-Weighted Expected Cost Formula Evaluation
    # User formula:
    #   Saved = sum_{merged} p_both * w
    #   Extra = sum_{L_spec} (1 - p_L) * W + sum_{R_spec} (1 - p_R) * W + sum sigma + Guard_weighted
    # We report BOTH:
    #   Net_strict = Saved - Extra                          (literally user's formula, no outer branch credit)
    #   Net_full   = Saved + OuterBrCredit - Extra          (including weighted outer branch credit: p_both*7 + (1-p_both)*4)
    # Guard weighting:
    #   1-way-L guard: p_L * 4.0 + (1 - p_L) * 3.0   (wait: also check p_L * 4.0 as pure probability-weighted!)
    #   Let's check BOTH Guard_pw (1-way-L: p_L*4, 1-way-R: p_R*4, 2-way: p_both*7 + (1-p_both)*4)
    #   and Guard_unw (4*n1w + 7*n2w).

    def get_br(cid, bb_name):
        for r in prof[cid]:
            if r["bb"] == bb_name:
                return r
        raise KeyError(f"{cid}:{bb_name}")

    # Build exact case list from our dumped plans + exact profiles
    cases = [
        # --- REGRESSED ---
        {
            "group": "REGRESS", "cid": "hydro_cal", "label": "bb=533 (%489/U1c, %534/orig, bc==6)",
            "kind": "R2R (cold)", "gpu_delta": "-17.1% (total)",
            "pL": 0.0, "pR": 0.0, "p_both": 0.0, "wf": 0,
            "w_sum": 1092.0, "WL": 1.0, "WR": 1.0, "sigma": 8.0, "n1L": 0, "n1R": 2, "n2": 0, "has_outer": True,
            "note": "0 wavefronts reach bb=533 (parent bb=508 has p_both=0.0000); static-only",
        },
        {
            "group": "REGRESS", "cid": "hydro_cal", "label": "bb=3617 (%3618, U1b new B2B)",
            "kind": "B2B", "gpu_delta": "-1.2% (U1b)",
            "pL": get_br("hydro_cal", "3617")["p_L"],
            "pR": get_br("hydro_cal", "3617")["p_R"],
            "p_both": get_br("hydro_cal", "3617")["p_both"],
            "wf": get_br("hydro_cal", "3617")["total_wf"],
            "w_sum": 63.0, "WL": 34.5, "WR": 749.0, "sigma": 3.0, "n1L": 1, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "U1b dropped SpecCost -> speculated 227 ops (WR=749) on 44.4% non-R waves",
        },
        {
            "group": "REGRESS", "cid": "hydro_cal", "label": "bb=3895 (%3896, U1b new B2B)",
            "kind": "B2B", "gpu_delta": "-1.2% (U1b)",
            "pL": get_br("hydro_cal", "3895")["p_L"],
            "pR": get_br("hydro_cal", "3895")["p_R"],
            "p_both": get_br("hydro_cal", "3895")["p_both"],
            "wf": get_br("hydro_cal", "3895")["total_wf"],
            "w_sum": 69.0, "WL": 33.5, "WR": 749.0, "sigma": 7.0, "n1L": 1, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "U1b dropped SpecCost -> speculated 227 ops (WR=749) on 50.1% non-R waves",
        },
        {
            "group": "REGRESS", "cid": "hydro_cal", "label": "bb=3615 (%3616, U1c hot R2R)",
            "kind": "R2R", "gpu_delta": "-16.1% (U1c)",
            "pL": get_br("hydro_cal", "3615")["p_L"],
            "pR": get_br("hydro_cal", "3615")["p_R"],
            "p_both": get_br("hydro_cal", "3615")["p_both"],
            "wf": get_br("hydro_cal", "3615")["total_wf"],
            "w_sum": 795.5, "WL": 26.0, "WR": 3.5, "sigma": 9.0 + 5.0, "n1L": 0, "n1R": 0, "n2": 1, "has_outer": True,
            "note": "99.16% coherent (10.4M wf); cascades with bb=3617/3895 into merged.bb482",
        },
        {
            "group": "REGRESS", "cid": "hydro_cal", "label": "bb=3134/3375 (mw.elseif.gate243, U1c B2R)",
            "kind": "B2R (eff p_Match)", "gpu_delta": "-16.1% (U1c)",
            "pL": get_br("hydro_cal", "3134")["p_R"], # mw.elseif247 = false arm of 3134 (0.3257)
            "pR": get_br("hydro_cal", "3615")["p_R"] + get_br("hydro_cal", "3893")["p_R"], # Match=merged.bb402 (0.0213)
            "p_both": min(get_br("hydro_cal", "3134")["p_both"], get_br("hydro_cal", "3615")["p_R"] + get_br("hydro_cal", "3893")["p_R"]),
            "wf": get_br("hydro_cal", "3134")["total_wf"],
            "w_sum": 772.0, "WL": 5.0, "WR": 71.5, "sigma": 8.0, "n1L": 0, "n1R": 0, "n2": 1, "has_outer": True,
            "note": "B2R Match block merged.bb402 reached by only 2.13% of waves!",
        },
        {
            "group": "REGRESS", "cid": "athena_hlld", "label": "if.else715 (%cmp716) [outer p only]",
            "kind": "B2R (outer p)", "gpu_delta": "-3.6% (U1b)",
            "pL": get_br("athena_hlld", "if.else715")["p_L"],
            "pR": get_br("athena_hlld", "if.else715")["p_R"],
            "p_both": get_br("athena_hlld", "if.else715")["p_both"],
            "wf": get_br("athena_hlld", "if.else715")["total_wf"],
            "w_sum": 28.0, "WL": 0.0, "WR": 140.0, "sigma": 1.0, "n1L": 0, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "Outer %cmp716 is p_both=1.0, BUT Match block if.else839 has p=0.0000!",
        },
        {
            "group": "REGRESS", "cid": "athena_hlld", "label": "if.else715/739 [eff p(Match=if.else839)]",
            "kind": "B2R (eff p_Match)", "gpu_delta": "-3.6% (U1b)",
            "pL": 1.0,
            "pR": get_br("athena_hlld", "if.else801")["p_R"], # 0.0000!
            "p_both": get_br("athena_hlld", "if.else801")["p_R"], # 0.0000!
            "wf": get_br("athena_hlld", "if.else715")["total_wf"],
            "w_sum": 28.0, "WL": 0.0, "WR": 140.0, "sigma": 1.0, "n1L": 0, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "Match=if.else839 never executes (p=0); B2R speculates 35 dead FP64 ops (WR=140)!",
        },
        {
            "group": "REGRESS", "cid": "su2_ausm_up", "label": "if.end (%cmp132 -> if.else/if.then133)",
            "kind": "B2B", "gpu_delta": "-0.8% (U1b)",
            "pL": get_br("su2_ausm_up", "if.end")["p_L"],
            "pR": get_br("su2_ausm_up", "if.end")["p_R"],
            "p_both": get_br("su2_ausm_up", "if.end")["p_both"],
            "wf": get_br("su2_ausm_up", "if.end")["total_wf"],
            "w_sum": 8.0, "WL": 0.0, "WR": 40.0, "sigma": 10.0, "n1L": 1, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "p_both=1.0! Net_no_outer=-6.0, Net_with_outer=+1.0 (razor-thin, ISA +2, lost inline f64 const)",
        },
        {
            "group": "REGRESS*", "cid": "pcm_bs64", "label": "entry (%cmp) [new B2R] + for.body18",
            "kind": "B2R / R2R", "gpu_delta": "-0.6% (U1a/b)",
            "pL": get_br("pcm_bs64", "entry")["p_L"],
            "pR": get_br("pcm_bs64", "entry")["p_R"],
            "p_both": get_br("pcm_bs64", "entry")["p_both"],
            "wf": get_br("pcm_bs64", "entry")["total_wf"],
            "w_sum": 1.0, "WL": 1.0, "WR": 0.0, "sigma": 0.0, "n1L": 0, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "entry p_both=0; main slowdown is VGPR 32->33 crossing 8->7 waves occupancy tier",
        },
        # --- GAINED ---
        {
            "group": "GAIN", "cid": "rsbench_faddeeva", "label": "if.end (%cmp10 -> if.then11/if.else)",
            "kind": "B2B", "gpu_delta": "+8.9%/LG (+2.0%/v3)",
            "pL": get_br("rsbench_faddeeva", "if.end")["p_L"],
            "pR": get_br("rsbench_faddeeva", "if.end")["p_R"],
            "p_both": get_br("rsbench_faddeeva", "if.end")["p_both"],
            "wf": get_br("rsbench_faddeeva", "if.end")["total_wf"],
            "w_sum": 196.0, "WL": 52.0, "WR": 8.0, "sigma": 40.0, "n1L": 3, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "100% divergent; huge DivBenefit=196 overwhelms 3x 1way-L guards",
        },
        {
            "group": "GAIN", "cid": "pcm_bs128", "label": "for.body18 (%69 -> body25/body61)",
            "kind": "B2B", "gpu_delta": "+7.1%/v3",
            "pL": get_br("pcm_bs128", "for.body18")["p_L"],
            "pR": get_br("pcm_bs128", "for.body18")["p_R"],
            "p_both": get_br("pcm_bs128", "for.body18")["p_both"],
            "wf": get_br("pcm_bs128", "for.body18")["total_wf"],
            "w_sum": 1621.0, "WL": 79.0, "WR": 77.0, "sigma": 262.0, "n1L": 0, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "100% divergent (4.19M wf); massive Net=+1366",
        },
        {
            "group": "GAIN", "cid": "pcm_bs128", "label": "if.end110 (%70, B2R w/ body166.pre)",
            "kind": "B2R (p_Match=1.0)", "gpu_delta": "+7.1%/v3",
            "pL": get_br("pcm_bs128", "if.end110")["p_L"],
            "pR": get_br("pcm_bs128", "if.else157")["p_R"], # 1.0000!
            "p_both": min(get_br("pcm_bs128", "if.end110")["p_both"], get_br("pcm_bs128", "if.else157")["p_R"]),
            "wf": get_br("pcm_bs128", "if.end110")["total_wf"],
            "w_sum": 1621.0, "WL": 79.0, "WR": 77.0, "sigma": 262.0 + 2.0, "n1L": 0, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "Both outer if.end110 AND Match block body166.pre have p=1.0000!",
        },
        {
            "group": "GAIN", "cid": "cholla_exact", "label": "for.cond.cleanup (%cmp135, R2R iso=1)",
            "kind": "R2R (10 pairs)", "gpu_delta": "+2.6%/v3",
            "pL": get_br("cholla_exact", "for.cond.cleanup")["p_L"],
            "pR": get_br("cholla_exact", "for.cond.cleanup")["p_R"],
            "p_both": get_br("cholla_exact", "for.cond.cleanup")["p_both"],
            "wf": get_br("cholla_exact", "for.cond.cleanup")["total_wf"],
            # Sum across iso=1 pairs: (190/171: 40/4/5/5) + (199/180: 34/4/0/0) + (210/142: 32/4/5/5) + (221/153: 50/8/12/4) + (216/148: 13.6/2/0/0) + empty/header pairs (WL=1+2+1=4, WR=1+2+1=4) + r2r.cond.sel/flip (~22)
            # Exact R2R gain in AUDIT_ALIGN = 134.60, with w_sum = 169.6, sigma_total = 42.0 (22 data + 20 r2r.cond.sel), outer +7 -> 169.6 - 42.0 + 7.0 = 134.6!
            "w_sum": 169.6, "WL": 32.0, "WR": 24.0, "sigma": 42.0, "n1L": 0, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "Outer p_both=1.0000, all 8 inner branches p_both=0.929..1.000",
        },
        {
            "group": "GAIN", "cid": "cholla_exact", "label": "r2r.cond.sel43 (merged.bb36/35, U1b new)",
            "kind": "B2B (post-R2R)", "gpu_delta": "+2.6%/v3",
            "pL": 0.5 * (get_br("cholla_exact", "if.then138")["p_L"] + get_br("cholla_exact", "if.else206")["p_L"]),
            "pR": 0.5 * (get_br("cholla_exact", "if.then138")["p_R"] + get_br("cholla_exact", "if.else206")["p_R"]),
            "p_both": 0.5 * (get_br("cholla_exact", "if.then138")["p_both"] + get_br("cholla_exact", "if.else206")["p_both"]),
            "wf": 4096,
            "w_sum": 13.6, "WL": 30.0, "WR": 0.0, "sigma": 15.0, "n1L": 1, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "Avg of if.then138 (p_both=0.929) & if.else206 (p_both=0.982); Net_with_outer=+0.8",
        },
        {
            "group": "GAIN", "cid": "cholla_exact", "label": "for.body (%cmp68) & if.end92 (%cmp93)",
            "kind": "B2B (in loop)", "gpu_delta": "+2.6%/v3",
            "pL": get_br("cholla_exact", "for.body")["p_L"],
            "pR": get_br("cholla_exact", "for.body")["p_R"],
            "p_both": get_br("cholla_exact", "for.body")["p_both"],
            "wf": get_br("cholla_exact", "for.body")["total_wf"],
            "w_sum": 26.0, "WL": 8.0, "WR": 0.0, "sigma": 12.0, "n1L": 0, "n1R": 0, "n2": 1, "has_outer": True,
            "note": "100% divergent (24,576 wf, 6 loop iters); Net_with_outer=+14.0",
        },
        {
            "group": "GAIN", "cid": "pcm_bs32", "label": "for.body18 (%21 -> body25/body61)",
            "kind": "R2R (loop)", "gpu_delta": "+1.2%/v3",
            "pL": get_br("pcm_bs32", "for.body18")["p_L"],
            "pR": get_br("pcm_bs32", "for.body18")["p_R"],
            "p_both": get_br("pcm_bs32", "for.body18")["p_both"],
            "wf": get_br("pcm_bs32", "for.body18")["total_wf"],
            "w_sum": 228.0, "WL": 57.0, "WR": 50.0, "sigma": 33.0, "n1L": 0, "n1R": 0, "n2": 0, "has_outer": True,
            "note": "100% divergent; U1a empirical sigma cut ISA 613->588",
        },
    ]

    print("\n================ EXACT EXPECTED-COST EVALUATION ================")
    hdr = f"{'Grp':8s} {'Benchmark':16s} {'Branch':40s} {'pL':>6s} {'pR':>6s} {'pBoth':>6s} | {'Saved':>7s} {'SpecEx':>7s} {'Sig':>5s} {'Grd':>5s} | {'NetNoO':>8s} {'Net+O':>8s} | {'GPU':16s}"
    print(hdr)
    print("-" * len(hdr))
    for c in cases:
        pL, pR, pB = c["pL"], c["pR"], c["p_both"]
        saved = pB * c["w_sum"]
        spec_ex = (1.0 - pL) * c["WL"] + (1.0 - pR) * c["WR"]
        # Probability-weighted guard segment cost:
        #   1-way-L: pL * 4.0 (or unweighted 4.0 when pL~1)
        #   1-way-R: pR * 4.0
        #   2-way  : pB * 7.0 + (1 - pB) * 4.0
        grd = c["n1L"] * (pL * 4.0) + c["n1R"] * (pR * 4.0) + c["n2"] * (pB * 7.0 + (1.0 - pB) * 4.0)
        extra = spec_ex + c["sigma"] + grd
        net_no_outer = saved - extra
        outer_cr = (pB * 7.0 + (1.0 - pB) * 4.0) if (c["has_outer"] and c["wf"] > 0) else 0.0
        net_with_outer = saved + outer_cr - extra
        print(f"{c['group']:8s} {c['cid']:16s} {c['label'][:40]:40s} {pL:6.4f} {pR:6.4f} {pB:6.4f} | "
              f"{saved:7.1f} {spec_ex:7.1f} {c['sigma']:5.1f} {grd:5.1f} | "
              f"{net_no_outer:+8.1f} {net_with_outer:+8.1f} | {c['gpu_delta']:16s}")

    # Save structured summary JSON
    out_summary = {
        "total_merged_exec": len(merged_exec),
        "total_merged_zero": len(merged_zero),
        "histogram": [
            {"bucket": lbl, "count": sum(1 for x in merged_exec if fn(x["p_both"]))}
            for lbl, fn in buckets
        ],
        "cases": cases,
    }
    (ROOT / "experiments/div_profiler/div_prof_analysis.json").write_text(json.dumps(out_summary, indent=2))


if __name__ == "__main__":
    main()
