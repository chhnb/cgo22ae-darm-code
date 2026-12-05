#!/usr/bin/env python3
"""Compute and print all v6_greedy (g2 & g3) tables strictly from raw JSON files."""
import json
import math
import random
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parent


def gm(xs):
    return math.exp(sum(math.log(x) for x in xs) / len(xs))


def kfamily(c):
    for p, f in [
        ("bit_", "bitonic_sort"), ("dct_", "dct"), ("lud_", "lud"),
        ("ms_", "mergesort"), ("nqu_", "nqueens"), ("pcm_", "pcm"), ("srad_", "srad"),
    ]:
        if c.startswith(p):
            return f
    return c


def paired_verdict(base_s, cand_s):
    ratios = [b / c for b, c in zip(base_s, cand_s)]
    med = statistics.median(ratios)
    if all(abs(r - 1.0) < 1e-12 for r in ratios):
        return 1.0, "NOISE"
    rng = random.Random(42)
    n = len(ratios)
    boots = sorted(statistics.median([ratios[rng.randrange(n)] for _ in range(n)]) for _ in range(2000))
    lo, hi = boots[50], boots[1950]
    if lo > 1.005:
        return med, "FASTER"
    if hi < 0.995:
        return med, "SLOWER"
    return med, "NOISE"


def print_g2():
    cm_p = ROOT / "g2_code_metrics.json"
    vd_p = ROOT / "g2_verify_det.json"
    ct_p = ROOT / "g2_compile_times.json"

    if cm_p.exists():
        cm = json.loads(cm_p.read_text())
        print("=== G2 CODE METRICS ===")
        print(f"Files: {cm['files']}  LOC: {cm['loc']}  cl::opt defs: {cm['cl_opt_defs']}")
        print("Top 10 largest functions:")
        for t in cm["top10_functions"]:
            print(f"  {t['lines']:4d} lines  {t['file']}:{t['func']} (L{t['start']}-L{t['end']})")
        print()

    if vd_p.exists():
        vd = json.loads(vd_p.read_text())
        print("=== G2 VERIFY & DETERMINISM ===")
        print(f"Assert + opt -verify (41 inputs x 2): {vd['verify_assert_passed']}/{vd['verify_assert_total']} PASS")
        print(f"Stress determinism (8-way + 4 burners): {vd['stress_det_passed']}/{vd['stress_det_total']} byte-identical")
        print()

    if ct_p.exists():
        ct = json.loads(ct_p.read_text())
        tot = ct["totals"]
        ih = tot["v6_ilp_total_hits"]
        im = tot["v6_ilp_total_misses"]
        lh = tot["v6_lagflow_total_hits"]
        lm = tot["v6_lagflow_total_misses"]
        print("=== G2 SERIAL 1-CORE COMPILE TIME & CACHE STATS (41 INPUTS) ===")
        print(
            f"Totals: v5.0-final={tot['v5_final_s']:.2f}s | "
            f"v6_ilp={tot['v6_ilp_s']:.2f}s ({tot['v6_ilp_vs_v5']:.3f}x, cache={ih}/{ih+im}={100.0*ih/max(1,ih+im):.1f}%) | "
            f"v6_lagflow={tot['v6_lagflow_s']:.2f}s ({tot['v6_lagflow_vs_v5']:.3f}x, cache={lh}/{lh+lm}={100.0*lh/max(1,lh+lm):.1f}%)"
        )
        print(f"Configs exceeding 3.0x of v5.0-final: {len(ct['exceeds_3x'])}")
        for row in ct["exceeds_3x"]:
            print(f"  EXCEEDS 3x: {row[0]}  v5={row[1]:.4f}s  v6_ilp={row[2]:.4f}s ({row[3]:.3f}x)  v6_lagflow={row[4]:.4f}s ({row[5]:.3f}x)")
        print()
        hdr = (
            f"{'Config':<18} | {'v5_s':>6} | {'ilp_s':>6} | {'ilp/v5':>6} | {'it':>3} | {'hit%':>5} | "
            f"{'lag_s':>6} | {'lag/v5':>6} | {'it':>3} | {'hit%':>5}"
        )
        print(hdr)
        print("-" * len(hdr))
        for cid, r in sorted(ct["per_config"].items()):
            print(
                f"{cid:<18} | {r['v5_final_s']:6.2f} | {r['v6_ilp_s']:6.2f} | {r['v6_ilp_ratio']:5.2f}x | "
                f"{r['v6_ilp_iters']:3d} | {r['v6_ilp_hit_rate_pct']:5.1f} | "
                f"{r['v6_lagflow_s']:6.2f} | {r['v6_lagflow_ratio']:5.2f}x | "
                f"{r['v6_lagflow_iters']:3d} | {r['v6_lagflow_hit_rate_pct']:5.1f}"
            )
        print()


def print_g3():
    dev_p = ROOT / "g3_dev_results.json"
    ood_p = ROOT / "g3_ood_results.json"
    if not dev_p.exists() and not ood_p.exists():
        print("=== G3 GPU RESULTS: PENDING (awaiting locked GPU clocks on z390) ===")
        return

    variants = ["Base_c", "v5_main", "v5_greedy", "v6_ilp", "v6_lagflow"]
    if dev_p.exists():
        d = json.loads(dev_p.read_text())
        cfgs = d["configs"]
        print("=== G3 DEV 32 CONFIGS (19 INTERLEAVED ROUNDS) ===")
        print(f"{'Variant':<12} | {'32-cfg GM':>9} | {'14-kern GM':>10} | {'vs Base F/N/S':>13} | {'vs v5_main GM':>13} | {'vs v5_greedy GM':>15}")
        print("-" * 86)
        for v in variants:
            ratios, fams, fns, r_v5, r_gr = [], {}, [0, 0, 0], [], []
            for cid, entry in sorted(cfgs.items()):
                sb = entry["timing"]["samples"]["Base_c"]
                sv = entry["timing"]["samples"][v]
                s5 = entry["timing"]["samples"]["v5_main"]
                sg = entry["timing"]["samples"]["v5_greedy"]
                med, ver = paired_verdict(sb, sv)
                ratios.append(med)
                fams.setdefault(kfamily(cid), []).append(med)
                fns[0 if ver == "FASTER" else (2 if ver == "SLOWER" else 1)] += 1
                m5, _ = paired_verdict(s5, sv)
                mg, _ = paired_verdict(sg, sv)
                r_v5.append(m5)
                r_gr.append(mg)
            print(
                f"{v:<12} | {gm(ratios):8.4f}x | {gm([gm(x) for x in fams.values()]):9.4f}x | "
                f"{fns[0]:2d}/{fns[1]:2d}/{fns[2]:2d}      | {gm(r_v5):12.4f}x | {gm(r_gr):14.4f}x"
            )
        print("\nPer-config Dev (v6_ilp & v6_lagflow vs Base_c / v5_main / v5_greedy):")
        print(f"{'Config':<17} | {'v5/B':>7} | {'gr/B':>7} | {'ilp/B':>7} | {'lag/B':>7} | {'ilp/v5':>7} | {'ilp/gr':>7} | {'ilp/lag':>7}")
        print("-" * 80)
        for cid, entry in sorted(cfgs.items()):
            s = entry["timing"]["samples"]
            m = lambda a, b: statistics.median([x / y for x, y in zip(s[a], s[b])])
            print(
                f"{cid:<17} | {m('Base_c','v5_main'):6.4f}x | {m('Base_c','v5_greedy'):6.4f}x | "
                f"{m('Base_c','v6_ilp'):6.4f}x | {m('Base_c','v6_lagflow'):6.4f}x | "
                f"{m('v5_main','v6_ilp'):6.4f}x | {m('v5_greedy','v6_ilp'):6.4f}x | {m('v6_lagflow','v6_ilp'):6.4f}x"
            )
        print()

    if ood_p.exists():
        d = json.loads(ood_p.read_text())
        wklds = d["workloads"]
        print("=== G3 OOD 16 WORKLOADS (19 INTERLEAVED ROUNDS) ===")
        print(f"{'Variant':<12} | {'16-wkld GM':>10} | {'15-wkld (no SRAD2)':>18} | {'vs Base F/N/S':>13}")
        print("-" * 62)
        for v in variants:
            g16 = d["geomean_16"][v]["geomean"]
            g15 = d["geomean_15_excl_srad2"][v]["geomean"]
            fns = [0, 0, 0]
            for r in wklds.values():
                ver = r["vs_Base_c"][v]["verdict"]
                fns[0 if ver == "FASTER" else (2 if ver == "SLOWER" else 1)] += 1
            print(f"{v:<12} | {g16:9.4f}x | {g15:17.4f}x | {fns[0]:2d}/{fns[1]:2d}/{fns[2]:2d}")
        print("\nPer-workload OOD (vs Base_c):")
        print(f"{'Workload':<32} | {'v5_main':>7} | {'v5_grdy':>7} | {'v6_ilp':>7} | {'v6_lag':>7} | {'ilp/v5':>7} | {'ilp/gr':>7} | {'ilp/lag':>7}")
        print("-" * 96)
        for w, r in wklds.items():
            s = r["samples_us"]
            m = lambda a, b: statistics.median([x / y for x, y in zip(s[a], s[b])])
            print(
                f"{w:<32} | {m('Base_c','v5_main'):6.3f}x | {m('Base_c','v5_greedy'):6.3f}x | "
                f"{m('Base_c','v6_ilp'):6.3f}x | {m('Base_c','v6_lagflow'):6.3f}x | "
                f"{m('v5_main','v6_ilp'):6.3f}x | {m('v5_greedy','v6_ilp'):6.3f}x | {m('v6_lagflow','v6_ilp'):6.3f}x"
            )
        print()


if __name__ == "__main__":
    print_g2()
    print_g3()
