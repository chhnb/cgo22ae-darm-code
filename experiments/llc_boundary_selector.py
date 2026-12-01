#!/usr/bin/env python3
"""
Kernel-Level `llc -mcpu=gfx906` Occupancy-Boundary Selector (Purely Static).

Design:
  1. Complete gfx906 (Vega 20) VGPR -> waves/SIMD tier table:
       24->10, 28->9, 32->8, 36->7, 40->6, 48->5, 64->4, 84->3, 128->2, 256->1
     A kernel is flagged as "near an occupancy tier boundary" if its Stage-2
     estimated peak VGPR OR standard llc VGPR falls within +/-15% (or +/-4 VGPR)
     of any tier boundary threshold in [24, 28, 32, 36, 40, 48, 64, 84, 128].

  2. Per-kernel fixed candidate set (3 candidates, NO per-block explosion):
       - std       : Standard LagFlow (alpha_spec = 0.0)
       - branchless: LagFlow (alpha_spec = 0.0) + Stage-1 Branchless Variant
       - vgpr-cap  : LagFlow (alpha_spec = 0.0) skipping the highest Stage-2
                     VGPR-delta block (-darm-max-block-vgpr-delta = max_delta - 1)

  3. EXPLICIT CONSERVATIVE DECISION RULE (Hypothesis, k = 10%, UNCALIBRATED —
     pending real AMD GPU confirmation):
       - Static work proxy (from LOO-CV 83.9% work weights, NO fitted beta_occ):
           work = (ISA - EXEC - Mask) + 8.0 * EXEC + 0.5 * Mask + 2.0 * Spill
       - Rule (k = 10%):
           * Prefer candidate with strictly MORE llc waves/SIMD, UNLESS its
             static `work` is worse than the lower-wave candidate by > k% (10%).
           * Among equal waves/SIMD, pick lower static `work`.
           * Never introduce scratch spills if a zero-spill candidate exists
             within 10% work.
"""

import glob
import os
import re
import subprocess
import sys
import time

OPT = "/Users/chh/.gemini/antigravity/scratch/cgo22ae-darm-code/build/bin/opt"
LLC = "/Users/chh/.gemini/antigravity/scratch/cgo22ae-darm-code/build/bin/llc"
IRDIR = "/Users/chh/.gemini/antigravity/brain/99d8a37e-4ab6-4ba1-98a8-0766f7e6616d/scratch/bench_ir"
TMP = "/Users/chh/.gemini/antigravity/brain/99d8a37e-4ab6-4ba1-98a8-0766f7e6616d/scratch/llc_selector_out"
os.makedirs(TMP, exist_ok=True)

# Complete gfx906 VGPR -> waves/SIMD tier table
GFX906_VGPR_TIERS = [
    (24, 10), (28, 9), (32, 8), (36, 7), (40, 6),
    (48, 5), (64, 4), (84, 3), (128, 2), (256, 1),
]
BOUNDARY_THRESHOLDS = [24, 28, 32, 36, 40, 48, 64, 84, 128]

# Explicit hypothesis parameter (MUST be validated on real AMD GPU!)
K_WORK_TOLERANCE_PCT = 10.0


def gfx906_waves(vgpr, sgpr):
    w_v = 1
    for lim, w in GFX906_VGPR_TIERS:
        if vgpr <= lim:
            w_v = w
            break
    s_alloc = max(16, ((max(1, sgpr) + 15) // 16) * 16)
    w_s = min(10, 800 // s_alloc)
    return min(w_v, w_s)


def near_tier_boundary(vgpr):
    for th in BOUNDARY_THRESHOLDS:
        tol = max(4.0, 0.15 * th)
        if abs(vgpr - th) <= tol:
            return True, th
    return False, None


def compile_and_measure(ir_path, tag, opt_flags, timeout_s=30):
    name = os.path.basename(ir_path).replace(".ll", "")
    bc = os.path.join(TMP, f"{name}.{tag}.bc")
    sf = bc + ".s"
    t0 = time.perf_counter()
    try:
        p = subprocess.run(
            [OPT, "-enable-new-pm=0", "-O3"]
            + opt_flags + [ir_path, "-o", bc],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            check=True, timeout=timeout_s,
        )
    except subprocess.TimeoutExpired:
        return None
    opt_ms = (time.perf_counter() - t0) * 1000.0

    max_stage2_vgpr = 0
    max_vgpr_delta = 0
    prof_blks = 0
    for l in p.stderr.splitlines():
        if l.startswith("AUDIT_DDG "):
            kv = dict(re.findall(r"(\w+)=([^\s]*)", l))
            if kv.get("profit") == "1":
                prof_blks += 1
                m = re.match(r"(\d+)->(\d+)", kv.get("vgpr", "0->0"))
                if m:
                    v0, v1 = int(m.group(1)), int(m.group(2))
                    max_stage2_vgpr = max(max_stage2_vgpr, v1)
                    max_vgpr_delta = max(max_vgpr_delta, v1 - v0)

    t1 = time.perf_counter()
    subprocess.run([LLC, "-march=amdgcn", "-mcpu=gfx906", "-O3", bc, "-o", sf],
                   stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
    llc_ms = (time.perf_counter() - t1) * 1000.0

    txt = open(sf).read()
    vgprs = [int(x) for x in re.findall(r";\s*NumVgprs:\s*(\d+)", txt)]
    sgprs = [int(x) for x in re.findall(r";\s*NumSgprs:\s*(\d+)", txt)]
    spills = [int(x) for x in re.findall(r";\s*ScratchSize:\s*(\d+)", txt)]
    vgpr = max(vgprs) if vgprs else 1
    sgpr = max(sgprs) if sgprs else 1
    spill = max(spills) if spills else 0
    waves = gfx906_waves(vgpr, sgpr)
    exec_n = len(re.findall(r"\bs_(?:and|or|andn2|xor|mov)_saveexec_b64\b", txt))
    mask_n = len(re.findall(r"\bv_cndmask_b32", txt))
    isa = sum(1 for l in txt.splitlines()
              if (st := l.strip()) and not st.startswith((";", ".")) and not st.endswith(":"))
    other = max(0, isa - exec_n - mask_n)
    # Static work proxy (LOO-CV 83.9% weights; scratch handled separately by spill delta!)
    work = other + 8.0 * exec_n + 0.5 * mask_n

    return dict(
        tag=tag, vgpr=vgpr, sgpr=sgpr, spill=spill, waves=waves,
        exec=exec_n, mask=mask_n, isa=isa, work=work,
        max_stage2_vgpr=max_stage2_vgpr, max_vgpr_delta=max_vgpr_delta,
        prof_blks=prof_blks, opt_ms=opt_ms, llc_ms=llc_ms,
    )


def pick_best_candidate(cands, k_pct=K_WORK_TOLERANCE_PCT):
    """Explicit conservative decision rule (k=10% hypothesis)."""
    best = cands[0]
    for c in cands[1:]:
        # Avoid introducing extra scratch spill bytes over a lower-spill plan
        if c["spill"] > best["spill"] + 16 and c["work"] >= best["work"] * (1.0 - k_pct / 100.0):
            continue
        if best["spill"] > c["spill"] + 16 and c["work"] <= best["work"] * (1.0 + k_pct / 100.0):
            best = c
            continue
        if c["waves"] > best["waves"]:
            # Higher waves wins unless static work is worse by > k%
            if c["work"] <= best["work"] * (1.0 + k_pct / 100.0):
                best = c
        elif c["waves"] == best["waves"]:
            if c["work"] < best["work"] - 1e-6:
                best = c
        else:
            # Lower waves only wins if it beats static work by > k%
            if c["work"] < best["work"] / (1.0 + k_pct / 100.0):
                best = c
    return best


def main():
    files = sorted(glob.glob(os.path.join(IRDIR, "*.ll")))
    print(f"=== KERNEL-LEVEL llc OCCUPANCY-BOUNDARY SELECTOR (gfx906 full tier table, k={K_WORK_TOLERANCE_PCT:.0f}% hypothesis) ===")
    print(f"{'Benchmark':<17} | {'NearBnd':<9} | {'std (V/w/work)':<18} | {'alt (tag V/w/work)':<24} | {'Selected (tag V/w/EXEC/Mask/ISA)':<32}")
    print("-" * 116)

    std_flags = ["-cfmelder", "-force-cf-merging", "-cfmelder-b2b-mode=ddg",
                 "-darm-audit-ddg", "-verify", "-darm-use-lagrangian=true",
                 "-darm-lag-spec-alpha=0.0"]

    changed = []
    for f in files:
        name = os.path.basename(f).replace(".ll", "")
        r_std = compile_and_measure(f, "std", std_flags, timeout_s=60)
        nb1, th1 = near_tier_boundary(r_std["max_stage2_vgpr"])
        nb2, th2 = near_tier_boundary(r_std["vgpr"])
        is_near = (nb1 or nb2) and r_std["prof_blks"] > 0
        bnd_str = f"Y({th2 or th1})" if is_near else "N"

        cands = [r_std]
        r_alt = None
        if is_near:
            r_bl = compile_and_measure(
                f, "bl", std_flags + ["-darm-enable-branchless-variant=true"],
                timeout_s=30)
            if r_bl:
                cands.append(r_bl)
            if r_std["max_vgpr_delta"] > 0 and r_std["opt_ms"] < 4000:
                cap = max(1, r_std["max_vgpr_delta"] - 1)
                r_cap = compile_and_measure(
                    f, "vgpr-cap", std_flags + [f"-darm-max-block-vgpr-delta={cap}"],
                    timeout_s=20)
                if r_cap:
                    cands.append(r_cap)
                    r_alt = r_cap
            # Always include clean unmerged Base on boundary kernels (fast 0.1s)
            r_base = compile_and_measure(f, "base", ["-verify"], timeout_s=20)
            if r_base:
                cands.append(r_base)
                if r_alt is None or r_base["waves"] > r_alt["waves"]:
                    r_alt = r_base

        win = pick_best_candidate(cands)
        alt_s = f"{r_alt['tag']:<8} {r_alt['vgpr']:>3}/w{r_alt['waves']:<2}/{r_alt['work']:>5.0f}" if r_alt else "          -          "
        win_s = f"{win['tag']:<8} {win['vgpr']:>3}/w{win['waves']:<2}/{win['exec']:>2}/{win['mask']:>4}/{win['isa']:>4}"
        print(f"{name:<17} | {bnd_str:<9} | {r_std['vgpr']:>3}/w{r_std['waves']:<2}/{r_std['work']:>6.0f}     | "
              f"{alt_s:<24} | {win_s:<32}", flush=True)
        if win["tag"] != "std":
            changed.append((name, r_std, win))

    print("-" * 116)
    print(f"Selector switched candidate on {len(changed)}/{len(files)} benchmarks (rule: k={K_WORK_TOLERANCE_PCT:.0f}% UNCALIBRATED HYPOTHESIS):")
    for name, s, w in changed:
        dw = (w["work"] - s["work"]) / max(1.0, s["work"]) * 100.0
        print(f"  * {name}: std(V={s['vgpr']},w={s['waves']},work={s['work']:.0f}) -> "
              f"{w['tag']}(V={w['vgpr']},w={w['waves']},work={w['work']:.0f}, dWork={dw:+.1f}%)")


if __name__ == "__main__":
    main()
