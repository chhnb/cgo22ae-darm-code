#!/usr/bin/env python3
"""
U0 Measurement Harness (no optimization behavior changes):
  1. --stage enum         : Enumerate up to k=10 distinct ILP solutions within <=1% of optimal
                            for every Certified emitted block (+ rsbench_faddeeva if.then11)
                            using HiGHS no-good cuts.
  2. --stage emit         : Emit LLVM IR for each distinct pool solution individually via
                            `opt -darm-ilp-plan=<dir>` (all other blocks keep main-path plans).
  3. --stage compile-z390 : Compile all distinct IRs on z390 to gfx906 (ROCm 6.3.4 opt -O3 + llc -O3)
                            and extract exact ISA instruction count, function VGPR, SGPR, and waves.
  4. --stage report       : Summarize per-block ranges, high-variance block counts (Delta ISA > 5%
                            or VGPR crossing occupancy tier), and full tables for rsbench if.then11
                            and pcm_bs32 for.body25.
"""

import argparse
import collections
import concurrent.futures
import glob
import hashlib
import json
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO_ROOT / "experiments"))

import highspy
import ilp_stage1_oracle as oracle

OPT_BIN = REPO_ROOT / "build/bin/opt"
OSS_BENCHES = {
    "athena_hlld",
    "cholla_exact",
    "cholla_hlld",
    "quantlib_ivol",
    "rsbench_faddeeva",
    "su2_ausm_up",
    "opencv_hsv_lab",
}

GFX906_TIERS = [
    (24, 10), (28, 9), (32, 8), (36, 7), (40, 6),
    (48, 5), (64, 4), (84, 3), (128, 2), (256, 1),
]


def gfx906_waves(vgpr, sgpr):
    wv = 1
    for lim, w in GFX906_TIERS:
        if vgpr <= lim:
            wv = w
            break
    sa = max(16, ((max(1, sgpr) + 15) // 16) * 16)
    return min(wv, min(10, 800 // sa))


def fnv1a_stage1_hash(d, fn_override=""):
    h = 0xCBF29CE484222325
    mask = (1 << 64) - 1
    prime = 0x100000001B3

    def fnv_bytes(bs):
        nonlocal h
        for b in bs:
            h ^= b
            h = (h * prime) & mask

    def fnv_str(s):
        fnv_bytes(s.encode("utf-8") + b"\x00")

    def fnv_u32(x):
        fnv_bytes(struct.pack("<I", x & 0xFFFFFFFF))

    fnv_str(fn_override if fn_override else d["fn"])
    fnv_str(d["L"])
    fnv_str(d["R"])
    fnv_u32(d["NL"])
    fnv_u32(d["NR"])
    fnv_u32(1 if d["isCanonicalDiamond"] else 0)
    ns_l = d.get("nonSpecL", [0] * d["NL"])
    ns_r = d.get("nonSpecR", [0] * d["NR"])
    for u in range(d["NL"]):
        fnv_u32(ns_l[u] if u < len(ns_l) else 0)
    for v in range(d["NR"]):
        fnv_u32(ns_r[v] if v < len(ns_r) else 0)
    edges_l = d["edgesL"]
    fnv_u32(len(edges_l))
    for a, b in edges_l:
        fnv_u32(a)
        fnv_u32(b)
    edges_r = d["edgesR"]
    fnv_u32(len(edges_r))
    for a, b in edges_r:
        fnv_u32(a)
        fnv_u32(b)
    cands = d["cands"]
    fnv_u32(len(cands))
    for c in cands:
        fnv_u32(c["u"])
        fnv_u32(c["v"])
        fnv_u32(c["o"])
        fnv_u32(len(c["reqs"]))
        for r in c["reqs"]:
            fnv_u32(r)
    sels = d["selects"]
    fnv_u32(len(sels))
    for s in sels:
        fnv_u32(int(round(s["sigma"] * 100.0)))
        prod = s["prod"]
        pu, pv = (prod[0], prod[1]) if prod is not None else (-1, -1)
        fnv_u32(pu + 1)
        fnv_u32(pv + 1)
        fnv_u32(1 if s["is_exit"] else 0)
    return f"{h:016x}"


def canonical_matching_key(cands, chosen_cands):
    """Canonical key distinguishing genuinely different pairings/orientations
    (collapses commutative o=0 vs o=1 only when both have identical reqs)."""
    items = []
    for idx in chosen_cands:
        c = cands[idx]
        items.append((c["u"], c["v"], tuple(sorted(c["reqs"]))))
    return tuple(sorted(items))


def build_equiv_cand_groups(cands):
    """Map each cand idx -> list of cand idxs that have the exact same (u, v, sorted(reqs))."""
    by_key = collections.defaultdict(list)
    for idx, c in enumerate(cands):
        by_key[(c["u"], c["v"], tuple(sorted(c["reqs"])))].append(idx)
    idx_to_grp = {}
    for idxs in by_key.values():
        for i in idxs:
            idx_to_grp[i] = idxs
    return idx_to_grp


def add_nogood_cut(h, cands, chosen_cands, idx_to_grp):
    """Add exact sparse binary no-good cut forbidding ONLY the exact canonical matching M
    (including any no-op commutative orientation with identical reqs).
    Because of 1-to-1 matching constraints (sum_{c in C(u)} x_c <= 1), any candidate sharing u or v
    with M is forced to 0 whenever all c in M are 1; thus ONLY candidates whose (u, v) are BOTH
    unmatched in M (C_free) need a -1 coefficient! This is 100% mathematically equivalent to the
    full no-good cut while being 10-50x sparser on large blocks.
    """
    inf = highspy.kHighsInf
    chosen_groups = []
    chosen_all = set()
    used_u = set()
    used_v = set()
    for c_idx in chosen_cands:
        if c_idx in chosen_all:
            continue
        grp = idx_to_grp[c_idx]
        chosen_groups.append(grp)
        chosen_all.update(grp)
        used_u.add(cands[c_idx]["u"])
        used_v.add(cands[c_idx]["v"])

    cols = []
    vals = []
    for c_idx in sorted(chosen_all):
        cols.append(c_idx)
        vals.append(1.0)
    for c_idx, c in enumerate(cands):
        if c_idx not in chosen_all and c["u"] not in used_u and c["v"] not in used_v:
            cols.append(c_idx)
            vals.append(-1.0)
    rhs = float(len(chosen_groups) - 1)
    h.addRow(-inf, rhs, len(cols), cols, vals)


def add_matching_and_select_base(h, data, is_mip=True):
    """Build Stage-1 (x, y) variables and constraints on HiGHS model `h`."""
    cands = data["cands"]
    selects = data["selects"]
    num_c = len(cands)
    num_s = len(selects)
    total_xy = num_c + num_s
    inf = highspy.kHighsInf

    pair_to_cands = collections.defaultdict(list)
    u_to_cands = collections.defaultdict(list)
    v_to_cands = collections.defaultdict(list)
    for idx, c in enumerate(cands):
        u, v = c["u"], c["v"]
        pair_to_cands[(u, v)].append(idx)
        u_to_cands[u].append(idx)
        v_to_cands[v].append(idx)

    costs = [float(c["b"]) for c in cands] + [-float(s["sigma"]) for s in selects]
    h.addVars(total_xy, [0.0] * total_xy, [1.0] * total_xy)
    for i, coeff in enumerate(costs):
        h.changeColCost(i, coeff)
    if is_mip:
        for i in range(total_xy):
            h.changeColIntegrality(i, highspy.HighsVarType.kInteger)

    for idxs in u_to_cands.values():
        if len(idxs) > 1:
            h.addRow(-inf, 1.0, len(idxs), idxs, [1.0] * len(idxs))
    for idxs in v_to_cands.values():
        if len(idxs) > 1:
            h.addRow(-inf, 1.0, len(idxs), idxs, [1.0] * len(idxs))

    us_groups = collections.defaultdict(list)
    vs_groups = collections.defaultdict(list)
    for m_idx, c in enumerate(cands):
        for s_idx in c["reqs"]:
            us_groups[(c["u"], s_idx)].append(m_idx)
            vs_groups[(c["v"], s_idx)].append(m_idx)
    seen_c3 = set()
    for grp_map in (us_groups, vs_groups):
        for (_, s_idx), m_list in grp_map.items():
            key = (s_idx, tuple(m_list))
            if key in seen_c3:
                continue
            seen_c3.add(key)
            s = selects[s_idx]
            y_var = num_c + s_idx
            prod = s["prod"]
            p_idxs = pair_to_cands.get((prod[0], prod[1]), []) if prod else []
            cols = m_list + p_idxs + [y_var]
            vals = [1.0] * len(m_list) + [-1.0] * len(p_idxs) + [-1.0]
            h.addRow(-inf, 0.0, len(cols), cols, vals)

    for s_idx, s in enumerate(selects):
        if s.get("is_exit", False):
            y_var = num_c + s_idx
            prod = s["prod"]
            p_idxs = pair_to_cands.get((prod[0], prod[1]), []) if prod else []
            cols = p_idxs + [y_var]
            vals = [1.0] * len(cols)
            h.addRow(1.0, inf, len(cols), cols, vals)

    return pair_to_cands, u_to_cands, v_to_cands


def add_topo_vars(h, data, pair_to_cands):
    """Add exact MTZ/topological ordering continuous variables to enforce acyclicity."""
    nl, nr = data["NL"], data["NR"]
    inf = highspy.kHighsInf
    m_big = float(nl + nr)
    t_l_base = h.getNumCol()
    t_r_base = t_l_base + nl
    h.addVars(nl + nr, [0.0] * (nl + nr), [m_big] * (nl + nr))
    for u1, u2 in data["edgesL"]:
        h.addRow(-inf, -1.0, 2, [t_l_base + u1, t_l_base + u2], [1.0, -1.0])
    for v1, v2 in data["edgesR"]:
        h.addRow(-inf, -1.0, 2, [t_r_base + v1, t_r_base + v2], [1.0, -1.0])
    for (u, v), p_idxs in pair_to_cands.items():
        cols1 = [t_l_base + u, t_r_base + v] + p_idxs
        vals1 = [1.0, -1.0] + [m_big] * len(p_idxs)
        h.addRow(-inf, m_big, len(cols1), cols1, vals1)
        cols2 = [t_r_base + v, t_l_base + u] + p_idxs
        vals2 = [1.0, -1.0] + [m_big] * len(p_idxs)
        h.addRow(-inf, m_big, len(cols2), cols2, vals2)


def make_plan_dict(data, derived, hash_hex, status_str):
    """Build exact JSON schema expected by opt -darm-ilp-plan=<dir>/<hash16>.json."""
    cands = data["cands"]
    pairs = []
    for idx in derived["chosen_cands"]:
        c = cands[idx]
        pairs.append({"u": int(c["u"]), "v": int(c["v"]), "o": int(c["o"]), "idx": int(idx)})
    g_l = [int(x) for x in derived["gL"]]
    g_r = [int(x) for x in derived["gR"]]
    h_l = [int(x) for x in derived["hL"]]
    h_r = [int(x) for x in derived["hR"]]
    h_val = int(derived["H"])
    seg_kinds = oracle.compute_seg_kinds(int(data["NL"]), int(data["NR"]), g_l, g_r, h_l, h_r, h_val)
    return {
        "hash": hash_hex,
        "fn": data["fn"],
        "L": data["L"],
        "R": data["R"],
        "NL": int(data["NL"]),
        "NR": int(data["NR"]),
        "status": status_str,
        "obj_full": round(float(derived["obj_full_2way"]), 8),
        "obj_stage1": round(float(derived["obj_stage1"]), 8),
        "H": h_val,
        "n_1way": int(derived["n_1way"]),
        "n_2way": int(derived["n_2way"]),
        "seg_kinds": list(seg_kinds),
        "pairs": pairs,
        "chosen_cands": [int(i) for i in derived["chosen_cands"]],
        "g_L": g_l,
        "g_R": g_r,
        "h_L": h_l,
        "h_R": h_r,
    }


def extract_chosen_cands(cands, sol_vals):
    matched_pairs = []
    chosen_cands = []
    seen_pairs = set()
    for idx, c in enumerate(cands):
        if sol_vals[idx] > 0.5:
            pk = (c["u"], c["v"])
            if pk not in seen_pairs:
                seen_pairs.add(pk)
                matched_pairs.append(pk)
                chosen_cands.append(idx)
    return matched_pairs, chosen_cands


def enumerate_stage1_pool(
    data,
    hash_hex,
    obj_opt,
    rel_tol=0.01,
    max_k=10,
    pin_nonspec_matched=False,
    seed_plans=None,
    time_budget=12.0,
    per_iter_tl=3.0,
):
    """
    Enumerate up to max_k distinct feasible solutions via Stage-1 (x, y) MILP + no-good cuts,
    evaluating every candidate with exact derive_full_solution (2-way guard segments).
    When pin_nonspec_matched=True (proven exact whenever H_opt==0, c_min==0, and 0.01*obj_opt < kappa1),
    the Stage-1 objective + kappa0 equals exact obj_full_2way for EVERY feasible solution!
    """
    t_start = time.perf_counter()
    nl, nr = data["NL"], data["NR"]
    cands = data["cands"]
    selects = data["selects"]
    num_c = len(cands)
    hmax = int(data.get("maxBranchSplits", 16))
    kappa1 = float(data.get("costSplit1Way", 4.0))
    kappa2 = float(data.get("costSplit2Way", 7.0))
    kappa0 = kappa2 if bool(data.get("isCanonicalDiamond", True)) else 0.0
    exit_const = sum(float(s["sigma"]) for s in selects if s.get("is_exit", False))

    threshold = obj_opt - max(1e-6, rel_tol * abs(obj_opt)) if obj_opt > 0 else obj_opt - 1e-6

    idx_to_grp = build_equiv_cand_groups(cands)
    pool = []
    seen_keys = set()
    excluded_matchings = []

    def try_add_solution(chosen_cands, src_tag):
        key = canonical_matching_key(cands, chosen_cands)
        if key in seen_keys:
            return False
        d = oracle.derive_full_solution(
            data, chosen_cands, kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=0.0
        )
        if d is None or not d["feasible_hmax"]:
            return False
        ok, _ = oracle.verify_full_solution(data, d, hmax=hmax)
        if not ok:
            return False
        if d["obj_full_2way"] < threshold - 1e-6:
            return False
        seen_keys.add(key)
        excluded_matchings.append(chosen_cands)
        pool.append(make_plan_dict(data, d, hash_hex, src_tag))
        return True

    if seed_plans:
        for sp in seed_plans:
            try_add_solution(sp["chosen_cands"], sp.get("status", "Seed"))

    if num_c == 0 or len(pool) >= max_k:
        return pool, "seed_done"

    def build_s1_model(use_topo):
        h = highspy.Highs()
        h.silent()
        h.setOptionValue("threads", 1)
        h.setOptionValue("mip_rel_gap", 1e-6)
        h.setOptionValue("mip_abs_gap", 1e-6)
        h.changeObjectiveSense(highspy.ObjSense.kMaximize)
        pair_to_cands, u_to_cands, v_to_cands = add_matching_and_select_base(h, data, is_mip=True)
        inf = highspy.kHighsInf
        if pin_nonspec_matched:
            ns_l = data.get("nonSpecL", [0] * nl)
            ns_r = data.get("nonSpecR", [0] * nr)
            for u in range(nl):
                if ns_l[u]:
                    cl = u_to_cands.get(u, [])
                    if not cl:
                        return None, None
                    h.addRow(1.0, 1.0, len(cl), cl, [1.0] * len(cl))
            for v in range(nr):
                if ns_r[v]:
                    cl = v_to_cands.get(v, [])
                    if not cl:
                        return None, None
                    h.addRow(1.0, 1.0, len(cl), cl, [1.0] * len(cl))
        # No dense objective-lower-bound row needed: HiGHS maximizes objective directly,
        # and we terminate as soon as best objective drops below threshold.
        if use_topo:
            add_topo_vars(h, data, pair_to_cands)
        for em in excluded_matchings:
            add_nogood_cut(h, cands, em, idx_to_grp)
        return h, pair_to_cands

    use_topo = False
    h, pair_to_cands = build_s1_model(use_topo=False)
    if h is None:
        return pool, "infeasible_pin"

    inf = highspy.kHighsInf
    cyc_cuts = 0
    iters = 0
    max_iters = max_k * 8
    stop_reason = "exhausted"

    while len(pool) < max_k and iters < max_iters:
        rem = time_budget - (time.perf_counter() - t_start)
        if rem <= 0.05:
            stop_reason = "time_budget"
            break
        iters += 1
        h.setOptionValue("time_limit", float(min(per_iter_tl, rem)))
        h.setOptionValue("mip_rel_gap", 1e-4 if num_c > 500 else 1e-6)
        h.run()
        st = h.getModelStatus()
        info = h.getInfo()
        sol = h.getSolution().col_value
        if st in (highspy.HighsModelStatus.kInfeasible, highspy.HighsModelStatus.kUnboundedOrInfeasible):
            stop_reason = "exhausted"
            break
        if info.primal_solution_status != highspy.SolutionStatus.kSolutionStatusFeasible or not sol or len(sol) < num_c:
            stop_reason = f"no_sol({st})"
            break

        s1_val = h.getObjectiveValue() + exit_const
        if s1_val + kappa0 < threshold - 1e-5:
            stop_reason = "below_threshold"
            break

        matched_pairs, chosen_cands = extract_chosen_cands(cands, sol)
        cyc_pairs = oracle.find_minimal_cycle_pairs(nl, nr, data["edgesL"], data["edgesR"], matched_pairs)
        if cyc_pairs:
            cyc_cuts += 1
            if cyc_cuts >= 3 and not use_topo and (nl + nr) <= 120:
                use_topo = True
                h, pair_to_cands = build_s1_model(use_topo=True)
                continue
            cols = []
            for a, b in cyc_pairs:
                cols.extend(pair_to_cands[(a, b)])
            h.addRow(-inf, float(len(cyc_pairs) - 1), len(cols), cols, [1.0] * len(cols))
            continue

        # Acyclic solution! Check exact 2-way objective & add no-good cut regardless
        key = canonical_matching_key(cands, chosen_cands)
        if key not in seen_keys:
            added = try_add_solution(chosen_cands, "PoolExact" if pin_nonspec_matched else "PoolS1")
            if not added:
                excluded_matchings.append(chosen_cands)
            add_nogood_cut(h, cands, chosen_cands, idx_to_grp)
        else:
            # Should not happen unless solver hit time_limit with old solution
            stop_reason = f"stale_sol({st})"
            break

    if len(pool) >= max_k:
        stop_reason = "k_reached"
    return pool, stop_reason


def enumerate_block_2way_exact(
    data,
    hash_hex,
    obj_opt,
    rel_tol=0.01,
    max_k=10,
    seed_plans=None,
    time_budget=18.0,
    per_iter_tl=5.0,
):
    """
    Enumerate up to max_k distinct solutions on blocks where guard-segment cost
    can trade off within 1% (H_opt > 0 or 0.01*obj_opt >= kappa1).
    Uses the exact 2-way guard-segment formulation from ilp_stage1_oracle.py,
    with fallback to Stage-1 no-good + exact 2-way filter if 2-way hits time budget.
    """
    # For very large instances (>2000 cands) where 2-way MILP takes >2s per solve,
    # run Stage-1 no-good enumeration + exact 2-way filter (and check if H_opt==0!).
    # For smaller instances (<=2000 cands), run full 2-way MILP with no-good cuts!
    nl, nr = data["NL"], data["NR"]
    cands = data["cands"]
    selects = data["selects"]
    num_c = len(cands)
    hmax = int(data.get("maxBranchSplits", 16))
    kappa1 = float(data.get("costSplit1Way", 4.0))
    kappa2 = float(data.get("costSplit2Way", 7.0))
    kappa0 = kappa2 if bool(data.get("isCanonicalDiamond", True)) else 0.0

    # Check if exact Stage-1 H=0 pinning applies!
    non_spec_l = data.get("nonSpecL", [0] * nl)
    non_spec_r = data.get("nonSpecR", [0] * nr)
    tot_ns = sum(non_spec_l) + sum(non_spec_r)
    if tot_ns == 0:
        pool, reason = enumerate_stage1_pool(
            data, hash_hex, obj_opt, rel_tol=rel_tol, max_k=max_k,
            pin_nonspec_matched=False, seed_plans=seed_plans,
            time_budget=time_budget, per_iter_tl=per_iter_tl,
        )
        return pool, "s1_exact_no_ns", reason

    seed0_h = seed_plans[0]["H"] if seed_plans else None
    if seed0_h == 0 and rel_tol * abs(obj_opt) < kappa1 - 1e-6:
        pool, reason = enumerate_stage1_pool(
            data, hash_hex, obj_opt, rel_tol=rel_tol, max_k=max_k,
            pin_nonspec_matched=True, seed_plans=seed_plans,
            time_budget=time_budget, per_iter_tl=per_iter_tl,
        )
        return pool, "s1_exact_h0_pinned", reason

    # Otherwise: first check if Stage-1 unpinned enumeration already finds k=10 exact 2-way solutions
    # for large blocks (>1500 cands) OR run exact 2-way MILP for <=1500 cands!
    if num_c > 1500:
        pool, reason = enumerate_stage1_pool(
            data, hash_hex, obj_opt, rel_tol=rel_tol, max_k=max_k,
            pin_nonspec_matched=False, seed_plans=seed_plans,
            time_budget=time_budget, per_iter_tl=per_iter_tl,
        )
        return pool, "s1_filtered_large", reason

    # Exact 2-way guard-segment MILP enumeration (matching ilp_stage1_oracle.py lines 1620-1900)
    t_start = time.perf_counter()
    threshold = obj_opt - max(1e-6, rel_tol * abs(obj_opt)) if obj_opt > 0 else obj_opt - 1e-6
    exit_const = sum(float(s["sigma"]) for s in selects if s.get("is_exit", False))
    obj_offset = exit_const + kappa0

    pair_to_cands = collections.defaultdict(list)
    u_to_cands = collections.defaultdict(list)
    v_to_cands = collections.defaultdict(list)
    for idx, c in enumerate(cands):
        u, v = c["u"], c["v"]
        pair_to_cands[(u, v)].append(idx)
        u_to_cands[u].append(idx)
        v_to_cands[v].append(idx)

    accel = oracle.compute_exact_accel_bounds(data, u_to_cands, v_to_cands, kappa1, kappa2)
    fixed_g_l = accel["fixed_g_l"]
    fixed_g_r = accel["fixed_g_r"]

    # Maximum split cost any <=1% solution can have:
    # Since obj_stage1 <= Z1_ub (Stage-1 opt), split_cost <= Z1_ub + kappa0 - threshold.
    # For safety, compute Z1_ub from seed0 or quick LP/MIP:
    k_eff = min(hmax, tot_ns)
    if seed_plans:
        # Conservative upper bound on H: seed0 H + ceil((rel_tol*abs(obj_opt) + extra) / kappa1)
        # Keep k_eff <= min(hmax, tot_ns, 6) for speed if H_opt <= 3 and nl+nr <= 150
        k_eff = min(k_eff, max(seed_plans[0]["H"] + 2, 4))

    idx_to_grp = build_equiv_cand_groups(cands)
    pool = []
    seen_keys = set()
    excluded_matchings = []

    def try_add(chosen_cands, tag):
        key = canonical_matching_key(cands, chosen_cands)
        if key in seen_keys:
            return False
        d = oracle.derive_full_solution(
            data, chosen_cands, kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=0.0
        )
        if d is None or not d["feasible_hmax"]:
            return False
        ok, _ = oracle.verify_full_solution(data, d, hmax=hmax)
        if not ok or d["obj_full_2way"] < threshold - 1e-6:
            return False
        seen_keys.add(key)
        excluded_matchings.append(chosen_cands)
        pool.append(make_plan_dict(data, d, hash_hex, tag))
        return True

    if seed_plans:
        for sp in seed_plans:
            try_add(sp["chosen_cands"], sp.get("status", "Seed"))

    if len(pool) >= max_k:
        return pool, "2way_exact", "k_reached"

    # Build exact 2-way HiGHS model (same equations as ilp_stage1_oracle.py)
    num_s = len(selects)
    inf = highspy.kHighsInf

    def build_2way_model(use_topo):
        h = highspy.Highs()
        h.silent()
        h.setOptionValue("threads", 1)
        h.setOptionValue("mip_rel_gap", 1e-6)
        h.setOptionValue("mip_abs_gap", 1e-6)
        h.changeObjectiveSense(highspy.ObjSense.kMaximize)
        add_matching_and_select_base(h, data, is_mip=True)

        g_l_base = num_c + num_s
        g_r_base = g_l_base + nl
        h_l_base = g_r_base + nr
        h_r_base = h_l_base + nl
        h_var = h_r_base + nr
        lam_l_base = h_var + 1
        lam_r_base = lam_l_base + nl * k_eff
        a_l_base = lam_r_base + nr * k_eff
        a_r_base = a_l_base + k_eff
        b_k_base = a_r_base + k_eff
        total_2w = b_k_base + k_eff

        n_extra = total_2w - (num_c + num_s)
        lowers = [0.0] * n_extra
        for u in range(nl):
            if fixed_g_l[u]:
                lowers[u] = 1.0
        for v in range(nr):
            if fixed_g_r[v]:
                lowers[nl + v] = 1.0
        uppers = (
            [1.0] * (nl + nr)
            + [float(k_eff)] * (nl + nr + 1)
            + [1.0] * ((nl + nr) * k_eff + 3 * k_eff)
        )
        h.addVars(n_extra, lowers, uppers)
        for i in range(num_c + num_s, total_2w):
            h.changeColIntegrality(i, highspy.HighsVarType.kInteger)

        # Objective on 2-way layer indicators: -kappa1*(aL_k + aR_k) + (2*kappa1 - kappa2)*b_k
        bonus_2w = 2.0 * kappa1 - kappa2
        for k in range(k_eff):
            h.changeColCost(a_l_base + k, -kappa1)
            h.changeColCost(a_r_base + k, -kappa1)
            h.changeColCost(b_k_base + k, bonus_2w)

        # (G1) & (G3) — exact match with ilp_stage1_oracle.py
        for u in range(nl):
            idxs = u_to_cands.get(u, [])
            cols = [g_l_base + u] + idxs
            vals = [1.0] * len(cols)
            if non_spec_l[u]:
                h.addRow(1.0, 1.0, len(cols), cols, vals)
            elif idxs:
                h.addRow(-inf, 1.0, len(cols), cols, vals)
        for v in range(nr):
            idxs = v_to_cands.get(v, [])
            cols = [g_r_base + v] + idxs
            vals = [1.0] * len(cols)
            if non_spec_r[v]:
                h.addRow(1.0, 1.0, len(cols), cols, vals)
            elif idxs:
                h.addRow(-inf, 1.0, len(cols), cols, vals)

        # (G2), (L1), (L3) — exact match with ilp_stage1_oracle.py
        m_h = float(k_eff)
        for a, b_idx in data["edgesL"]:
            b_idxs = u_to_cands.get(b_idx, [])
            g2_cols = [g_l_base + b_idx, g_l_base + a] + b_idxs
            g2_vals = [1.0, -1.0] + [1.0] * len(b_idxs)
            h.addRow(0.0, inf, len(g2_cols), g2_cols, g2_vals)
            h.addRow(0.0, inf, 2, [h_l_base + b_idx, h_l_base + a], [1.0, -1.0])
            h.addRow(
                1.0 - m_h, inf, 4,
                [h_l_base + b_idx, h_l_base + a, g_l_base + a, g_l_base + b_idx],
                [1.0, -1.0, -m_h, m_h],
            )
        for a, b_idx in data["edgesR"]:
            b_idxs = v_to_cands.get(b_idx, [])
            g2_cols = [g_r_base + b_idx, g_r_base + a] + b_idxs
            g2_vals = [1.0, -1.0] + [1.0] * len(b_idxs)
            h.addRow(0.0, inf, len(g2_cols), g2_cols, g2_vals)
            h.addRow(0.0, inf, 2, [h_r_base + b_idx, h_r_base + a], [1.0, -1.0])
            h.addRow(
                1.0 - m_h, inf, 4,
                [h_r_base + b_idx, h_r_base + a, g_r_base + a, g_r_base + b_idx],
                [1.0, -1.0, -m_h, m_h],
            )

        # (L2) Matched pair (u, v) must have h_L[u] == h_R[v]
        for (u, v), p_idxs in pair_to_cands.items():
            cols1 = [h_l_base + u, h_r_base + v] + p_idxs
            vals1 = [1.0, -1.0] + [m_h] * len(p_idxs)
            h.addRow(-inf, m_h, len(cols1), cols1, vals1)
            cols2 = [h_r_base + v, h_l_base + u] + p_idxs
            vals2 = [1.0, -1.0] + [m_h] * len(p_idxs)
            h.addRow(-inf, m_h, len(cols2), cols2, vals2)

        # (L4)
        m_h1 = float(k_eff + 1)
        for u in range(nl):
            h.addRow(-m_h, inf, 3, [h_var, h_l_base + u, g_l_base + u], [1.0, -1.0, -m_h1])
        for v in range(nr):
            h.addRow(-m_h, inf, 3, [h_var, h_r_base + v, g_r_base + v], [1.0, -1.0, -m_h1])

        # Section 3.4: 0-indexed lambda_{w, k} <-> (g_w, h_w) and aL_k, aR_k, b_k
        for u in range(nl):
            lams = [lam_l_base + u * k_eff + k for k in range(k_eff)]
            h.addRow(0.0, 0.0, k_eff + 1, lams + [g_l_base + u], [1.0] * k_eff + [-1.0])
            nz_lams = [(lams[k], float(k)) for k in range(1, k_eff)]
            if nz_lams:
                h.addRow(0.0, inf, 1 + len(nz_lams), [h_l_base + u] + [c for c, _ in nz_lams],
                         [1.0] + [-w for _, w in nz_lams])
                h.addRow(-inf, m_h, 2 + len(nz_lams), [h_l_base + u] + [c for c, _ in nz_lams] + [g_l_base + u],
                         [1.0] + [-w for _, w in nz_lams] + [m_h])
            else:
                h.addRow(-inf, m_h, 2, [h_l_base + u, g_l_base + u], [1.0, m_h])
            for k in range(k_eff):
                h.addRow(0.0, inf, 2, [a_l_base + k, lams[k]], [1.0, -1.0])

        for v in range(nr):
            lams = [lam_r_base + v * k_eff + k for k in range(k_eff)]
            h.addRow(0.0, 0.0, k_eff + 1, lams + [g_r_base + v], [1.0] * k_eff + [-1.0])
            nz_lams = [(lams[k], float(k)) for k in range(1, k_eff)]
            if nz_lams:
                h.addRow(0.0, inf, 1 + len(nz_lams), [h_r_base + v] + [c for c, _ in nz_lams],
                         [1.0] + [-w for _, w in nz_lams])
                h.addRow(-inf, m_h, 2 + len(nz_lams), [h_r_base + v] + [c for c, _ in nz_lams] + [g_r_base + v],
                         [1.0] + [-w for _, w in nz_lams] + [m_h])
            else:
                h.addRow(-inf, m_h, 2, [h_r_base + v, g_r_base + v], [1.0, m_h])
            for k in range(k_eff):
                h.addRow(0.0, inf, 2, [a_r_base + k, lams[k]], [1.0, -1.0])

        # b_k <= aL_k, b_k <= aR_k, plus valid symmetry breaking (no empty gap layers)
        for k in range(k_eff):
            h.addRow(-inf, 0.0, 2, [b_k_base + k, a_l_base + k], [1.0, -1.0])
            h.addRow(-inf, 0.0, 2, [b_k_base + k, a_r_base + k], [1.0, -1.0])
            if k + 1 < k_eff:
                h.addRow(0.0, inf, 3, [a_l_base + k, a_r_base + k, a_l_base + k + 1], [1.0, 1.0, -1.0])
                h.addRow(0.0, inf, 3, [a_l_base + k, a_r_base + k, a_r_base + k + 1], [1.0, 1.0, -1.0])

        if use_topo:
            add_topo_vars(h, data, pair_to_cands)
        for em in excluded_matchings:
            add_nogood_cut(h, cands, em, idx_to_grp)
        return h

    use_topo = False
    h = build_2way_model(use_topo=False)
    cyc_cuts = 0
    iters = 0
    stop_reason = "exhausted"

    while len(pool) < max_k and iters < max_k * 6:
        rem = time_budget - (time.perf_counter() - t_start)
        if rem <= 0.05:
            stop_reason = "time_budget"
            break
        iters += 1
        h.setOptionValue("time_limit", float(min(per_iter_tl, rem)))
        h.setOptionValue("mip_rel_gap", 1e-4 if num_c > 500 else 1e-6)
        h.run()
        st = h.getModelStatus()
        info = h.getInfo()
        sol = h.getSolution().col_value
        if st in (highspy.HighsModelStatus.kInfeasible, highspy.HighsModelStatus.kUnboundedOrInfeasible):
            stop_reason = "exhausted"
            break
        if info.primal_solution_status != highspy.SolutionStatus.kSolutionStatusFeasible or not sol or len(sol) < num_c:
            stop_reason = f"no_sol({st})"
            break
        obj_val = h.getObjectiveValue() + obj_offset
        if obj_val < threshold - 1e-5:
            stop_reason = "below_threshold"
            break
        matched_pairs, chosen_cands = extract_chosen_cands(cands, sol)
        cyc_pairs = oracle.find_minimal_cycle_pairs(nl, nr, data["edgesL"], data["edgesR"], matched_pairs)
        if cyc_pairs:
            cyc_cuts += 1
            if cyc_cuts >= 3 and not use_topo and (nl + nr) <= 120:
                use_topo = True
                h = build_2way_model(use_topo=True)
                continue
            cols = []
            for a, b in cyc_pairs:
                cols.extend(pair_to_cands[(a, b)])
            h.addRow(-inf, float(len(cyc_pairs) - 1), len(cols), cols, [1.0] * len(cols))
            continue

        key = canonical_matching_key(cands, chosen_cands)
        if key not in seen_keys:
            added = try_add(chosen_cands, "Pool2Way")
            if not added:
                excluded_matchings.append(chosen_cands)
            add_nogood_cut(h, cands, chosen_cands, idx_to_grp)
        else:
            stop_reason = f"stale_sol({st})"
            break

    if len(pool) >= max_k:
        stop_reason = "k_reached"
    return pool, "2way_exact", stop_reason


def _enum_worker(task):
    """Worker to enumerate solution pool for a single unique block."""
    h_hex, json_path, meta, seed_files, max_k, rel_tol = task
    t0 = time.perf_counter()
    data = json.loads(Path(json_path).read_text())
    obj_opt = float(meta["obj_opt"])
    nl, nr = int(data["NL"]), int(data["NR"])
    hmax = int(data.get("maxBranchSplits", 16))
    kappa1 = float(data.get("costSplit1Way", 4.0))
    kappa2 = float(data.get("costSplit2Way", 7.0))
    kappa0 = kappa2 if bool(data.get("isCanonicalDiamond", True)) else 0.0

    seed_plans = []
    for sf in seed_files:
        if sf and Path(sf).exists():
            sp = json.loads(Path(sf).read_text())
            if "chosen_cands" not in sp and "pairs" in sp:
                # Reconstruct chosen_cands from pairs
                c_map = {(c["u"], c["v"], c["o"]): i for i, c in enumerate(data["cands"])}
                sp["chosen_cands"] = [c_map[(p["u"], p["v"], p["o"])] for p in sp["pairs"] if (p["u"], p["v"], p["o"]) in c_map]
            if "chosen_cands" in sp:
                d0 = oracle.derive_full_solution(
                    data, sp["chosen_cands"], kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=0.0
                )
                if d0 and d0["feasible_hmax"]:
                    seed_plans.append(make_plan_dict(data, d0, h_hex, sp.get("status", "Seed")))

    # If no seed or seed obj is below obj_opt, solve once with oracle for exact sol0
    if not seed_plans or max(p["obj_full"] for p in seed_plans) < obj_opt - 1e-2:
        # Use quick Stage-1 or 2-way solve only if seed missing
        pass

    # Use max(obj_opt, best_seed_obj) as reference optimal
    ref_obj = max([obj_opt] + [p["obj_full"] for p in seed_plans]) if seed_plans else obj_opt

    tb = 45.0 if (len(data["cands"]) >= 1000 or h_hex in ("9df9311f4fc4ac31", "21121cfe636258fb")) else 18.0
    ptl = 12.0 if (len(data["cands"]) >= 1000 or h_hex in ("9df9311f4fc4ac31", "21121cfe636258fb")) else 4.0
    pool, method, stop_reason = enumerate_block_2way_exact(
        data, h_hex, ref_obj, rel_tol=rel_tol, max_k=max_k,
        seed_plans=seed_plans, time_budget=tb, per_iter_tl=ptl,
    )
    # Sort pool by descending obj_full (keep exact seed0 first among ties)
    if pool:
        s0_key = canonical_matching_key(data["cands"], seed_plans[0]["chosen_cands"]) if seed_plans else None
        pool.sort(key=lambda p: (-round(p["obj_full"], 7), 0 if (s0_key and canonical_matching_key(data["cands"], p["chosen_cands"]) == s0_key) else 1))

    dt = time.perf_counter() - t0
    return {
        "hash": h_hex,
        "bench": meta["bench"],
        "all_benches": meta["all_benches"],
        "fn": data["fn"],
        "L": data["L"],
        "R": data["R"],
        "NL": nl,
        "NR": nr,
        "n_cands": len(data["cands"]),
        "certified": meta["certified"],
        "ref_obj": ref_obj,
        "method": method,
        "stop_reason": stop_reason,
        "sec": round(dt, 3),
        "n_sol": len(pool),
        "solutions": pool,
    }


def stage_enum(args):
    s1_dir = Path(args.s1_dir)
    out_dir = Path(args.work_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    inv = json.loads((s1_dir / "inventory.json").read_text())
    all_solves = inv["all_solves"]
    emitted = inv["emitted"]

    # Map hash -> dumped Stage-1 JSON path
    hash_to_json = {}
    for p in sorted(glob.glob(str(s1_dir / "*/*.json"))):
        if Path(p).name == "inventory.json":
            continue
        d = json.loads(Path(p).read_text())
        h = fnv1a_stage1_hash(d)
        if h not in hash_to_json:
            hash_to_json[h] = p

    b1_dir = Path(args.seed_dir) if args.seed_dir else None

    tasks = []
    for h, lst in sorted(emitted.items()):
        sv = all_solves[h]
        cert = int(sv["certified"])
        if not cert and h != "9df9311f4fc4ac31":
            continue
        cids = sorted(set(c for c, _ in lst))
        primary_bench = cids[0]
        # Prefer bench with matching JSON dir if available
        meta = {
            "bench": primary_bench,
            "all_benches": cids,
            "certified": cert,
            "obj_opt": float(sv["obj"]),
        }
        seed_files = []
        if b1_dir and (b1_dir / f"{h}.json").exists():
            seed_files.append(str(b1_dir / f"{h}.json"))
        tasks.append((h, hash_to_json[h], meta, seed_files, args.max_k, args.rel_tol))

    print(f"[U0 enum] Enumerating solution pools (k<={args.max_k}, tol<={args.rel_tol*100:.1f}%) for {len(tasks)} blocks using {args.jobs} workers...", flush=True)
    t0 = time.perf_counter()
    results = []
    with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as ex:
        futs = [ex.submit(_enum_worker, t) for t in tasks]
        done = 0
        for f in concurrent.futures.as_completed(futs):
            r = f.result()
            results.append(r)
            done += 1
            if done % 50 == 0 or r["n_cands"] >= 1000 or r["hash"] in ("9df9311f4fc4ac31", "21121cfe636258fb"):
                print(f"  [{done:3d}/{len(tasks)}] {r['bench']:18s} {r['hash']} {r['L']:18s} ({r['NL']}x{r['NR']}) n_sol={r['n_sol']:2d} [{r['method']}/{r['stop_reason']}] {r['sec']:.2f}s", flush=True)

    results.sort(key=lambda r: (r["bench"], r["hash"]))
    tot_sols = sum(r["n_sol"] for r in results)
    multi = [r for r in results if r["n_sol"] >= 2]
    print(f"\n[U0 enum] DONE in {time.perf_counter()-t0:.1f}s: {len(results)} blocks, {len(multi)} with n_sol>=2, {tot_sols} total solutions (extra variants={sum(r['n_sol'] for r in multi)}).", flush=True)

    # Save compact summary + per-block plan files
    plans_root = out_dir / "plans"
    plans_root.mkdir(parents=True, exist_ok=True)
    summary_blocks = []
    for r in results:
        bdir = plans_root / r["hash"]
        bdir.mkdir(parents=True, exist_ok=True)
        sol_meta = []
        for s_idx, sp in enumerate(r["solutions"]):
            sp_path = bdir / f"sol_{s_idx}.json"
            sp_path.write_text(json.dumps(sp))
            sol_meta.append({
                "sol_idx": s_idx,
                "obj_full": sp["obj_full"],
                "obj_stage1": sp["obj_stage1"],
                "H": sp["H"],
                "n_1way": sp["n_1way"],
                "n_2way": sp["n_2way"],
                "n_pairs": len(sp["pairs"]),
                "status": sp["status"],
                "plan_path": str(sp_path),
            })
        r_copy = {k: v for k, v in r.items() if k != "solutions"}
        r_copy["solutions"] = sol_meta
        summary_blocks.append(r_copy)

    (out_dir / "pool_enum.json").write_text(json.dumps({"blocks": summary_blocks}, indent=2))
    print(f"[U0 enum] Wrote {out_dir / 'pool_enum.json'}", flush=True)


def _find_bench_ir(bench_dirs, cid):
    for d in bench_dirs:
        p = Path(d) / f"{cid}.ll"
        if p.exists():
            return p
    raise FileNotFoundError(f"Cannot find {cid}.ll in {bench_dirs}")


def _emit_one(task):
    tag, cid, in_ll, plan_dir_files, out_ll = task
    tmpd = tempfile.mkdtemp(prefix=f"u0p_{cid}_")
    try:
        for h_hex, src_json in plan_dir_files.items():
            shutil.copyfile(src_json, os.path.join(tmpd, f"{h_hex}.json"))
        ex = ["-run-cfmelding-on-function=mergesort"] if cid.startswith("ms_") else []
        pf = ["-simplifycfg"] if cid.startswith("ms_") else []
        cmd = [
            str(OPT_BIN), "-S", "-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-region-tree-dp",
            f"-darm-ilp-plan={tmpd}", "-darm-audit-ddg", "-darm-ilp-audit",
        ] + ex + pf + [str(in_ll), "-o", str(out_ll)]
        p = subprocess.run(cmd, capture_output=True, text=True, check=True)
        ir_bytes = Path(out_ll).read_bytes()
        sha = hashlib.sha256(ir_bytes).hexdigest()[:16]
        # Extract emitted audit line for target hash if single-target
        audits = {}
        for ln in p.stderr.splitlines():
            if ln.startswith("AUDIT_ILP_PLAN "):
                kv = dict(re.findall(r"(\w+)=([^\s]*)", ln))
                audits[kv["hash"]] = kv
        return tag, sha, audits, None
    except Exception as e:
        return tag, None, {}, str(e)
    finally:
        shutil.rmtree(tmpd, ignore_errors=True)


def stage_emit(args):
    work_dir = Path(args.work_dir)
    enum_data = json.loads((work_dir / "pool_enum.json").read_text())
    blocks = enum_data["blocks"]
    bench_dirs = [Path(x) for x in args.bench_dirs.split(",")]
    ir_out = work_dir / "ir"
    ir_out.mkdir(parents=True, exist_ok=True)

    # First, emit main-path baseline IR for all 33 configs (using built-in HiGHS, no -darm-ilp-plan)
    all_cids = sorted(set(Path(p).stem for d in bench_dirs for p in d.glob("*.ll")))
    print(f"[U0 emit] Emitting main-path baseline IR for {len(all_cids)} configs...", flush=True)
    base_tasks = []
    for cid in all_cids:
        in_ll = _find_bench_ir(bench_dirs, cid)
        base_tasks.append((f"BASE::{cid}", cid, in_ll, {}, ir_out / f"BASE__{cid}.ll"))

    # Also build fast main-path plan map per config from b1_plans_full (or sol_0) so non-target blocks
    # in slow configs (lud_bs32, hydro_cal, pcm_bs128) don't re-solve HiGHS?
    # IMPORTANT: to guarantee 100% EXACT main-path fidelity on all other blocks (zero drift!),
    # pass ONLY the single target block `<hash16>.json` in `-darm-ilp-plan=<dir>`!
    # Wait: check how fast that is — for all configs except lud_bs32 (1 block!), opt takes 0.05s..3.7s!
    # With 8 parallel workers, even 800 emits take ~60s!
    var_tasks = []
    for b in blocks:
        if b["n_sol"] < 2:
            continue
        cid = b["bench"]
        in_ll = _find_bench_ir(bench_dirs, cid)
        h_hex = b["hash"]
        for s in b["solutions"]:
            s_idx = s["sol_idx"]
            tag = f"VAR::{cid}::{h_hex}::s{s_idx}"
            out_ll = ir_out / f"{cid}__{h_hex}__s{s_idx}.ll"
            var_tasks.append((tag, cid, in_ll, {h_hex: s["plan_path"]}, out_ll))

    # Also include New_LG for pcm_bs32 explicitly for reference? Already analyzed; keep pool pure!
    all_tasks = base_tasks + var_tasks
    print(f"[U0 emit] Running {len(all_tasks)} opt emits ({len(base_tasks)} baselines + {len(var_tasks)} pool variants) on {args.jobs} workers...", flush=True)
    t0 = time.perf_counter()
    manifest = {"baselines": {}, "variants": {}, "unique_ir_files": {}}
    errs = 0
    with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as ex:
        futs = [ex.submit(_emit_one, t) for t in all_tasks]
        done = 0
        for f in concurrent.futures.as_completed(futs):
            tag, sha, audits, err = f.result()
            done += 1
            if err:
                errs += 1
                print(f"  [ERR] {tag}: {err}", flush=True)
                continue
            parts = tag.split("::")
            if parts[0] == "BASE":
                cid = parts[1]
                ll_file = f"BASE__{cid}.ll"
                manifest["baselines"][cid] = {"file": ll_file, "sha": sha}
                manifest["unique_ir_files"].setdefault((cid, sha), ll_file)
            else:
                _, cid, h_hex, s_str = parts
                s_idx = int(s_str[1:])
                ll_file = f"{cid}__{h_hex}__s{s_idx}.ll"
                key = f"{h_hex}::s{s_idx}"
                audit = audits.get(h_hex, {})
                manifest["variants"][key] = {
                    "cid": cid, "hash": h_hex, "sol_idx": s_idx,
                    "file": ll_file, "sha": sha,
                    "audit_net": audit.get("net"),
                    "audit_reg": audit.get("reg"),
                    "audit_reject": audit.get("reject"),
                    "audit_H": audit.get("emitted_H"),
                }
                manifest["unique_ir_files"].setdefault((cid, sha), ll_file)
            if done % 100 == 0 or done == len(all_tasks):
                print(f"  [{done:4d}/{len(all_tasks)}] elapsed={time.perf_counter()-t0:.1f}s unique_IRs={len(manifest['unique_ir_files'])} errs={errs}", flush=True)

    # Convert tuple keys for JSON
    uniq_list = [
        {"cid": cid, "sha": sha, "file": fname}
        for (cid, sha), fname in sorted(manifest["unique_ir_files"].items())
    ]
    manifest["unique_ir_files"] = uniq_list
    (work_dir / "emit_manifest.json").write_text(json.dumps(manifest, indent=2))
    print(f"[U0 emit] DONE in {time.perf_counter()-t0:.1f}s: {len(var_tasks)} variants deduplicated to {len(uniq_list)} unique IRs (errs={errs}).", flush=True)


REMOTE_COMPILE_SCRIPT = r'''#!/usr/bin/env python3
import concurrent.futures, json, os, re, subprocess, sys, time
from pathlib import Path

WORK = Path("/tmp/u0_pool_eval")
ROCM = Path("/opt/rocm")
ROCM_LLVM = ROCM / "llvm/bin"
ARCH = "gfx906"
OSS_BENCHES = {
    "athena_hlld", "cholla_exact", "cholla_hlld", "quantlib_ivol",
    "rsbench_faddeeva", "su2_ausm_up", "opencv_hsv_lab",
}
GFX906_TIERS = [
    (24, 10), (28, 9), (32, 8), (36, 7), (40, 6),
    (48, 5), (64, 4), (84, 3), (128, 2), (256, 1),
]
def gfx906_waves(vgpr, sgpr):
    wv = 1
    for lim, w in GFX906_TIERS:
        if vgpr <= lim:
            wv = w
            break
    sa = max(16, ((max(1, sgpr) + 15) // 16) * 16)
    return min(wv, min(10, 800 // sa))

def parse_isa_per_func(asm_path):
    txt = Path(asm_path).read_text()
    # Parse per-kernel metadata (.amdhsa_kernel <fn> ... .end_amdhsa_kernel)
    kmeta = {}
    for m in re.finditer(r"\.amdhsa_kernel\s+(\S+)(.*?)\.end_amdhsa_kernel", txt, re.S):
        fn, blk = m.group(1), m.group(2)
        v = re.search(r"\.amdhsa_next_free_vgpr\s+(\d+)", blk)
        s = re.search(r"\.amdhsa_next_free_sgpr\s+(\d+)", blk)
        p = re.search(r"\.amdhsa_private_segment_fixed_size\s+(\d+)", blk)
        vgpr = int(v.group(1)) if v else 0
        sgpr = int(s.group(1)) if s else 0
        spill = int(p.group(1)) if p else 0
        kmeta[fn] = {"vgpr": vgpr, "sgpr": sgpr, "spill": spill, "waves": gfx906_waves(vgpr, sgpr)}

    # Also parse .amdgpu_metadata / device function comments if non-kernel function
    # Count ISA instructions per function
    fn_isa = {}
    fn_mask = {}
    fn_exec = {}
    cur_fn = None
    for line in txt.splitlines():
        s = line.strip()
        m = re.match(r"\.type\s+([^,]+),@function", s)
        if m:
            cur_fn = m.group(1)
            fn_isa[cur_fn] = 0
            fn_mask[cur_fn] = 0
            fn_exec[cur_fn] = 0
            continue
        if s.startswith(".Lfunc_end"):
            cur_fn = None
            continue
        if cur_fn is None or not s or s.startswith((";", ".")) or s.endswith(":"):
            continue
        code = s.split(";")[0].strip()
        if not code:
            continue
        op = code.split()[0]
        fn_isa[cur_fn] += 1
        if op.startswith("v_cndmask"):
            fn_mask[cur_fn] += 1
        if "exec" in code and op.startswith(("s_and_saveexec", "s_or_b64", "s_or_b32", "s_xor_b64", "s_xor_b32", "s_andn2_b64", "s_andn2_b32")):
            fn_exec[cur_fn] += 1

    # Merge function ISA + kernel metadata (also compute whole-module totals)
    funcs = {}
    for fn, isa in fn_isa.items():
        km = kmeta.get(fn)
        if km is None and kmeta:
            # Fallback to max across kernels in module (e.g. inlined device function)
            best_k = max(kmeta.values(), key=lambda x: x["vgpr"])
            km = dict(best_k)
        elif km is None:
            km = {"vgpr": 0, "sgpr": 0, "spill": 0, "waves": 10}
        funcs[fn] = {
            "isa": isa, "mask": fn_mask[fn], "exec": fn_exec[fn],
            "vgpr": km["vgpr"], "sgpr": km["sgpr"], "spill": km["spill"], "waves": km["waves"],
        }
    tot_isa = sum(fn_isa.values())
    max_v = max([m["vgpr"] for m in kmeta.values()] or [0])
    max_s = max([m["sgpr"] for m in kmeta.values()] or [0])
    max_p = max([m["spill"] for m in kmeta.values()] or [0])
    min_w = min([m["waves"] for m in kmeta.values()] or [gfx906_waves(max_v, max_s)])
    return {
        "module": {"isa": tot_isa, "vgpr": max_v, "sgpr": max_s, "spill": max_p, "waves": min_w},
        "funcs": funcs,
    }

def compile_one(item):
    cid, sha, fname = item["cid"], item["sha"], item["file"]
    in_ll = WORK / "ir" / fname
    bdir = WORK / "build" / f"{cid}_{sha}"
    bdir.mkdir(parents=True, exist_ok=True)
    src = in_ll
    try:
        if cid in OSS_BENCHES:
            bc_dir = ROCM / "amdgcn/bitcode"
            bc_libs = [
                bc_dir / "ocml.bc", bc_dir / "ockl.bc",
                bc_dir / "oclc_daz_opt_off.bc", bc_dir / "oclc_correctly_rounded_sqrt_on.bc",
                bc_dir / "oclc_finite_only_off.bc", bc_dir / "oclc_unsafe_math_off.bc",
                bc_dir / "oclc_wavefrontsize64_on.bc", bc_dir / "oclc_isa_version_906.bc",
            ]
            linked = bdir / "linked.bc"
            cmd = [str(ROCM_LLVM / "llvm-link"), str(in_ll)]
            for lib in bc_libs:
                if lib.exists():
                    cmd += ["-only-needed", str(lib)]
            cmd += ["-o", str(linked)]
            subprocess.run(cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
            src = linked
        o3_ll = bdir / "o3.ll"
        asm_s = bdir / "out.s"
        subprocess.run([str(ROCM_LLVM / "opt"), "-O3", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}", str(src), "-S", "-o", str(o3_ll)],
                       check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=180)
        subprocess.run([str(ROCM_LLVM / "llc"), "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}", "-O3", str(o3_ll), "-o", str(asm_s)],
                       check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=180)
        res = parse_isa_per_func(asm_s)
        return f"{cid}::{sha}", res, None
    except Exception as e:
        return f"{cid}::{sha}", None, str(e)

def main():
    items = json.loads((WORK / "unique_ir_files.json").read_text())
    jobs = int(sys.argv[1]) if len(sys.argv) > 1 else os.cpu_count() or 8
    print(f"[z390] Compiling {len(items)} unique IRs to {ARCH} on {jobs} workers...", flush=True)
    t0 = time.perf_counter()
    out = {}
    errs = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        futs = [ex.submit(compile_one, it) for it in items]
        done = 0
        for f in concurrent.futures.as_completed(futs):
            k, res, err = f.result()
            done += 1
            if err:
                errs += 1
                out[k] = {"error": err}
            else:
                out[k] = res
            if done % 50 == 0 or done == len(items):
                print(f"  [{done:4d}/{len(items)}] elapsed={time.perf_counter()-t0:.1f}s errs={errs}", flush=True)
    (WORK / "z390_isa_results.json").write_text(json.dumps(out, indent=2))
    print(f"[z390] DONE in {time.perf_counter()-t0:.1f}s (errs={errs})", flush=True)

if __name__ == "__main__":
    main()
'''


def stage_compile_z390(args):
    work_dir = Path(args.work_dir)
    manifest = json.loads((work_dir / "emit_manifest.json").read_text())
    uniq = manifest["unique_ir_files"]
    print(f"[U0 compile-z390] Packaging {len(uniq)} unique IR files for z390...", flush=True)

    stage_tmp = work_dir / "z390_pkg"
    if stage_tmp.exists():
        shutil.rmtree(stage_tmp)
    (stage_tmp / "ir").mkdir(parents=True)
    for it in uniq:
        shutil.copyfile(work_dir / "ir" / it["file"], stage_tmp / "ir" / it["file"])
    (stage_tmp / "unique_ir_files.json").write_text(json.dumps(uniq, indent=2))
    (stage_tmp / "compile_z390.py").write_text(REMOTE_COMPILE_SCRIPT)

    subprocess.run(["ssh", "z390", "rm -rf /tmp/u0_pool_eval && mkdir -p /tmp/u0_pool_eval"], check=True)
    tar_p = subprocess.Popen(["tar", "cf", "-", "-C", str(stage_tmp), "."], stdout=subprocess.PIPE)
    ssh_p = subprocess.Popen(["ssh", "z390", "tar xf - -C /tmp/u0_pool_eval"], stdin=tar_p.stdout)
    tar_p.stdout.close()
    assert tar_p.wait() == 0 and ssh_p.wait() == 0

    print("[U0 compile-z390] Running ROCm 6.3.4 opt -O3 + llc -O3 on z390...", flush=True)
    subprocess.run(["ssh", "z390", f"python3 /tmp/u0_pool_eval/compile_z390.py {args.z390_jobs}"], check=True)

    subprocess.run(["scp", "z390:/tmp/u0_pool_eval/z390_isa_results.json", str(work_dir / "z390_isa_results.json")], check=True)
    print(f"[U0 compile-z390] Saved {work_dir / 'z390_isa_results.json'}", flush=True)


def stage_report(args):
    work_dir = Path(args.work_dir)
    enum_data = json.loads((work_dir / "pool_enum.json").read_text())
    manifest = json.loads((work_dir / "emit_manifest.json").read_text())
    z390 = json.loads((work_dir / "z390_isa_results.json").read_text())

    def lookup_metrics(cid, sha, fn):
        rec = z390.get(f"{cid}::{sha}", {})
        if "error" in rec or not rec:
            return None
        fdict = rec.get("funcs", {})
        if fn in fdict:
            return fdict[fn]
        # Fallback to module totals (e.g. inlined helper function)
        return rec.get("module")

    rows = []
    n_cert_tot = 0
    n_multi = 0
    n_isa_gt5 = 0
    n_wave_cross = 0
    n_either = 0
    n_vgpr_diff = 0
    n_isa_diff = 0

    for b in enum_data["blocks"]:
        cid = b["bench"]
        h_hex = b["hash"]
        fn = b["fn"]
        if b["certified"]:
            n_cert_tot += 1

        sol_records = []
        if b["n_sol"] < 2:
            binfo = manifest["baselines"][cid]
            m = lookup_metrics(cid, binfo["sha"], fn)
            for s in b["solutions"]:
                sol_records.append({
                    "sol_idx": s["sol_idx"],
                    "obj_full": s["obj_full"],
                    "H": s["H"],
                    "n_pairs": s["n_pairs"],
                    "sha": binfo["sha"],
                    **(m or {"isa": -1, "vgpr": -1, "sgpr": -1, "waves": -1, "spill": -1}),
                })
        else:
            n_multi += 1
            for s in b["solutions"]:
                vinfo = manifest["variants"].get(f"{h_hex}::s{s['sol_idx']}")
                m = lookup_metrics(cid, vinfo["sha"], fn) if vinfo else None
                sol_records.append({
                    "sol_idx": s["sol_idx"],
                    "obj_full": s["obj_full"],
                    "H": s["H"],
                    "n_pairs": s["n_pairs"],
                    "sha": vinfo["sha"] if vinfo else "",
                    "audit_net": vinfo.get("audit_net") if vinfo else None,
                    "audit_reg": vinfo.get("audit_reg") if vinfo else None,
                    "audit_reject": vinfo.get("audit_reject") if vinfo else None,
                    **(m or {"isa": -1, "vgpr": -1, "sgpr": -1, "waves": -1, "spill": -1}),
                })

        valid = [r for r in sol_records if r.get("isa", -1) >= 0]
        if valid:
            isas = [r["isa"] for r in valid]
            vgprs = [r["vgpr"] for r in valid]
            waves = [r["waves"] for r in valid]
            objs = [r["obj_full"] for r in valid]
            isa_min, isa_max = min(isas), max(isas)
            vgpr_min, vgpr_max = min(vgprs), max(vgprs)
            w_min, w_max = min(waves), max(waves)
            isa_span_pct = (100.0 * (isa_max - isa_min) / isa_min) if isa_min > 0 else 0.0
            vgpr_span = vgpr_max - vgpr_min
            wave_cross = (w_max != w_min)
            isa_gt5 = (isa_span_pct > 5.0)
            if b["certified"]:
                if isa_max != isa_min:
                    n_isa_diff += 1
                if vgpr_span > 0:
                    n_vgpr_diff += 1
                if isa_gt5:
                    n_isa_gt5 += 1
                if wave_cross:
                    n_wave_cross += 1
                if isa_gt5 or wave_cross:
                    n_either += 1
        else:
            isa_min = isa_max = vgpr_min = vgpr_max = w_min = w_max = -1
            isa_span_pct = 0.0
            vgpr_span = 0
            wave_cross = isa_gt5 = False

        rows.append({
            "bench": cid, "hash": h_hex, "fn": fn, "L": b["L"], "R": b["R"],
            "NL": b["NL"], "NR": b["NR"], "certified": b["certified"],
            "method": b["method"], "stop_reason": b["stop_reason"],
            "n_sol": b["n_sol"],
            "n_unique_ir": len(set(r["sha"] for r in valid)),
            "obj_min": min(objs) if valid else b["ref_obj"],
            "obj_max": max(objs) if valid else b["ref_obj"],
            "isa_min": isa_min, "isa_max": isa_max, "isa_span": isa_max - isa_min,
            "isa_span_pct": round(isa_span_pct, 2),
            "vgpr_min": vgpr_min, "vgpr_max": vgpr_max, "vgpr_span": vgpr_span,
            "waves_min": w_min, "waves_max": w_max,
            "isa_gt5": isa_gt5, "wave_cross": wave_cross,
            "solutions": sol_records,
        })

    report = {
        "summary": {
            "total_blocks": len(rows),
            "certified_blocks": n_cert_tot,
            "blocks_with_n_sol_ge_2": n_multi,
            "cert_with_isa_diff": n_isa_diff,
            "cert_with_vgpr_diff": n_vgpr_diff,
            "cert_with_isa_gt5pct": n_isa_gt5,
            "cert_with_wave_cross": n_wave_cross,
            "cert_with_isa_gt5pct_or_wave_cross": n_either,
        },
        "blocks": rows,
    }
    (work_dir / "u0_report.json").write_text(json.dumps(report, indent=2))
    print("\n=== U0 SOLUTION POOL SUMMARY ===")
    print(json.dumps(report["summary"], indent=2))

    print("\n=== Blocks with ISA or VGPR variation (sorted by wave_cross, isa_span_pct, vgpr_span) ===")
    varied = [r for r in rows if r["isa_span"] > 0 or r["vgpr_span"] > 0 or r["hash"] in ("9df9311f4fc4ac31", "21121cfe636258fb")]
    varied.sort(key=lambda r: (not r["wave_cross"], -r["isa_span_pct"], -r["vgpr_span"], -r["isa_span"]))
    print(f"{'Bench':18s} {'Hash':16s} {'L vs R':28s} {'Cert':4s} {'Sol':3s} {'UIR':3s} {'Obj range':17s} {'ISA range (Δ%)':20s} {'VGPR':11s} {'Waves':7s}")
    for r in varied:
        lr = f"{r['L']} vs {r['R']}"[:28]
        obj_s = f"{r['obj_min']:.1f}..{r['obj_max']:.1f}"
        isa_s = f"{r['isa_min']}..{r['isa_max']} ({r['isa_span_pct']:.1f}%)"
        vg_s = f"{r['vgpr_min']}..{r['vgpr_max']} (+{r['vgpr_span']})"
        wv_s = f"{r['waves_min']}..{r['waves_max']}"
        flag = " *" if (r["isa_gt5"] or r["wave_cross"]) else ""
        print(f"{r['bench']:18s} {r['hash']:16s} {lr:28s} {r['certified']:4d} {r['n_sol']:3d} {r['n_unique_ir']:3d} {obj_s:17s} {isa_s:20s} {vg_s:11s} {wv_s:7s}{flag}")

    for target_h, title in [("9df9311f4fc4ac31", "rsbench_faddeeva if.then11"), ("21121cfe636258fb", "pcm_bs32 for.body25")]:
        print(f"\n=== ALL SOLUTIONS: {title} ({target_h}) ===")
        hit = [r for r in rows if r["hash"] == target_h]
        if not hit:
            print("  NOT FOUND")
            continue
        r = hit[0]
        print(f"{'Sol':3s} {'Obj':10s} {'H':2s} {'Pairs':5s} {'Reg':6s} {'Net':8s} {'ISA':5s} {'VGPR':4s} {'SGPR':4s} {'Waves':5s} {'Spill':5s} {'IR_SHA':16s}")
        for s in r["solutions"]:
            print(f"{s['sol_idx']:3d} {s['obj_full']:10.4f} {s['H']:2d} {s['n_pairs']:5d} {str(s.get('audit_reg') or '-'):6s} {str(s.get('audit_net') or '-'):8s} {s['isa']:5d} {s['vgpr']:4d} {s['sgpr']:4d} {s['waves']:5d} {s['spill']:5d} {s['sha']:16s}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--stage", required=True, choices=["enum", "emit", "compile-z390", "report"])
    ap.add_argument("--s1-dir", default="/tmp/u0_s1")
    ap.add_argument("--work-dir", default="/tmp/u0_pool")
    ap.add_argument("--seed-dir", default="/Users/chh/.gemini/antigravity/brain/99d8a37e-4ab6-4ba1-98a8-0766f7e6616d/scratch/b1_plans_full")
    ap.add_argument("--bench-dirs", default="/Users/chh/.gemini/antigravity/brain/99d8a37e-4ab6-4ba1-98a8-0766f7e6616d/scratch/bench_ir,/Users/chh/.gemini/antigravity/brain/99d8a37e-4ab6-4ba1-98a8-0766f7e6616d/scratch/bench_ir_extra")
    ap.add_argument("--max-k", type=int, default=10)
    ap.add_argument("--rel-tol", type=float, default=0.01)
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--z390-jobs", type=int, default=12)
    args = ap.parse_args()

    if args.stage == "enum":
        stage_enum(args)
    elif args.stage == "emit":
        stage_emit(args)
    elif args.stage == "compile-z390":
        stage_compile_z390(args)
    elif args.stage == "report":
        stage_report(args)


if __name__ == "__main__":
    main()
