#!/usr/bin/env python3
"""
Exact Stage-1 & Full (Stage-1 + Guard Segments) B2B Instruction Melding MILP Solver
(HiGHS + Clique-Aggregated Select Cuts + Lazy Cycle Cuts / Big-M TOPO).

Modes:
  1. Default (without --with-guard):
     Exact Stage-1 MILP (C1 one-to-one, C2 acyclicity, C3 aggregated select cover,
     Exit PHI cover). Behavior is identical to v2.0-lagrangian-stage1.

  2. Full ILP (--with-guard):
     Simultaneously optimizes matching x_m, select y_s, guard assignment g_w,
     branch layer h_w in 0..HMAX, and guard segment count H in 0..HMAX:
       max sum b_m x_m - sum sigma_s y_s + sum_{s in Exit} sigma_s
           - kappa * H + kappa0 - eps * sum g_w
     subject to (C1), (C2), (C3), (Exit), plus (G1)-(G3) and (L1)-(L4).
"""

import argparse
import collections
import json
import math
import multiprocessing as mp
import os
import subprocess
import sys
import tempfile
import time
import highspy


def find_minimal_cycle_pairs(nl, nr, edges_l, edges_r, matched_pairs):
    """
    Build contracted graph (G_L U G_R) / M and find a short directed cycle
    returning the set of matched pairs (u, v) participating in that cycle.
    Returns [] if acyclic.
    """
    if not matched_pairs:
        return []

    node_l = [-1] * nl
    node_r = [-1] * nr
    pair_of_node = {}  # cnode_id -> (u, v)
    num_c = 0

    for u, v in matched_pairs:
        node_l[u] = num_c
        node_r[v] = num_c
        pair_of_node[num_c] = (u, v)
        num_c += 1
    for u in range(nl):
        if node_l[u] < 0:
            node_l[u] = num_c
            num_c += 1
    for v in range(nr):
        if node_r[v] < 0:
            node_r[v] = num_c
            num_c += 1

    adj = [set() for _ in range(num_c)]
    for u1, u2 in edges_l:
        a, b = node_l[u1], node_l[u2]
        if a == b:
            return [pair_of_node[a]]
        adj[a].add(b)
    for v1, v2 in edges_r:
        a, b = node_r[v1], node_r[v2]
        if a == b:
            return [pair_of_node[a]]
        adj[a].add(b)

    # Kahn's algorithm: quick O(V+E) check for acyclicity
    indeg = [0] * num_c
    for a in range(num_c):
        for b in adj[a]:
            indeg[b] += 1
    q = collections.deque(i for i in range(num_c) if indeg[i] == 0)
    visited = 0
    while q:
        u = q.popleft()
        visited += 1
        for w in adj[u]:
            indeg[w] -= 1
            if indeg[w] == 0:
                q.append(w)
    if visited == num_c:
        return []

    # Graph has a cycle! Find a shortest cycle involving merged nodes via BFS
    # restricted to nodes still in the non-DAG core (indeg > 0).
    core = {i for i in range(num_c) if indeg[i] > 0}
    best_cyc_pairs = None

    for start in sorted(core):
        if start not in pair_of_node:
            continue
        parent = {}
        dq = collections.deque()
        for nxt in adj[start]:
            if nxt in core:
                parent[nxt] = start
                dq.append(nxt)
        found = False
        while dq:
            cur = dq.popleft()
            if cur == start:
                found = True
                break
            for nxt in adj[cur]:
                if nxt in core and nxt not in parent:
                    parent[nxt] = cur
                    dq.append(nxt)
        if found:
            cyc_nodes = [start]
            cur = parent[start]
            while cur != start:
                cyc_nodes.append(cur)
                cur = parent[cur]
            cyc_pairs = [pair_of_node[n] for n in cyc_nodes if n in pair_of_node]
            if cyc_pairs and (best_cyc_pairs is None or len(cyc_pairs) < len(best_cyc_pairs)):
                best_cyc_pairs = cyc_pairs
                if len(best_cyc_pairs) <= 2:
                    break
    return best_cyc_pairs or []


def derive_full_solution(
    data, chosen_cands, kappa=None, kappa2=None, kappa0=None, hmax=None, eps_g=0.0
):
    """
    Given an acyclic list of chosen candidate indices, deterministically compute
    exact minimal y_s, minimal g_L/g_R (fixed point of G1/G2/G3), exact longest-path
    h_L/h_R (satisfying L1/L2/L3), exact H (L4), 1-way/2-way layer breakdown
    (aL, aR, b), continuous topological labels t_L/t_R, and exact full objective values
    (both 1-way uniform kappa and exact 1-way/2-way kappa1/kappa2).
    Returns None if chosen_cands violates C1 or C2.
    """
    nl = data["NL"]
    nr = data["NR"]
    edges_l = data["edgesL"]
    edges_r = data["edgesR"]
    cands = data["cands"]
    selects = data["selects"]
    non_spec_l = data.get("nonSpecL", [0] * nl)
    non_spec_r = data.get("nonSpecR", [0] * nr)

    if hmax is None:
        hmax = int(data.get("maxBranchSplits", 16))
    if kappa is None:
        kappa = float(data.get("costSplit1Way", 4.0))
    if kappa2 is None:
        kappa2 = float(data.get("costSplit2Way", 7.0))
    if kappa0 is None:
        is_canon = bool(data.get("isCanonicalDiamond", True))
        kappa0 = kappa2 if is_canon else 0.0

    num_c = len(cands)
    num_s = len(selects)

    x = [0] * num_c
    mu_l = [0] * nl
    mu_r = [0] * nr
    matched_set = set()
    matched_pairs = []
    for idx in chosen_cands:
        if idx < 0 or idx >= num_c:
            return None
        x[idx] = 1
        u, v = cands[idx]["u"], cands[idx]["v"]
        mu_l[u] += 1
        mu_r[v] += 1
        if mu_l[u] > 1 or mu_r[v] > 1:
            return None
        matched_set.add((u, v))
        matched_pairs.append((u, v))

    # Build contracted DAG & verify C2 acyclicity
    node_l = [-1] * nl
    node_r = [-1] * nr
    num_cn = 0
    for u, v in matched_pairs:
        node_l[u] = num_cn
        node_r[v] = num_cn
        num_cn += 1
    for u in range(nl):
        if node_l[u] < 0:
            node_l[u] = num_cn
            num_cn += 1
    for v in range(nr):
        if node_r[v] < 0:
            node_r[v] = num_cn
            num_cn += 1

    cadj = [set() for _ in range(num_cn)]
    for u1, u2 in edges_l:
        a, b = node_l[u1], node_l[u2]
        if a == b:
            return None
        cadj[a].add(b)
    for v1, v2 in edges_r:
        a, b = node_r[v1], node_r[v2]
        if a == b:
            return None
        cadj[a].add(b)

    indeg = [0] * num_cn
    for a in range(num_cn):
        for b in cadj[a]:
            indeg[b] += 1
    q = collections.deque(i for i in range(num_cn) if indeg[i] == 0)
    topo_order = []
    while q:
        cur = q.popleft()
        topo_order.append(cur)
        for nxt in cadj[cur]:
            indeg[nxt] -= 1
            if indeg[nxt] == 0:
                q.append(nxt)
    if len(topo_order) != num_cn:
        return None

    # Minimal y_s satisfying (C3) and (Exit)
    y = [0] * num_s
    for idx in chosen_cands:
        for s_idx in cands[idx]["reqs"]:
            prod = selects[s_idx]["prod"]
            if not prod or (prod[0], prod[1]) not in matched_set:
                y[s_idx] = 1
    for s_idx, s in enumerate(selects):
        if s.get("is_exit", False):
            prod = s["prod"]
            if not prod or (prod[0], prod[1]) not in matched_set:
                y[s_idx] = 1

    # Minimal g_L, g_R satisfying (G1), (G2), (G3) via fixed point on DDGs
    g_l = [1 if (non_spec_l[u] and mu_l[u] == 0) else 0 for u in range(nl)]
    g_r = [1 if (non_spec_r[v] and mu_r[v] == 0) else 0 for v in range(nr)]
    changed = True
    while changed:
        changed = False
        for a, w in edges_l:
            if g_l[a] == 1 and mu_l[w] == 0 and g_l[w] == 0:
                g_l[w] = 1
                changed = True
        for a, w in edges_r:
            if g_r[a] == 1 and mu_r[w] == 0 and g_r[w] == 0:
                g_r[w] = 1
                changed = True

    # Exact minimal h on contracted DAG satisfying (L1), (L2), (L3)
    cn_g = [0] * num_cn
    for u in range(nl):
        if g_l[u]:
            cn_g[node_l[u]] = 1
    for v in range(nr):
        if g_r[v]:
            cn_g[node_r[v]] = 1

    cn_h = [0] * num_cn
    for a in topo_order:
        for b in cadj[a]:
            w_edge = 1 if (cn_g[a] == 1 and cn_g[b] == 0) else 0
            if cn_h[a] + w_edge > cn_h[b]:
                cn_h[b] = cn_h[a] + w_edge

    h_l = [cn_h[node_l[u]] for u in range(nl)]
    h_r = [cn_h[node_r[v]] for v in range(nr)]

    H_val = 0
    for u in range(nl):
        if g_l[u]:
            H_val = max(H_val, h_l[u] + 1)
    for v in range(nr):
        if g_r[v]:
            H_val = max(H_val, h_r[v] + 1)

    # Topological positions t_L, t_R satisfying t(a) - t(b) <= -1 and t_L(u) == t_R(v)
    cn_pos = [0.0] * num_cn
    for pos, cn_id in enumerate(topo_order):
        cn_pos[cn_id] = float(pos)
    t_l = [cn_pos[node_l[u]] for u in range(nl)]
    t_r = [cn_pos[node_r[v]] for v in range(nr)]

    exit_const = sum(float(s["sigma"]) for s in selects if s.get("is_exit", False))
    obj_stage1 = (
        sum(float(cands[i]["b"]) for i in chosen_cands)
        - sum(float(selects[s]["sigma"]) * y[s] for s in range(num_s))
        + exit_const
    )
    obj_full = obj_stage1 - kappa * H_val + kappa0 - eps_g * (sum(g_l) + sum(g_r))

    # Exact 1-way / 2-way layer breakdown from (g, h)
    k_eff = min(hmax, sum(non_spec_l) + sum(non_spec_r))
    a_l = [0] * k_eff
    a_r = [0] * k_eff
    for u in range(nl):
        if g_l[u] and h_l[u] < k_eff:
            a_l[h_l[u]] = 1
    for v in range(nr):
        if g_r[v] and h_r[v] < k_eff:
            a_r[h_r[v]] = 1
    b_k = [1 if (a_l[k] and a_r[k]) else 0 for k in range(k_eff)]
    n_2way = sum(b_k)
    n_1way = sum(a_l) + sum(a_r) - 2 * n_2way
    obj_full_2way = (
        obj_stage1
        - (kappa * n_1way + kappa2 * n_2way)
        + kappa0
        - eps_g * (sum(g_l) + sum(g_r))
    )

    col_base = [float(v) for v in x] + [float(v) for v in y]
    col_guard = (
        col_base
        + [float(v) for v in g_l]
        + [float(v) for v in g_r]
        + [float(v) for v in h_l]
        + [float(v) for v in h_r]
        + [float(H_val)]
    )
    col_guard_topo = col_guard + t_l + t_r

    lam_l_flat = []
    for u in range(nl):
        for k in range(k_eff):
            lam_l_flat.append(1.0 if (g_l[u] and h_l[u] == k) else 0.0)
    lam_r_flat = []
    for v in range(nr):
        for k in range(k_eff):
            lam_r_flat.append(1.0 if (g_r[v] and h_r[v] == k) else 0.0)
    col_2way = (
        col_guard
        + lam_l_flat
        + lam_r_flat
        + [float(v) for v in a_l]
        + [float(v) for v in a_r]
        + [float(v) for v in b_k]
    )
    col_2way_topo = col_2way + t_l + t_r

    return {
        "chosen_cands": list(chosen_cands),
        "x": x,
        "y": y,
        "gL": g_l,
        "gR": g_r,
        "hL": h_l,
        "hR": h_r,
        "H": H_val,
        "n_1way": n_1way,
        "n_2way": n_2way,
        "aL": a_l,
        "aR": a_r,
        "b_k": b_k,
        "tL": t_l,
        "tR": t_r,
        "feasible_hmax": (H_val <= hmax and max(h_l + h_r + [0]) <= hmax),
        "obj_stage1": obj_stage1,
        "obj_full": obj_full,
        "obj_full_2way": obj_full_2way,
        "col_guard": col_guard,
        "col_guard_topo": col_guard_topo,
        "col_2way": col_2way,
        "col_2way_topo": col_2way_topo,
    }


def verify_full_solution(data, sol, hmax=None):
    """Independently verify all constraints C1, C2, C3, Exit, G1-G3, L1-L4."""
    nl, nr = data["NL"], data["NR"]
    edges_l, edges_r = data["edgesL"], data["edgesR"]
    cands, selects = data["cands"], data["selects"]
    non_spec_l = data.get("nonSpecL", [0] * nl)
    non_spec_r = data.get("nonSpecR", [0] * nr)
    if hmax is None:
        hmax = int(data.get("maxBranchSplits", 16))

    x = sol["x"]
    y = sol["y"]
    g_l, g_r = sol["gL"], sol["gR"]
    h_l, h_r = sol["hL"], sol["hR"]
    H_val = sol["H"]

    mu_l = [0] * nl
    mu_r = [0] * nr
    pair_x = collections.defaultdict(int)
    matched_pairs = []
    for i, c in enumerate(cands):
        if x[i]:
            mu_l[c["u"]] += 1
            mu_r[c["v"]] += 1
            pair_x[(c["u"], c["v"])] += 1
            matched_pairs.append((c["u"], c["v"]))
    # C1
    if any(m > 1 for m in mu_l) or any(m > 1 for m in mu_r):
        return False, "C1"
    # C2
    if find_minimal_cycle_pairs(nl, nr, edges_l, edges_r, matched_pairs):
        return False, "C2"
    # C3
    for i, c in enumerate(cands):
        if x[i]:
            for s_idx in c["reqs"]:
                prod = selects[s_idx]["prod"]
                px = pair_x[(prod[0], prod[1])] if prod else 0
                if px + y[s_idx] < 1:
                    return False, f"C3({i},{s_idx})"
    # Exit
    for s_idx, s in enumerate(selects):
        if s.get("is_exit", False):
            prod = s["prod"]
            px = pair_x[(prod[0], prod[1])] if prod else 0
            if px + y[s_idx] < 1:
                return False, f"Exit({s_idx})"
    # G1, G3
    for u in range(nl):
        if non_spec_l[u] and g_l[u] < 1 - mu_l[u]:
            return False, f"G1_L({u})"
        if g_l[u] > 1 - mu_l[u]:
            return False, f"G3_L({u})"
    for v in range(nr):
        if non_spec_r[v] and g_r[v] < 1 - mu_r[v]:
            return False, f"G1_R({v})"
        if g_r[v] > 1 - mu_r[v]:
            return False, f"G3_R({v})"
    # G2, L1, L3
    for a, b in edges_l:
        if g_l[b] < g_l[a] - mu_l[b]:
            return False, f"G2_L({a},{b})"
        if h_l[b] < h_l[a]:
            return False, f"L1_L({a},{b})"
        if g_l[a] == 1 and g_l[b] == 0 and h_l[b] < h_l[a] + 1:
            return False, f"L3_L({a},{b})"
    for a, b in edges_r:
        if g_r[b] < g_r[a] - mu_r[b]:
            return False, f"G2_R({a},{b})"
        if h_r[b] < h_r[a]:
            return False, f"L1_R({a},{b})"
        if g_r[a] == 1 and g_r[b] == 0 and h_r[b] < h_r[a] + 1:
            return False, f"L3_R({a},{b})"
    # L2
    for (u, v), xv in pair_x.items():
        if xv >= 1 and h_l[u] != h_r[v]:
            return False, f"L2({u},{v})"
    # L4 and bounds
    if H_val < 0 or H_val > hmax:
        return False, "H_bounds"
    for u in range(nl):
        if h_l[u] < 0 or h_l[u] > hmax:
            return False, f"hL_bounds({u})"
        if g_l[u] == 1 and H_val < h_l[u] + 1:
            return False, f"L4_L({u})"
    for v in range(nr):
        if h_r[v] < 0 or h_r[v] > hmax:
            return False, f"hR_bounds({v})"
        if g_r[v] == 1 and H_val < h_r[v] + 1:
            return False, f"L4_R({v})"
    return True, "OK"


def get_lagflow_warm_start_cands(data, lag_bin, max_iters=50):
    """Invoke standalone lag_offline_verify to export LagFlow's chosen candidates."""
    if not lag_bin or not os.path.exists(lag_bin) or len(data["cands"]) == 0:
        return []
    nl, nr = data["NL"], data["NR"]
    edges_l, edges_r = data["edgesL"], data["edgesR"]
    cands, selects = data["cands"], data["selects"]
    with tempfile.TemporaryDirectory() as td:
        in_txt = os.path.join(td, "inst.txt")
        out_cands = os.path.join(td, "cands.txt")
        with open(in_txt, "w") as f:
            f.write(f"{nl} {nr} {len(edges_l)} {len(edges_r)} {len(cands)} {len(selects)}\n")
            for a, b in edges_l:
                f.write(f"{a} {b}\n")
            for a, b in edges_r:
                f.write(f"{a} {b}\n")
            for c in cands:
                reqs = c["reqs"]
                req_str = " ".join(str(r) for r in reqs)
                f.write(f"{c['u']} {c['v']} {c['o']} {c['b']:.17g} {len(reqs)}")
                if req_str:
                    f.write(f" {req_str}")
                f.write("\n")
            for s in selects:
                prod = s["prod"]
                pu, pv = (prod[0], prod[1]) if prod else (-1, -1)
                ie = 1 if s.get("is_exit", False) else 0
                f.write(f"{s['sigma']:.17g} {pu} {pv} {ie}\n")
            ns_l = data.get("nonSpecL", [0] * nl)
            ns_r = data.get("nonSpecR", [0] * nr)
            f.write(" ".join(str(int(x)) for x in ns_l) + "\n")
            f.write(" ".join(str(int(x)) for x in ns_r) + "\n")
        res = subprocess.run(
            [lag_bin, in_txt, str(max_iters), out_cands],
            capture_output=True, text=True, timeout=60,
        )
        if res.returncode != 0 or not os.path.exists(out_cands):
            return []
        chosen = []
        with open(out_cands, "r") as f:
            for line in f:
                line = line.strip()
                if line:
                    chosen.append(int(line))
        return chosen


def _normalize_status(h, st, used_topo):
    if st == highspy.HighsModelStatus.kOptimal:
        base = "Optimal"
    elif st == highspy.HighsModelStatus.kTimeLimit:
        base = "Timeout"
    else:
        base = h.modelStatusToString(st)
    return base + ("+TOPO" if used_topo else "")


def solve_instance(data, time_limit=8.0):
    """Original Stage-1 ILP solver (exact v2.0-lagrangian-stage1 behavior)."""
    t0 = time.perf_counter()
    nl = data["NL"]
    nr = data["NR"]
    edges_l = data["edgesL"]
    edges_r = data["edgesR"]
    cands = data["cands"]
    selects = data["selects"]

    num_c = len(cands)
    num_s = len(selects)
    if num_c == 0:
        return [], {
            "status": "EMPTY", "obj": 0.0, "lp_ub": 0.0,
            "cuts": 0, "used_topo": False, "ms": 0.0, "num_c": 0, "num_s": 0
        }

    pair_to_cands = collections.defaultdict(list)
    u_to_cands = collections.defaultdict(list)
    v_to_cands = collections.defaultdict(list)
    for idx, c in enumerate(cands):
        u, v = c["u"], c["v"]
        pair_to_cands[(u, v)].append(idx)
        u_to_cands[u].append(idx)
        v_to_cands[v].append(idx)

    total_vars = num_c + num_s
    inf = highspy.kHighsInf

    def build_model(is_mip=True):
        h = highspy.Highs()
        h.silent()
        h.setOptionValue("time_limit", float(time_limit))
        h.setOptionValue("mip_rel_gap", 1e-6)
        h.setOptionValue("mip_abs_gap", 1e-6)
        h.setOptionValue("threads", 1)
        h.changeObjectiveSense(highspy.ObjSense.kMaximize)

        costs = [float(c["b"]) for c in cands] + [-float(s["sigma"]) for s in selects]
        lowers = [0.0] * total_vars
        uppers = [1.0] * total_vars
        h.addVars(total_vars, lowers, uppers)
        for i, coeff in enumerate(costs):
            h.changeColCost(i, coeff)
        if is_mip:
            for i in range(total_vars):
                h.changeColIntegrality(i, highspy.HighsVarType.kInteger)

        for u, idxs in u_to_cands.items():
            if len(idxs) > 1:
                h.addRow(-inf, 1.0, len(idxs), idxs, [1.0] * len(idxs))
        for v, idxs in v_to_cands.items():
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

        return h

    exit_const = sum(float(s["sigma"]) for s in selects if s.get("is_exit", False))

    h_lp = build_model(is_mip=False)
    h_lp.run()
    lp_ub = h_lp.getObjectiveValue() + exit_const

    def build_model_with_topo():
        h_t = build_model(is_mip=True)
        m_big = float(nl + nr)
        t_l_base = total_vars
        t_r_base = total_vars + nl
        h_t.addVars(nl + nr, [0.0] * (nl + nr), [m_big] * (nl + nr))
        for u1, u2 in edges_l:
            h_t.addRow(-inf, -1.0, 2, [t_l_base + u1, t_l_base + u2], [1.0, -1.0])
        for v1, v2 in edges_r:
            h_t.addRow(-inf, -1.0, 2, [t_r_base + v1, t_r_base + v2], [1.0, -1.0])
        for (u, v), p_idxs in pair_to_cands.items():
            cols1 = [t_l_base + u, t_r_base + v] + p_idxs
            vals1 = [1.0, -1.0] + [m_big] * len(p_idxs)
            h_t.addRow(-inf, m_big, len(cols1), cols1, vals1)
            cols2 = [t_r_base + v, t_l_base + u] + p_idxs
            vals2 = [1.0, -1.0] + [m_big] * len(p_idxs)
            h_t.addRow(-inf, m_big, len(cols2), cols2, vals2)
        return h_t

    h = build_model(is_mip=True)
    cuts = 0
    used_topo = False
    matched_pairs = []
    chosen_cands = []
    status_str = "UNKNOWN"
    best_obj = 0.0
    mip_dual = lp_ub

    for _ in range(32):
        h.run()
        st = h.getModelStatus()
        status_str = _normalize_status(h, st, used_topo)
        info = h.getInfo()
        sol = h.getSolution().col_value
        if not sol or len(sol) < total_vars:
            matched_pairs = []
            chosen_cands = []
            best_obj = 0.0
            break

        matched_pairs = []
        chosen_cands = []
        seen_pairs = set()
        for idx, c in enumerate(cands):
            if sol[idx] > 0.5:
                pk = (c["u"], c["v"])
                if pk not in seen_pairs:
                    seen_pairs.add(pk)
                    matched_pairs.append(pk)
                    chosen_cands.append(idx)

        best_obj = h.getObjectiveValue() + exit_const
        mip_dual = info.mip_dual_bound + exit_const if hasattr(info, "mip_dual_bound") else lp_ub

        cyc_pairs = find_minimal_cycle_pairs(nl, nr, edges_l, edges_r, matched_pairs)
        if not cyc_pairs:
            break

        cuts += 1
        if cuts >= 3 and not used_topo and (nl + nr) <= 120:
            h = build_model_with_topo()
            used_topo = True
            continue

        cols = []
        for a, b in cyc_pairs:
            cols.extend(pair_to_cands[(a, b)])
        h.addRow(-inf, float(len(cyc_pairs) - 1), len(cols), cols, [1.0] * len(cols))

    while True:
        cyc_pairs = find_minimal_cycle_pairs(nl, nr, edges_l, edges_r, matched_pairs)
        if not cyc_pairs:
            break
        pair_best_b = {
            pk: max(cands[i]["b"] for i in pair_to_cands[pk]) for pk in cyc_pairs
        }
        drop = min(cyc_pairs, key=lambda pk: pair_best_b[pk])
        matched_pairs = [p for p in matched_pairs if p != drop]
        chosen_cands = [i for i in chosen_cands if (cands[i]["u"], cands[i]["v"]) != drop]
        status_str += "+CYC_REPAIR"

    ms = (time.perf_counter() - t0) * 1000.0
    stats = {
        "fn": data.get("fn", ""),
        "L": data.get("L", ""),
        "R": data.get("R", ""),
        "NL": nl, "NR": nr,
        "num_c": num_c, "num_s": num_s,
        "status": status_str,
        "obj": round(best_obj, 8),
        "lp_ub": round(lp_ub, 8),
        "mip_dual": round(mip_dual, 8),
        "cuts": cuts,
        "used_topo": used_topo,
        "matched": len(matched_pairs),
        "chosen_cands": chosen_cands,
        "ms": round(ms, 2),
    }
    return matched_pairs, stats


def compute_seg_kinds(nl, nr, g_l, g_r, h_l, h_r, H_val):
    """Classify each branch layer k = 0..H-1 as '1way-L', '1way-R', '2way', or 'empty'."""
    kinds = []
    for k in range(H_val):
        has_l = any(g_l[u] == 1 and h_l[u] == k for u in range(nl))
        has_r = any(g_r[v] == 1 and h_r[v] == k for v in range(nr))
        if has_l and has_r:
            kinds.append("2way")
        elif has_l:
            kinds.append("1way-L")
        elif has_r:
            kinds.append("1way-R")
        else:
            kinds.append("empty")
    return kinds


def compute_exact_accel_bounds(data, u_to_cands, v_to_cands, kappa1, kappa2):
    """
    Compute exact, zero-heuristic lower bounds (A2) and forced guard masks (A3):
      - A3: nonSpec nodes with zero candidates are forced g=1, propagated forward
            along edgesL/edgesR ONLY to successors that also have zero candidates.
      - A2: forced_L / forced_R -> strict H_min in {0, 1} and strict 2-way C_min.
    """
    nl, nr = data["NL"], data["NR"]
    non_spec_l = data.get("nonSpecL", [0] * nl)
    non_spec_r = data.get("nonSpecR", [0] * nr)
    edges_l = data["edgesL"]
    edges_r = data["edgesR"]

    fixed_g_l = [bool(non_spec_l[u] and not u_to_cands.get(u)) for u in range(nl)]
    fixed_g_r = [bool(non_spec_r[v] and not v_to_cands.get(v)) for v in range(nr)]
    forced_l = any(fixed_g_l)
    forced_r = any(fixed_g_r)

    changed = True
    while changed:
        changed = False
        for a, w in edges_l:
            if fixed_g_l[a] and not u_to_cands.get(w) and not fixed_g_l[w]:
                fixed_g_l[w] = True
                changed = True
        for a, w in edges_r:
            if fixed_g_r[a] and not v_to_cands.get(w) and not fixed_g_r[w]:
                fixed_g_r[w] = True
                changed = True

    h_min = 1 if (forced_l or forced_r) else 0
    if not forced_l and not forced_r:
        c_min_2way = 0.0
    elif forced_l and forced_r:
        c_min_2way = min(kappa2, 2.0 * kappa1)
    else:
        c_min_2way = kappa1

    return {
        "fixed_g_l": fixed_g_l,
        "fixed_g_r": fixed_g_r,
        "forced_l": forced_l,
        "forced_r": forced_r,
        "h_min": h_min,
        "c_min_2way": c_min_2way,
        "num_fixed_g": sum(fixed_g_l) + sum(fixed_g_r),
    }


def _make_plan_and_stats_from_derived(
    data, derived, status_str, t0, lp_ub, mip_dual, cuts, used_topo,
    ws_obj, ws_h, ws_source, is_2way=False, extra_stats=None
):
    nl, nr = data["NL"], data["NR"]
    cands, selects = data["cands"], data["selects"]
    chosen = derived["chosen_cands"]
    pairs_with_o = [
        {"u": cands[i]["u"], "v": cands[i]["v"], "o": cands[i]["o"], "idx": i}
        for i in chosen
    ]
    seg_kinds = compute_seg_kinds(
        nl, nr, derived["gL"], derived["gR"], derived["hL"], derived["hR"], derived["H"]
    )
    ms = (time.perf_counter() - t0) * 1000.0
    obj_val = derived["obj_full_2way"] if is_2way else derived["obj_full"]
    obj_true = (
        derived["obj_stage1"]
        - (
            float(data.get("costSplit1Way", 4.0)) * derived["n_1way"]
            + float(data.get("costSplit2Way", 7.0)) * derived["n_2way"]
            if is_2way
            else float(data.get("costSplit1Way", 4.0)) * derived["H"]
        )
        + (float(data.get("costSplit2Way", 7.0)) if data.get("isCanonicalDiamond", True) else 0.0)
    )
    plan = {
        "fn": data.get("fn", ""),
        "L": data.get("L", ""),
        "R": data.get("R", ""),
        "NL": nl,
        "NR": nr,
        "chosen_cands": list(chosen),
        "pairs": pairs_with_o,
        "y": list(derived["y"]),
        "ys": [s for s, val in enumerate(derived["y"]) if val],
        "gL": list(derived["gL"]),
        "gR": list(derived["gR"]),
        "g_L": list(derived["gL"]),
        "g_R": list(derived["gR"]),
        "hL": list(derived["hL"]),
        "hR": list(derived["hR"]),
        "h_L": list(derived["hL"]),
        "h_R": list(derived["hR"]),
        "H": derived["H"],
        "n_1way": derived["n_1way"],
        "n_2way": derived["n_2way"],
        "seg_kinds": seg_kinds,
        "status": status_str,
        "obj_full": round(obj_val, 8),
        "obj_true": round(obj_true, 8),
    }
    if is_2way:
        plan["obj_full_2way"] = round(obj_val, 8)
    stats = {
        "fn": data.get("fn", ""),
        "L": data.get("L", ""),
        "R": data.get("R", ""),
        "NL": nl,
        "NR": nr,
        "num_c": len(cands),
        "num_s": len(selects),
        "status": status_str,
        "obj_full": round(obj_val, 8),
        "obj_true": round(obj_true, 8),
        "H": derived["H"],
        "n_1way": derived["n_1way"],
        "n_2way": derived["n_2way"],
        "seg_kinds": seg_kinds,
        "lp_ub": round(lp_ub, 8),
        "mip_dual": round(mip_dual, 8),
        "cuts": cuts,
        "used_topo": used_topo,
        "matched": len(chosen),
        "ws_obj": round(ws_obj, 8) if ws_obj is not None else None,
        "ws_H": ws_h,
        "ws_source": ws_source,
        "ms": round(ms, 2),
    }
    if is_2way:
        stats["obj_full_2way"] = round(obj_val, 8)
        stats["ws_obj_2way"] = round(ws_obj, 8) if ws_obj is not None else None
    if extra_stats:
        stats.update(extra_stats)
    return plan, stats


def solve_instance_with_guard(
    data,
    time_limit=60.0,
    warm_start_cands=None,
    kappa=None,
    kappa0=None,
    hmax=None,
    eps_g=0.0,
    old_ref=None,
    use_accel=True,
):
    """
    Full ILP solver (--with-guard): matching x_m + select y_s + guard g_w +
    layer h_w in 0..HMAX + branch segment count H in 0..HMAX.
    Returns (plan_dict, stats_dict).
    """
    t0 = time.perf_counter()
    nl = data["NL"]
    nr = data["NR"]
    edges_l = data["edgesL"]
    edges_r = data["edgesR"]
    cands = data["cands"]
    selects = data["selects"]
    non_spec_l = data.get("nonSpecL", [0] * nl)
    non_spec_r = data.get("nonSpecR", [0] * nr)

    if hmax is None:
        hmax = int(data.get("maxBranchSplits", 16))
    if kappa is None:
        kappa = float(data.get("costSplit1Way", 4.0))
    if kappa0 is None:
        is_canon = bool(data.get("isCanonicalDiamond", True))
        kappa0 = float(data.get("costSplit2Way", 7.0)) if is_canon else 0.0

    num_c = len(cands)
    num_s = len(selects)
    exit_const = sum(float(s["sigma"]) for s in selects if s.get("is_exit", False))
    obj_offset = exit_const + kappa0

    # Handle empty candidate set analytically
    if num_c == 0:
        sol0 = derive_full_solution(data, [], kappa=kappa, kappa0=kappa0, hmax=hmax, eps_g=eps_g)
        return _make_plan_and_stats_from_derived(
            data, sol0, "EMPTY", t0, sol0["obj_full"], sol0["obj_full"],
            0, False, sol0["obj_full"], sol0["H"], "empty", is_2way=False,
            extra_stats={"a1_active": False, "a1_skip_reason": "empty", "num_fixed_g": 0},
        )

    pair_to_cands = collections.defaultdict(list)
    u_to_cands = collections.defaultdict(list)
    v_to_cands = collections.defaultdict(list)
    for idx, c in enumerate(cands):
        u, v = c["u"], c["v"]
        pair_to_cands[(u, v)].append(idx)
        u_to_cands[u].append(idx)
        v_to_cands[v].append(idx)

    # Exact A2 lower bounds & A3 forced guards
    kappa2_val = float(data.get("costSplit2Way", 7.0))
    accel = compute_exact_accel_bounds(data, u_to_cands, v_to_cands, kappa, kappa2_val)
    fixed_g_l = accel["fixed_g_l"] if use_accel else [False] * nl
    fixed_g_r = accel["fixed_g_r"] if use_accel else [False] * nr

    # Evaluate old ILP reference if provided and strictly Optimal (no Timeout, no CYC_REPAIR)
    old_eval = None
    a1_skip_reason = "accel_disabled" if not use_accel else "no_old_ref"
    if use_accel and old_ref is not None:
        st_old = old_ref.get("status", "")
        if st_old in ("Optimal", "Optimal+TOPO", "EMPTY"):
            oe = derive_full_solution(
                data, old_ref.get("chosen_cands", []),
                kappa=kappa, kappa2=kappa2_val, kappa0=kappa0, hmax=hmax, eps_g=eps_g
            )
            if oe is not None and oe["feasible_hmax"]:
                ok_o, _ = verify_full_solution(data, oe, hmax=hmax)
                if ok_o:
                    old_eval = oe
                    a1_skip_reason = ""
                else:
                    a1_skip_reason = "old_infeasible"
            else:
                a1_skip_reason = "old_exceeds_hmax"
        else:
            a1_skip_reason = f"old_status={st_old}"

    # A2: Exact segment lower bound check -> Optimal(bound) without invoking HiGHS!
    if use_accel and old_eval is not None and old_eval["H"] <= accel["h_min"]:
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(bound)", t0, old_eval["obj_full"], old_eval["obj_full"],
            0, False, old_eval["obj_full"], old_eval["H"], "old_ilp", is_2way=False,
            extra_stats={
                "a1_active": False, "a1_skip_reason": "closed_by_a2",
                "h_min": accel["h_min"], "h_cap": old_eval["H"],
                "num_fixed_g": accel["num_fixed_g"],
            },
        )

    # A1: Cutoff H <= H_old - 1 (exact, since any solution with H >= H_old has B <= B* and C >= C_old)
    a1_active = bool(use_accel and old_eval is not None and old_eval["H"] > accel["h_min"])
    h_cap = min(hmax, old_eval["H"] - 1) if a1_active else hmax

    # Variable index layout:
    g_l_base = num_c + num_s
    g_r_base = g_l_base + nl
    h_l_base = g_r_base + nr
    h_r_base = h_l_base + nl
    h_var = h_r_base + nr
    total_vars = h_var + 1
    inf = highspy.kHighsInf

    # Build best feasible warm start overall (ws_overall) AND best feasible for HiGHS subproblem (ws_sub)
    ws_overall = old_eval
    ws_source = "old_ilp" if old_eval is not None else "none"
    ws_sub = None
    ws_pool = []
    if warm_start_cands is not None:
        if isinstance(warm_start_cands, dict):
            ws_pool = list(warm_start_cands.items())
        else:
            ws_pool = [("lag", warm_start_cands)]
    for src_name, cand_list in ws_pool:
        if cand_list is None:
            continue
        ws_try = derive_full_solution(
            data, cand_list, kappa=kappa, kappa2=kappa2_val, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        if ws_try is not None and ws_try["feasible_hmax"]:
            ok, _ = verify_full_solution(data, ws_try, hmax=hmax)
            if ok:
                if ws_overall is None or ws_try["obj_full"] > ws_overall["obj_full"] + 1e-9:
                    ws_overall = ws_try
                    ws_source = src_name
                if ws_try["H"] <= h_cap and max(ws_try["hL"] + ws_try["hR"] + [0]) <= h_cap:
                    if ws_sub is None or ws_try["obj_full"] > ws_sub["obj_full"] + 1e-9:
                        ws_sub = ws_try
    if ws_overall is None:
        ws_empty = derive_full_solution(
            data, [], kappa=kappa, kappa2=kappa2_val, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        if ws_empty is not None and ws_empty["feasible_hmax"]:
            ws_overall = ws_empty
            ws_source = "empty"
            if ws_empty["H"] <= h_cap:
                ws_sub = ws_empty
    ws = ws_overall

    def build_model(is_mip=True, remaining_tl=None):
        h = highspy.Highs()
        h.silent()
        tl_use = float(time_limit if remaining_tl is None else max(0.1, remaining_tl))
        h.setOptionValue("time_limit", tl_use)
        h.setOptionValue("mip_rel_gap", 1e-6)
        h.setOptionValue("mip_abs_gap", 1e-6)
        h.setOptionValue("threads", 1)
        h.changeObjectiveSense(highspy.ObjSense.kMaximize)

        lowers = [0.0] * total_vars
        uppers = (
            [1.0] * (num_c + num_s)
            + ([0.0] * (nl + nr) if h_cap == 0 else [1.0] * (nl + nr))
            + [float(h_cap)] * (nl + nr + 1)
        )
        # A3: Pre-fix g_w = 1 for zero-candidate nonSpec nodes & their zero-candidate descendants
        for u in range(nl):
            if fixed_g_l[u]:
                lowers[g_l_base + u] = 1.0
        for v in range(nr):
            if fixed_g_r[v]:
                lowers[g_r_base + v] = 1.0

        costs = (
            [float(c["b"]) for c in cands]
            + [-float(s["sigma"]) for s in selects]
            + [-float(eps_g)] * (nl + nr)
            + [0.0] * (nl + nr)
            + [-float(kappa)]
        )
        h.addVars(total_vars, lowers, uppers)
        for i, coeff in enumerate(costs):
            if coeff != 0.0:
                h.changeColCost(i, coeff)
        if is_mip:
            for i in range(total_vars):
                h.changeColIntegrality(i, highspy.HighsVarType.kInteger)

        # (C1) One-to-one matching
        for u, idxs in u_to_cands.items():
            if len(idxs) > 1:
                h.addRow(-inf, 1.0, len(idxs), idxs, [1.0] * len(idxs))
        for v, idxs in v_to_cands.items():
            if len(idxs) > 1:
                h.addRow(-inf, 1.0, len(idxs), idxs, [1.0] * len(idxs))

        # (C3) Clique-Aggregated Select coverage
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

        # (Exit) Exit PHI coverage: X_{a,b} + y_s >= 1
        for s_idx, s in enumerate(selects):
            if s.get("is_exit", False):
                y_var = num_c + s_idx
                prod = s["prod"]
                p_idxs = pair_to_cands.get((prod[0], prod[1]), []) if prod else []
                cols = p_idxs + [y_var]
                vals = [1.0] * len(cols)
                h.addRow(1.0, inf, len(cols), cols, vals)

        # (G1) NonSpec w: g_w + mu_w >= 1
        # (G3) All w:     g_w + mu_w <= 1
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

        # (G2) Edge a->w: g_w - g_a + mu_w >= 0
        # When h_cap == 0, g_w == 0 and h_w == 0 for all w, so L1-L4 are vacuous.
        m_h = float(h_cap)
        for a, b in edges_l:
            b_idxs = u_to_cands.get(b, [])
            g2_cols = [g_l_base + b, g_l_base + a] + b_idxs
            g2_vals = [1.0, -1.0] + [1.0] * len(b_idxs)
            h.addRow(0.0, inf, len(g2_cols), g2_cols, g2_vals)
            if h_cap >= 1:
                h.addRow(0.0, inf, 2, [h_l_base + b, h_l_base + a], [1.0, -1.0])
                h.addRow(
                    1.0 - m_h, inf, 4,
                    [h_l_base + b, h_l_base + a, g_l_base + a, g_l_base + b],
                    [1.0, -1.0, -m_h, m_h],
                )
        for a, b in edges_r:
            b_idxs = v_to_cands.get(b, [])
            g2_cols = [g_r_base + b, g_r_base + a] + b_idxs
            g2_vals = [1.0, -1.0] + [1.0] * len(b_idxs)
            h.addRow(0.0, inf, len(g2_cols), g2_cols, g2_vals)
            if h_cap >= 1:
                h.addRow(0.0, inf, 2, [h_r_base + b, h_r_base + a], [1.0, -1.0])
                h.addRow(
                    1.0 - m_h, inf, 4,
                    [h_r_base + b, h_r_base + a, g_r_base + a, g_r_base + b],
                    [1.0, -1.0, -m_h, m_h],
                )

        if h_cap >= 1:
            # (L2) Merged pair (u,v): |h_u - h_v| <= h_cap * (1 - X_uv)
            for (u, v), p_idxs in pair_to_cands.items():
                cols1 = [h_l_base + u, h_r_base + v] + p_idxs
                vals1 = [1.0, -1.0] + [m_h] * len(p_idxs)
                h.addRow(-inf, m_h, len(cols1), cols1, vals1)
                cols2 = [h_r_base + v, h_l_base + u] + p_idxs
                vals2 = [1.0, -1.0] + [m_h] * len(p_idxs)
                h.addRow(-inf, m_h, len(cols2), cols2, vals2)

            # (L4) All w: H - h_w - (h_cap + 1) * g_w >= -h_cap
            m_h1 = float(h_cap + 1)
            for u in range(nl):
                h.addRow(-m_h, inf, 3, [h_var, h_l_base + u, g_l_base + u], [1.0, -1.0, -m_h1])
            for v in range(nr):
                h.addRow(-m_h, inf, 3, [h_var, h_r_base + v, g_r_base + v], [1.0, -1.0, -m_h1])

        return h

    def build_model_with_topo(remaining_tl=None):
        h_t = build_model(is_mip=True, remaining_tl=remaining_tl)
        m_big = float(nl + nr)
        t_l_base = total_vars
        t_r_base = total_vars + nl
        h_t.addVars(nl + nr, [0.0] * (nl + nr), [m_big] * (nl + nr))
        for u1, u2 in edges_l:
            h_t.addRow(-inf, -1.0, 2, [t_l_base + u1, t_l_base + u2], [1.0, -1.0])
        for v1, v2 in edges_r:
            h_t.addRow(-inf, -1.0, 2, [t_r_base + v1, t_r_base + v2], [1.0, -1.0])
        for (u, v), p_idxs in pair_to_cands.items():
            cols1 = [t_l_base + u, t_r_base + v] + p_idxs
            vals1 = [1.0, -1.0] + [m_big] * len(p_idxs)
            h_t.addRow(-inf, m_big, len(cols1), cols1, vals1)
            cols2 = [t_r_base + v, t_l_base + u] + p_idxs
            vals2 = [1.0, -1.0] + [m_big] * len(p_idxs)
            h_t.addRow(-inf, m_big, len(cols2), cols2, vals2)
        return h_t

    def apply_warm_start(h_mod, with_topo=False):
        if ws_sub is None:
            return
        sol_obj = highspy.HighsSolution()
        sol_obj.col_value = ws_sub["col_guard_topo"] if with_topo else ws_sub["col_guard"]
        h_mod.setSolution(sol_obj)

    def _obj_true_of(ch_cands, y_v, H_v):
        return (
            sum(float(cands[i]["b"]) for i in ch_cands)
            - sum(float(selects[s]["sigma"]) * y_v[s] for s in range(num_s))
            + exit_const
            - kappa * H_v
            + kappa0
        )

    old_obj_true = (
        _obj_true_of(old_eval["chosen_cands"], old_eval["y"], old_eval["H"])
        if old_eval is not None
        else None
    )

    # 1. Root LP relaxation bound (if LP itself is infeasible under A1, old_eval is immediately proved Optimal(cutoff)!)
    h_lp = build_model(is_mip=False)
    h_lp.run()
    lp_st = h_lp.getModelStatus()
    if a1_active and lp_st == highspy.HighsModelStatus.kInfeasible:
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(cutoff)", t0, old_eval["obj_full"], old_eval["obj_full"],
            0, False, old_eval["obj_full"], old_eval["H"], "old_ilp", is_2way=False,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "cutoff_by": "lp_infeasible",
                "h_min": accel["h_min"], "h_cap": h_cap, "num_fixed_g": accel["num_fixed_g"],
            },
        )
    lp_ub = h_lp.getObjectiveValue() + obj_offset
    if a1_active and lp_st == highspy.HighsModelStatus.kOptimal and lp_ub <= old_eval["obj_full"] + 1e-7:
        # Even the LP relaxation of H <= H_old - 1 cannot beat old_eval!
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(cutoff)", t0, lp_ub, lp_ub,
            0, False, old_eval["obj_full"], old_eval["H"], "old_ilp", is_2way=False,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "cutoff_by": "lp_bound",
                "h_min": accel["h_min"], "h_cap": h_cap, "num_fixed_g": accel["num_fixed_g"],
            },
        )

    # 2. Full MILP with lazy cycle cuts (auto-upgrading to +TOPO at cuts >= 3 if NL+NR <= 120)
    h = build_model(is_mip=True)
    apply_warm_start(h, with_topo=False)

    cuts = 0
    used_topo = False
    chosen_cands = []
    sol_vec = None
    status_str = "UNKNOWN"
    best_obj = ws["obj_full"] if ws is not None else 0.0
    mip_dual = lp_ub
    raw_status = None
    sub_infeasible = False

    for _ in range(32):
        elapsed = time.perf_counter() - t0
        rem = float(time_limit) - elapsed
        if rem <= 0.05 and cuts > 0:
            status_str = "Timeout" + ("+TOPO" if used_topo else "")
            break
        h.setOptionValue("time_limit", max(0.1, rem))
        h.run()
        raw_status = h.getModelStatus()
        if raw_status == highspy.HighsModelStatus.kInfeasible:
            sub_infeasible = True
            status_str = "Infeasible"
            sol_vec = None
            break
        status_str = _normalize_status(h, raw_status, used_topo)
        info = h.getInfo()
        sol_vec = h.getSolution().col_value
        if not sol_vec or len(sol_vec) < total_vars:
            if ws is not None:
                chosen_cands = list(ws["chosen_cands"])
                sol_vec = ws["col_guard"]
                best_obj = ws["obj_full"]
                status_str += "+WS_FALLBACK"
            else:
                chosen_cands = []
                sol_vec = None
                best_obj = 0.0
            break

        chosen_cands = [idx for idx in range(num_c) if sol_vec[idx] > 0.5]
        matched_pairs = [(cands[i]["u"], cands[i]["v"]) for i in chosen_cands]
        best_obj = h.getObjectiveValue() + obj_offset
        if hasattr(info, "mip_dual_bound") and info.mip_dual_bound < 1e20:
            mip_dual = info.mip_dual_bound + obj_offset
        else:
            mip_dual = lp_ub

        cyc_pairs = find_minimal_cycle_pairs(nl, nr, edges_l, edges_r, matched_pairs)
        if not cyc_pairs:
            break

        if raw_status == highspy.HighsModelStatus.kTimeLimit:
            break

        cuts += 1
        if cuts >= 3 and not used_topo and (nl + nr) <= 120:
            rem2 = max(0.1, float(time_limit) - (time.perf_counter() - t0))
            h = build_model_with_topo(remaining_tl=rem2)
            apply_warm_start(h, with_topo=True)
            used_topo = True
            continue

        cols = []
        for a, b in cyc_pairs:
            cols.extend(pair_to_cands[(a, b)])
        h.addRow(-inf, float(len(cyc_pairs) - 1), len(cols), cols, [1.0] * len(cols))

    # Handle A1 cutoff infeasibility immediately -> Optimal(cutoff)
    if a1_active and sub_infeasible:
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(cutoff)", t0, lp_ub, old_eval["obj_full"],
            cuts, used_topo, old_eval["obj_full"], old_eval["H"], "old_ilp", is_2way=False,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "cutoff_by": "mip_infeasible",
                "h_min": accel["h_min"], "h_cap": h_cap, "num_fixed_g": accel["num_fixed_g"],
            },
        )

    # Guarantee acyclic output even if HiGHS hit time_limit before resolving a cut
    repaired = False
    while True:
        matched_pairs = [(cands[i]["u"], cands[i]["v"]) for i in chosen_cands]
        cyc_pairs = find_minimal_cycle_pairs(nl, nr, edges_l, edges_r, matched_pairs)
        if not cyc_pairs:
            break
        pair_best_b = {
            pk: max(cands[i]["b"] for i in pair_to_cands[pk]) for pk in cyc_pairs
        }
        drop = min(cyc_pairs, key=lambda pk: pair_best_b[pk])
        chosen_cands = [i for i in chosen_cands if (cands[i]["u"], cands[i]["v"]) != drop]
        repaired = True

    if repaired:
        status_str += "+CYC_REPAIR"
        derived = derive_full_solution(
            data, chosen_cands, kappa=kappa, kappa2=kappa2_val, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        if derived is None or not derived["feasible_hmax"]:
            derived = ws if ws is not None else derive_full_solution(
                data, [], kappa=kappa, kappa2=kappa2_val, kappa0=kappa0, hmax=hmax, eps_g=eps_g
            )
            chosen_cands = list(derived["chosen_cands"])
            status_str += "+WS_FALLBACK"
        y_vec = derived["y"]
        g_l, g_r = derived["gL"], derived["gR"]
        h_l, h_r = derived["hL"], derived["hR"]
        H_val = derived["H"]
        best_obj = derived["obj_full"]
    elif sol_vec is not None and len(sol_vec) >= total_vars:
        # Post-derive minimal g (G1/G2 fixed point) from x, then recompute exact h and H
        derived = derive_full_solution(
            data, chosen_cands, kappa=kappa, kappa2=kappa2_val, kappa0=kappa0, hmax=hmax, eps_g=0.0
        )
        y_vec = derived["y"]
        g_l, g_r = derived["gL"], derived["gR"]
        h_l, h_r = derived["hL"], derived["hR"]
        H_val = derived["H"]
        best_obj = derived["obj_full"]
    else:
        derived = derive_full_solution(
            data, [], kappa=kappa, kappa2=kappa2_val, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        chosen_cands = []
        y_vec = derived["y"]
        g_l, g_r = derived["gL"], derived["gR"]
        h_l, h_r = derived["hL"], derived["hR"]
        H_val = derived["H"]
        best_obj = derived["obj_full"]

    # Under A1, if MIP solved to Optimal (no Timeout, no CYC_REPAIR) and <= old_eval,
    # then old_eval is proved globally optimal -> Optimal(cutoff)!
    cur_obj_true = _obj_true_of(chosen_cands, y_vec, H_val)
    if (
        a1_active
        and status_str in ("Optimal", "Optimal+TOPO")
        and cur_obj_true <= old_obj_true + 1e-7
    ):
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(cutoff)", t0, lp_ub, mip_dual,
            cuts, used_topo, old_eval["obj_full"], old_eval["H"], "old_ilp", is_2way=False,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "cutoff_by": "mip_dominated",
                "h_min": accel["h_min"], "h_cap": h_cap, "num_fixed_g": accel["num_fixed_g"],
            },
        )

    # Hard invariant: returned solution must NEVER be worse than the best known warm start!
    if ws is not None and best_obj < ws["obj_full"] - 1e-7:
        chosen_cands = list(ws["chosen_cands"])
        y_vec = list(ws["y"])
        g_l, g_r = list(ws["gL"]), list(ws["gR"])
        h_l, h_r = list(ws["hL"]), list(ws["hR"])
        H_val = ws["H"]
        best_obj = ws["obj_full"]
        cur_obj_true = _obj_true_of(chosen_cands, y_vec, H_val)
        if "+WS_KEPT" not in status_str:
            status_str += "+WS_KEPT"

    # Flag warm-start non-improvement honestly on timeout
    if "Timeout" in status_str and ws is not None:
        if (
            best_obj <= ws["obj_full"] + 1e-6
            and "+WS_FALLBACK" not in status_str
            and "+WS_KEPT" not in status_str
        ):
            status_str += "+WS_NO_IMPROVE"

    # Independent verification of every constraint on the returned solution
    check_sol = {
        "x": [1 if i in set(chosen_cands) else 0 for i in range(num_c)],
        "y": y_vec, "gL": g_l, "gR": g_r, "hL": h_l, "hR": h_r, "H": H_val,
    }
    ok, reason = verify_full_solution(data, check_sol, hmax=hmax)
    if not ok:
        raise RuntimeError(f"Full ILP constraint violation ({reason}) on {data.get('fn')}:{data.get('L')}")

    seg_kinds = compute_seg_kinds(nl, nr, g_l, g_r, h_l, h_r, H_val)
    n_2way = sum(1 for k in seg_kinds if k == "2way")
    n_1way = sum(1 for k in seg_kinds if k in ("1way-L", "1way-R"))
    ms = (time.perf_counter() - t0) * 1000.0
    pairs_with_o = [
        {"u": cands[i]["u"], "v": cands[i]["v"], "o": cands[i]["o"], "idx": i}
        for i in chosen_cands
    ]
    plan = {
        "fn": data.get("fn", ""),
        "L": data.get("L", ""),
        "R": data.get("R", ""),
        "NL": nl,
        "NR": nr,
        "chosen_cands": chosen_cands,
        "pairs": pairs_with_o,
        "y": y_vec,
        "ys": [s for s, val in enumerate(y_vec) if val],
        "gL": g_l, "gR": g_r, "g_L": g_l, "g_R": g_r,
        "hL": h_l, "hR": h_r, "h_L": h_l, "h_R": h_r,
        "H": H_val,
        "n_1way": n_1way,
        "n_2way": n_2way,
        "seg_kinds": seg_kinds,
        "status": status_str,
        "obj_full": round(best_obj, 8),
        "obj_true": round(cur_obj_true, 8),
    }
    stats = {
        "fn": data.get("fn", ""),
        "L": data.get("L", ""),
        "R": data.get("R", ""),
        "NL": nl,
        "NR": nr,
        "num_c": num_c,
        "num_s": num_s,
        "status": status_str,
        "obj_full": round(best_obj, 8),
        "obj_true": round(cur_obj_true, 8),
        "H": H_val,
        "n_1way": n_1way,
        "n_2way": n_2way,
        "seg_kinds": seg_kinds,
        "lp_ub": round(lp_ub, 8),
        "mip_dual": round(mip_dual, 8),
        "cuts": cuts,
        "used_topo": used_topo,
        "matched": len(chosen_cands),
        "ws_obj": round(ws["obj_full"], 8) if ws is not None else None,
        "ws_H": ws["H"] if ws is not None else None,
        "ws_source": ws_source,
        "a1_active": a1_active,
        "a1_skip_reason": a1_skip_reason,
        "h_min": accel["h_min"],
        "h_cap": h_cap,
        "num_fixed_g": accel["num_fixed_g"],
        "ms": round(ms, 2),
    }
    return plan, stats


def solve_instance_with_guard_2way(
    data,
    time_limit=60.0,
    warm_start_cands=None,
    kappa1=None,
    kappa2=None,
    kappa0=None,
    hmax=None,
    eps_g=0.0,
    old_ref=None,
    use_accel=True,
):
    """
    Phase-2 Full ILP (Section 3.4): distinguishes 1-way (kappa1=4) vs 2-way (kappa2=7)
    guard segment costs using layer indicator variables lambda_{w,k} and per-layer
    side indicators aL_k, aR_k, b_k for k = 0..K-1.
    Single-layer cost = kappa1*(aL_k + aR_k) - (2*kappa1 - kappa2)*b_k.
    Supports exact A1 (split-cost cutoff <= C_old - delta & H <= floor((C_old-delta)/kappa1)),
    A2 (strict lower bound C_min -> Optimal(bound)), and A3 (zero-candidate forced g=1).
    """
    t0 = time.perf_counter()
    nl = data["NL"]
    nr = data["NR"]
    edges_l = data["edgesL"]
    edges_r = data["edgesR"]
    cands = data["cands"]
    selects = data["selects"]
    non_spec_l = data.get("nonSpecL", [0] * nl)
    non_spec_r = data.get("nonSpecR", [0] * nr)

    if hmax is None:
        hmax = int(data.get("maxBranchSplits", 16))
    if kappa1 is None:
        kappa1 = float(data.get("costSplit1Way", 4.0))
    if kappa2 is None:
        kappa2 = float(data.get("costSplit2Way", 7.0))
    if kappa0 is None:
        is_canon = bool(data.get("isCanonicalDiamond", True))
        kappa0 = kappa2 if is_canon else 0.0

    num_c = len(cands)
    num_s = len(selects)
    k_eff_full = min(hmax, sum(non_spec_l) + sum(non_spec_r))
    vars_1way = num_c + num_s + 2 * (nl + nr) + 1

    # If no nonSpec instructions exist (K=0) or no candidates, delegate to 1-way
    if k_eff_full == 0 or num_c == 0:
        plan, st = solve_instance_with_guard(
            data, time_limit=time_limit, warm_start_cands=warm_start_cands,
            kappa=kappa1, kappa0=kappa0, hmax=hmax, eps_g=eps_g,
            old_ref=old_ref, use_accel=use_accel,
        )
        d0 = derive_full_solution(
            data, plan["chosen_cands"], kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        plan["n_1way"] = d0["n_1way"]
        plan["n_2way"] = d0["n_2way"]
        plan["obj_full_2way"] = round(d0["obj_full_2way"], 8)
        st["n_1way"] = d0["n_1way"]
        st["n_2way"] = d0["n_2way"]
        st["obj_full_2way"] = round(d0["obj_full_2way"], 8)
        st["K_layers"] = k_eff_full
        st["vars_1way"] = vars_1way
        st["vars_2way"] = vars_1way
        return plan, st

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

    # Exact A2 lower bounds & A3 forced guards
    accel = compute_exact_accel_bounds(data, u_to_cands, v_to_cands, kappa1, kappa2)
    fixed_g_l = accel["fixed_g_l"] if use_accel else [False] * nl
    fixed_g_r = accel["fixed_g_r"] if use_accel else [False] * nr

    old_eval = None
    a1_skip_reason = "accel_disabled" if not use_accel else "no_old_ref"
    if use_accel and old_ref is not None:
        st_old = old_ref.get("status", "")
        if st_old in ("Optimal", "Optimal+TOPO", "EMPTY"):
            oe = derive_full_solution(
                data, old_ref.get("chosen_cands", []),
                kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=eps_g
            )
            if oe is not None and oe["feasible_hmax"]:
                ok_o, _ = verify_full_solution(data, oe, hmax=hmax)
                if ok_o:
                    old_eval = oe
                    a1_skip_reason = ""
                else:
                    a1_skip_reason = "old_infeasible"
            else:
                a1_skip_reason = "old_exceeds_hmax"
        else:
            a1_skip_reason = f"old_status={st_old}"

    # A2 (2-way): if C_old already equals strict C_min_2way, return Optimal(bound) immediately!
    c_old = (
        kappa1 * old_eval["n_1way"] + kappa2 * old_eval["n_2way"]
        if old_eval is not None
        else None
    )
    if use_accel and old_eval is not None and c_old <= accel["c_min_2way"] + 1e-9:
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(bound)", t0, old_eval["obj_full_2way"], old_eval["obj_full_2way"],
            0, False, old_eval["obj_full_2way"], old_eval["H"], "old_ilp", is_2way=True,
            extra_stats={
                "a1_active": False, "a1_skip_reason": "closed_by_a2",
                "c_min_2way": accel["c_min_2way"], "c_old": c_old,
                "K_layers": k_eff_full, "vars_1way": vars_1way, "vars_2way": vars_1way,
                "num_fixed_g": accel["num_fixed_g"],
            },
        )

    # A1 (2-way): split cost <= C_old - delta and H <= floor((C_old - delta) / kappa1)
    delta = 1e-6
    a1_active = bool(use_accel and old_eval is not None and c_old > accel["c_min_2way"] + 1e-9)
    c_cap = (c_old - delta) if a1_active else None
    h_cap = (
        min(k_eff_full, int(math.floor(c_cap / kappa1)))
        if a1_active
        else k_eff_full
    )
    k_eff = h_cap

    # Special exact case: h_cap == 0 under A1 (only H == 0 has split cost < C_old!)
    # Run branchless subproblem (g=0, h=0, H=0) via 1-way solver with h_cap=0!
    if a1_active and k_eff == 0:
        plan_bl, st_bl = solve_instance_with_guard(
            data, time_limit=time_limit, warm_start_cands=warm_start_cands,
            kappa=kappa1, kappa0=kappa0, hmax=hmax, eps_g=eps_g,
            old_ref={"status": "Optimal", "chosen_cands": old_eval["chosen_cands"]},
            use_accel=True,
        )
        # Note: in 1-way solver with H_old == 1, h_cap == 0 automatically!
        # Re-evaluate chosen solution under exact 2-way objective vs old_eval!
        d_bl = derive_full_solution(
            data, plan_bl["chosen_cands"], kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        bl_true = d_bl["obj_stage1"] - (kappa1 * d_bl["n_1way"] + kappa2 * d_bl["n_2way"]) + kappa0
        old_true = old_eval["obj_stage1"] - c_old + kappa0
        if st_bl["status"] in ("Optimal", "Optimal+TOPO") and bl_true > old_true + 1e-7:
            return _make_plan_and_stats_from_derived(
                data, d_bl, st_bl["status"], t0, st_bl["lp_ub"], st_bl["mip_dual"],
                st_bl["cuts"], st_bl["used_topo"], old_eval["obj_full_2way"], old_eval["H"], "old_ilp",
                is_2way=True,
                extra_stats={
                    "a1_active": True, "a1_skip_reason": "", "c_min_2way": accel["c_min_2way"],
                    "c_old": c_old, "K_layers": 0, "vars_1way": vars_1way, "vars_2way": vars_1way,
                    "num_fixed_g": accel["num_fixed_g"],
                },
            )
        st_final = "Optimal(cutoff)" if ("Timeout" not in st_bl["status"]) else st_bl["status"]
        return _make_plan_and_stats_from_derived(
            data, old_eval, st_final, t0, st_bl["lp_ub"], st_bl["mip_dual"],
            st_bl["cuts"], st_bl["used_topo"], old_eval["obj_full_2way"], old_eval["H"], "old_ilp",
            is_2way=True,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "c_min_2way": accel["c_min_2way"],
                "c_old": c_old, "K_layers": 0, "vars_1way": vars_1way, "vars_2way": vars_1way,
                "num_fixed_g": accel["num_fixed_g"],
            },
        )

    # Variable layout (with tightened k_eff = h_cap >= 1):
    g_l_base = num_c + num_s
    g_r_base = g_l_base + nl
    h_l_base = g_r_base + nr
    h_r_base = h_l_base + nl
    h_var = h_r_base + nr
    lam_l_base = vars_1way
    lam_r_base = lam_l_base + nl * k_eff
    al_base = lam_r_base + nr * k_eff
    ar_base = al_base + k_eff
    b_base = ar_base + k_eff
    total_vars = b_base + k_eff
    inf = highspy.kHighsInf

    def _build_col_2way(d_sol, with_topo=False):
        lam_l_f = []
        for u in range(nl):
            for k in range(k_eff):
                lam_l_f.append(1.0 if (d_sol["gL"][u] and d_sol["hL"][u] == k) else 0.0)
        lam_r_f = []
        for v in range(nr):
            for k in range(k_eff):
                lam_r_f.append(1.0 if (d_sol["gR"][v] and d_sol["hR"][v] == k) else 0.0)
        al_f = [1.0 if any(d_sol["gL"][u] and d_sol["hL"][u] == k for u in range(nl)) else 0.0 for k in range(k_eff)]
        ar_f = [1.0 if any(d_sol["gR"][v] and d_sol["hR"][v] == k for v in range(nr)) else 0.0 for k in range(k_eff)]
        bk_f = [1.0 if (al_f[k] > 0.5 and ar_f[k] > 0.5) else 0.0 for k in range(k_eff)]
        vec = d_sol["col_guard"] + lam_l_f + lam_r_f + al_f + ar_f + bk_f
        return (vec + d_sol["tL"] + d_sol["tR"]) if with_topo else vec

    # Build best feasible warm start overall (ws) AND subproblem-feasible warm start (ws_sub)
    ws = old_eval
    ws_source = "old_ilp" if old_eval is not None else "none"
    ws_sub = None
    ws_pool = []
    if warm_start_cands is not None:
        if isinstance(warm_start_cands, dict):
            ws_pool = list(warm_start_cands.items())
        else:
            ws_pool = [("init", warm_start_cands)]
    for src_name, cand_list in ws_pool:
        if cand_list is None:
            continue
        ws_try = derive_full_solution(
            data, cand_list, kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        if ws_try is not None and ws_try["feasible_hmax"]:
            ok, _ = verify_full_solution(data, ws_try, hmax=hmax)
            if ok:
                if ws is None or ws_try["obj_full_2way"] > ws["obj_full_2way"] + 1e-9:
                    ws = ws_try
                    ws_source = src_name
                c_try = kappa1 * ws_try["n_1way"] + kappa2 * ws_try["n_2way"]
                if (
                    ws_try["H"] <= k_eff
                    and max(ws_try["hL"] + ws_try["hR"] + [0]) <= k_eff
                    and (not a1_active or c_try <= c_cap + 1e-9)
                ):
                    if ws_sub is None or ws_try["obj_full_2way"] > ws_sub["obj_full_2way"] + 1e-9:
                        ws_sub = ws_try
    if ws is None:
        ws_empty = derive_full_solution(
            data, [], kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        if ws_empty is not None and ws_empty["feasible_hmax"]:
            ws = ws_empty
            ws_source = "empty"
            c_emp = kappa1 * ws_empty["n_1way"] + kappa2 * ws_empty["n_2way"]
            if ws_empty["H"] <= k_eff and (not a1_active or c_emp <= c_cap + 1e-9):
                ws_sub = ws_empty

    def build_model(is_mip=True, remaining_tl=None):
        h = highspy.Highs()
        h.silent()
        tl_use = float(time_limit if remaining_tl is None else max(0.1, remaining_tl))
        h.setOptionValue("time_limit", tl_use)
        h.setOptionValue("mip_rel_gap", 1e-6)
        h.setOptionValue("mip_abs_gap", 1e-6)
        h.setOptionValue("threads", 1)
        h.changeObjectiveSense(highspy.ObjSense.kMaximize)

        lowers = [0.0] * total_vars
        for u in range(nl):
            if fixed_g_l[u]:
                lowers[g_l_base + u] = 1.0
        for v in range(nr):
            if fixed_g_r[v]:
                lowers[g_r_base + v] = 1.0
        uppers = (
            [1.0] * (num_c + num_s + nl + nr)
            + [float(k_eff)] * (nl + nr + 1)
            + [1.0] * (total_vars - vars_1way)
        )
        costs = (
            [float(c["b"]) for c in cands]
            + [-float(s["sigma"]) for s in selects]
            + [-float(eps_g)] * (nl + nr)
            + [0.0] * (nl + nr + 1)
            + [0.0] * ((nl + nr) * k_eff)
            + [-float(kappa1)] * k_eff
            + [-float(kappa1)] * k_eff
            + [float(2.0 * kappa1 - kappa2)] * k_eff
        )
        h.addVars(total_vars, lowers, uppers)
        for i, coeff in enumerate(costs):
            if coeff != 0.0:
                h.changeColCost(i, coeff)
        if is_mip:
            for i in range(total_vars):
                h.changeColIntegrality(i, highspy.HighsVarType.kInteger)

        # (C1) One-to-one
        for u, idxs in u_to_cands.items():
            if len(idxs) > 1:
                h.addRow(-inf, 1.0, len(idxs), idxs, [1.0] * len(idxs))
        for v, idxs in v_to_cands.items():
            if len(idxs) > 1:
                h.addRow(-inf, 1.0, len(idxs), idxs, [1.0] * len(idxs))

        # (C3) Clique-Aggregated Select coverage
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

        # (Exit)
        for s_idx, s in enumerate(selects):
            if s.get("is_exit", False):
                y_var = num_c + s_idx
                prod = s["prod"]
                p_idxs = pair_to_cands.get((prod[0], prod[1]), []) if prod else []
                cols = p_idxs + [y_var]
                vals = [1.0] * len(cols)
                h.addRow(1.0, inf, len(cols), cols, vals)

        # (G1) & (G3)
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

        # (G2), (L1), (L3)
        m_h = float(k_eff)
        for a, b_idx in edges_l:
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
        for a, b_idx in edges_r:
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

        # (L2)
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

        # Section 3.4: lambda_{w,k} <-> (g_w, h_w) and aL_k, aR_k, b_k
        for u in range(nl):
            lams = [lam_l_base + u * k_eff + k for k in range(k_eff)]
            # sum_k lam[u,k] - gL[u] == 0
            h.addRow(0.0, 0.0, k_eff + 1, lams + [g_l_base + u], [1.0] * k_eff + [-1.0])
            # hL[u] >= sum_k k * lam[u,k]
            nz_lams = [(lams[k], float(k)) for k in range(1, k_eff)]
            if nz_lams:
                cols_lb = [h_l_base + u] + [c for c, _ in nz_lams]
                vals_lb = [1.0] + [-w for _, w in nz_lams]
                h.addRow(0.0, inf, len(cols_lb), cols_lb, vals_lb)
                # hL[u] <= sum_k k * lam[u,k] + K * (1 - gL[u])
                cols_ub = [h_l_base + u] + [c for c, _ in nz_lams] + [g_l_base + u]
                vals_ub = [1.0] + [-w for _, w in nz_lams] + [m_h]
                h.addRow(-inf, m_h, len(cols_ub), cols_ub, vals_ub)
            else:
                # K == 1: if gL[u]==1, hL[u] <= 0
                h.addRow(-inf, m_h, 2, [h_l_base + u, g_l_base + u], [1.0, m_h])
            for k in range(k_eff):
                h.addRow(0.0, inf, 2, [al_base + k, lams[k]], [1.0, -1.0])

        for v in range(nr):
            lams = [lam_r_base + v * k_eff + k for k in range(k_eff)]
            h.addRow(0.0, 0.0, k_eff + 1, lams + [g_r_base + v], [1.0] * k_eff + [-1.0])
            nz_lams = [(lams[k], float(k)) for k in range(1, k_eff)]
            if nz_lams:
                cols_lb = [h_r_base + v] + [c for c, _ in nz_lams]
                vals_lb = [1.0] + [-w for _, w in nz_lams]
                h.addRow(0.0, inf, len(cols_lb), cols_lb, vals_lb)
                cols_ub = [h_r_base + v] + [c for c, _ in nz_lams] + [g_r_base + v]
                vals_ub = [1.0] + [-w for _, w in nz_lams] + [m_h]
                h.addRow(-inf, m_h, len(cols_ub), cols_ub, vals_ub)
            else:
                h.addRow(-inf, m_h, 2, [h_r_base + v, g_r_base + v], [1.0, m_h])
            for k in range(k_eff):
                h.addRow(0.0, inf, 2, [ar_base + k, lams[k]], [1.0, -1.0])

        # b_k <= aL_k, b_k <= aR_k, plus valid symmetry breaking (no empty gap layers)
        for k in range(k_eff):
            h.addRow(-inf, 0.0, 2, [b_base + k, al_base + k], [1.0, -1.0])
            h.addRow(-inf, 0.0, 2, [b_base + k, ar_base + k], [1.0, -1.0])
            if k + 1 < k_eff:
                h.addRow(0.0, inf, 3, [al_base + k, ar_base + k, al_base + k + 1], [1.0, 1.0, -1.0])
                h.addRow(0.0, inf, 3, [al_base + k, ar_base + k, ar_base + k + 1], [1.0, 1.0, -1.0])

        # H == sum_k (aL_k + aR_k - b_k)
        h_cols = [h_var] + [al_base + k for k in range(k_eff)] + [ar_base + k for k in range(k_eff)] + [b_base + k for k in range(k_eff)]
        h_vals = [1.0] + [-1.0] * k_eff + [-1.0] * k_eff + [1.0] * k_eff
        h.addRow(0.0, 0.0, len(h_cols), h_cols, h_vals)

        # A1 (2-way): exact split cost <= C_old - delta
        if a1_active and c_cap is not None:
            sc_cols = (
                [al_base + k for k in range(k_eff)]
                + [ar_base + k for k in range(k_eff)]
                + [b_base + k for k in range(k_eff)]
            )
            sc_vals = (
                [float(kappa1)] * k_eff
                + [float(kappa1)] * k_eff
                + [-float(2.0 * kappa1 - kappa2)] * k_eff
            )
            h.addRow(-inf, float(c_cap), len(sc_cols), sc_cols, sc_vals)

        return h

    def build_model_with_topo(remaining_tl=None):
        h_t = build_model(is_mip=True, remaining_tl=remaining_tl)
        m_big = float(nl + nr)
        t_l_base = total_vars
        t_r_base = total_vars + nl
        h_t.addVars(nl + nr, [0.0] * (nl + nr), [m_big] * (nl + nr))
        for u1, u2 in edges_l:
            h_t.addRow(-inf, -1.0, 2, [t_l_base + u1, t_l_base + u2], [1.0, -1.0])
        for v1, v2 in edges_r:
            h_t.addRow(-inf, -1.0, 2, [t_r_base + v1, t_r_base + v2], [1.0, -1.0])
        for (u, v), p_idxs in pair_to_cands.items():
            cols1 = [t_l_base + u, t_r_base + v] + p_idxs
            vals1 = [1.0, -1.0] + [m_big] * len(p_idxs)
            h_t.addRow(-inf, m_big, len(cols1), cols1, vals1)
            cols2 = [t_r_base + v, t_l_base + u] + p_idxs
            vals2 = [1.0, -1.0] + [m_big] * len(p_idxs)
            h_t.addRow(-inf, m_big, len(cols2), cols2, vals2)
        return h_t

    def apply_warm_start(h_mod, with_topo=False):
        if ws_sub is None:
            return
        sol_obj = highspy.HighsSolution()
        sol_obj.col_value = _build_col_2way(ws_sub, with_topo=with_topo)
        h_mod.setSolution(sol_obj)

    def _obj_true_2w(ch_cands, y_v, n1, n2):
        return (
            sum(float(cands[i]["b"]) for i in ch_cands)
            - sum(float(selects[s]["sigma"]) * y_v[s] for s in range(num_s))
            + exit_const
            - (kappa1 * n1 + kappa2 * n2)
            + kappa0
        )

    old_obj_true = (
        _obj_true_2w(old_eval["chosen_cands"], old_eval["y"], old_eval["n_1way"], old_eval["n_2way"])
        if old_eval is not None
        else None
    )

    h_lp = build_model(is_mip=False)
    h_lp.run()
    lp_st = h_lp.getModelStatus()
    if a1_active and lp_st == highspy.HighsModelStatus.kInfeasible:
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(cutoff)", t0, old_eval["obj_full_2way"], old_eval["obj_full_2way"],
            0, False, old_eval["obj_full_2way"], old_eval["H"], "old_ilp", is_2way=True,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "cutoff_by": "lp_infeasible",
                "c_min_2way": accel["c_min_2way"], "c_old": c_old,
                "K_layers": k_eff, "vars_1way": vars_1way, "vars_2way": total_vars,
                "num_fixed_g": accel["num_fixed_g"],
            },
        )
    lp_ub = h_lp.getObjectiveValue() + obj_offset
    if a1_active and lp_st == highspy.HighsModelStatus.kOptimal and lp_ub <= old_eval["obj_full_2way"] + 1e-7:
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(cutoff)", t0, lp_ub, lp_ub,
            0, False, old_eval["obj_full_2way"], old_eval["H"], "old_ilp", is_2way=True,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "cutoff_by": "lp_bound",
                "c_min_2way": accel["c_min_2way"], "c_old": c_old,
                "K_layers": k_eff, "vars_1way": vars_1way, "vars_2way": total_vars,
                "num_fixed_g": accel["num_fixed_g"],
            },
        )

    h = build_model(is_mip=True)
    apply_warm_start(h, with_topo=False)

    cuts = 0
    used_topo = False
    chosen_cands = []
    sol_vec = None
    status_str = "UNKNOWN"
    best_obj = ws["obj_full_2way"] if ws is not None else 0.0
    mip_dual = lp_ub
    raw_status = None
    sub_infeasible = False

    for _ in range(32):
        elapsed = time.perf_counter() - t0
        rem = float(time_limit) - elapsed
        if rem <= 0.05 and cuts > 0:
            status_str = "Timeout" + ("+TOPO" if used_topo else "")
            break
        h.setOptionValue("time_limit", max(0.1, rem))
        h.run()
        raw_status = h.getModelStatus()
        if raw_status == highspy.HighsModelStatus.kInfeasible:
            sub_infeasible = True
            status_str = "Infeasible"
            sol_vec = None
            break
        status_str = _normalize_status(h, raw_status, used_topo)
        info = h.getInfo()
        sol_vec = h.getSolution().col_value
        if not sol_vec or len(sol_vec) < total_vars:
            if ws is not None:
                chosen_cands = list(ws["chosen_cands"])
                sol_vec = None
                best_obj = ws["obj_full_2way"]
                status_str += "+WS_FALLBACK"
            else:
                chosen_cands = []
                sol_vec = None
                best_obj = 0.0
            break

        chosen_cands = [idx for idx in range(num_c) if sol_vec[idx] > 0.5]
        matched_pairs = [(cands[i]["u"], cands[i]["v"]) for i in chosen_cands]
        best_obj = h.getObjectiveValue() + obj_offset
        if hasattr(info, "mip_dual_bound") and info.mip_dual_bound < 1e20:
            mip_dual = info.mip_dual_bound + obj_offset
        else:
            mip_dual = lp_ub

        cyc_pairs = find_minimal_cycle_pairs(nl, nr, edges_l, edges_r, matched_pairs)
        if not cyc_pairs:
            break
        if raw_status == highspy.HighsModelStatus.kTimeLimit:
            break

        cuts += 1
        if cuts >= 3 and not used_topo and (nl + nr) <= 120:
            rem2 = max(0.1, float(time_limit) - (time.perf_counter() - t0))
            h = build_model_with_topo(remaining_tl=rem2)
            apply_warm_start(h, with_topo=True)
            used_topo = True
            continue

        cols = []
        for a, b_idx in cyc_pairs:
            cols.extend(pair_to_cands[(a, b_idx)])
        h.addRow(-inf, float(len(cyc_pairs) - 1), len(cols), cols, [1.0] * len(cols))

    if a1_active and sub_infeasible:
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(cutoff)", t0, lp_ub, old_eval["obj_full_2way"],
            cuts, used_topo, old_eval["obj_full_2way"], old_eval["H"], "old_ilp", is_2way=True,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "cutoff_by": "mip_infeasible",
                "c_min_2way": accel["c_min_2way"], "c_old": c_old,
                "K_layers": k_eff, "vars_1way": vars_1way, "vars_2way": total_vars,
                "num_fixed_g": accel["num_fixed_g"],
            },
        )

    repaired = False
    while True:
        matched_pairs = [(cands[i]["u"], cands[i]["v"]) for i in chosen_cands]
        cyc_pairs = find_minimal_cycle_pairs(nl, nr, edges_l, edges_r, matched_pairs)
        if not cyc_pairs:
            break
        pair_best_b = {
            pk: max(cands[i]["b"] for i in pair_to_cands[pk]) for pk in cyc_pairs
        }
        drop = min(cyc_pairs, key=lambda pk: pair_best_b[pk])
        chosen_cands = [i for i in chosen_cands if (cands[i]["u"], cands[i]["v"]) != drop]
        repaired = True

    if repaired:
        status_str += "+CYC_REPAIR"
        derived = derive_full_solution(
            data, chosen_cands, kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        if derived is None or not derived["feasible_hmax"]:
            derived = ws if ws is not None else derive_full_solution(
                data, [], kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=eps_g
            )
            chosen_cands = list(derived["chosen_cands"])
            status_str += "+WS_FALLBACK"
        y_vec = derived["y"]
        g_l, g_r = derived["gL"], derived["gR"]
        h_l, h_r = derived["hL"], derived["hR"]
        H_val = derived["H"]
        n_1way, n_2way = derived["n_1way"], derived["n_2way"]
        best_obj = derived["obj_full_2way"]
    elif sol_vec is not None and len(sol_vec) >= total_vars:
        # Post-derive minimal g (G1/G2 fixed point) from x, then recompute h and H.
        # Preserve strictly cheaper valid 2-way layer packing if HiGHS shifted a floating branch.
        derived = derive_full_solution(
            data, chosen_cands, kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=0.0
        )
        y_vec = derived["y"]
        g_l, g_r = derived["gL"], derived["gR"]
        h_l, h_r = derived["hL"], derived["hR"]
        H_val = derived["H"]
        n_1way, n_2way = derived["n_1way"], derived["n_2way"]
        best_obj = derived["obj_full_2way"]

        raw_hl = [int(round(sol_vec[h_l_base + u])) for u in range(nl)]
        raw_hr = [int(round(sol_vec[h_r_base + v])) for v in range(nr)]
        active_layers = sorted(
            {raw_hl[u] for u in range(nl) if g_l[u]} | {raw_hr[v] for v in range(nr) if g_r[v]}
        )
        if active_layers:
            remap = {old_k: new_k for new_k, old_k in enumerate(active_layers)}
            def _map_h(val):
                return sum(1 for ak in active_layers if ak < val)
            cand_hl = [remap[raw_hl[u]] if g_l[u] else _map_h(raw_hl[u]) for u in range(nl)]
            cand_hr = [remap[raw_hr[v]] if g_r[v] else _map_h(raw_hr[v]) for v in range(nr)]
            cand_H = len(active_layers)
            cand_kinds = compute_seg_kinds(nl, nr, g_l, g_r, cand_hl, cand_hr, cand_H)
            c_n2 = sum(1 for k in cand_kinds if k == "2way")
            c_n1 = sum(1 for k in cand_kinds if k in ("1way-L", "1way-R"))
            dp_cost = kappa1 * n_1way + kappa2 * n_2way
            raw_cost = kappa1 * c_n1 + kappa2 * c_n2
            if raw_cost < dp_cost - 1e-7 and "empty" not in cand_kinds:
                chk = {
                    "x": derived["x"], "y": y_vec, "gL": g_l, "gR": g_r,
                    "hL": cand_hl, "hR": cand_hr, "H": cand_H,
                }
                ok_c, _ = verify_full_solution(data, chk, hmax=hmax)
                if ok_c:
                    h_l, h_r, H_val = cand_hl, cand_hr, cand_H
                    n_1way, n_2way = c_n1, c_n2
                    best_obj = derived["obj_stage1"] - raw_cost + kappa0
    elif ws is not None and "+WS_FALLBACK" in status_str:
        chosen_cands = list(ws["chosen_cands"])
        y_vec = list(ws["y"])
        g_l, g_r = list(ws["gL"]), list(ws["gR"])
        h_l, h_r = list(ws["hL"]), list(ws["hR"])
        H_val = ws["H"]
        n_1way, n_2way = ws["n_1way"], ws["n_2way"]
        best_obj = ws["obj_full_2way"]
    else:
        derived = derive_full_solution(
            data, [], kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=eps_g
        )
        chosen_cands = []
        y_vec = derived["y"]
        g_l, g_r = derived["gL"], derived["gR"]
        h_l, h_r = derived["hL"], derived["hR"]
        H_val = derived["H"]
        n_1way, n_2way = derived["n_1way"], derived["n_2way"]
        best_obj = derived["obj_full_2way"]

    cur_obj_true = _obj_true_2w(chosen_cands, y_vec, n_1way, n_2way)
    if (
        a1_active
        and status_str in ("Optimal", "Optimal+TOPO")
        and cur_obj_true <= old_obj_true + 1e-7
    ):
        return _make_plan_and_stats_from_derived(
            data, old_eval, "Optimal(cutoff)", t0, lp_ub, mip_dual,
            cuts, used_topo, old_eval["obj_full_2way"], old_eval["H"], "old_ilp", is_2way=True,
            extra_stats={
                "a1_active": True, "a1_skip_reason": "", "cutoff_by": "mip_dominated",
                "c_min_2way": accel["c_min_2way"], "c_old": c_old,
                "K_layers": k_eff, "vars_1way": vars_1way, "vars_2way": total_vars,
                "num_fixed_g": accel["num_fixed_g"],
            },
        )

    # Hard lower-bound invariant: never worse than feasible warm start
    if ws is not None and best_obj < ws["obj_full_2way"] - 1e-7:
        chosen_cands = list(ws["chosen_cands"])
        y_vec = list(ws["y"])
        g_l, g_r = list(ws["gL"]), list(ws["gR"])
        h_l, h_r = list(ws["hL"]), list(ws["hR"])
        H_val = ws["H"]
        n_1way, n_2way = ws["n_1way"], ws["n_2way"]
        best_obj = ws["obj_full_2way"]
        cur_obj_true = _obj_true_2w(chosen_cands, y_vec, n_1way, n_2way)
        if "+WS_KEPT" not in status_str:
            status_str += "+WS_KEPT"

    if "Timeout" in status_str and ws is not None:
        if (
            best_obj <= ws["obj_full_2way"] + 1e-6
            and "+WS_FALLBACK" not in status_str
            and "+WS_KEPT" not in status_str
        ):
            status_str += "+WS_NO_IMPROVE"

    check_sol = {
        "x": [1 if i in set(chosen_cands) else 0 for i in range(num_c)],
        "y": y_vec, "gL": g_l, "gR": g_r, "hL": h_l, "hR": h_r, "H": H_val,
    }
    ok, reason = verify_full_solution(data, check_sol, hmax=hmax)
    if not ok:
        raise RuntimeError(f"Full 2-way ILP constraint violation ({reason}) on {data.get('fn')}:{data.get('L')}")

    seg_kinds = compute_seg_kinds(nl, nr, g_l, g_r, h_l, h_r, H_val)
    ms = (time.perf_counter() - t0) * 1000.0
    pairs_with_o = [
        {"u": cands[i]["u"], "v": cands[i]["v"], "o": cands[i]["o"], "idx": i}
        for i in chosen_cands
    ]
    plan = {
        "fn": data.get("fn", ""),
        "L": data.get("L", ""),
        "R": data.get("R", ""),
        "NL": nl,
        "NR": nr,
        "chosen_cands": chosen_cands,
        "pairs": pairs_with_o,
        "y": y_vec,
        "ys": [s for s, val in enumerate(y_vec) if val],
        "gL": g_l, "gR": g_r, "g_L": g_l, "g_R": g_r,
        "hL": h_l, "hR": h_r, "h_L": h_l, "h_R": h_r,
        "H": H_val,
        "n_1way": n_1way,
        "n_2way": n_2way,
        "seg_kinds": seg_kinds,
        "status": status_str,
        "obj_full": round(best_obj, 8),
        "obj_full_2way": round(best_obj, 8),
        "obj_true": round(cur_obj_true, 8),
    }
    stats = {
        "fn": data.get("fn", ""),
        "L": data.get("L", ""),
        "R": data.get("R", ""),
        "NL": nl,
        "NR": nr,
        "num_c": num_c,
        "num_s": num_s,
        "status": status_str,
        "obj_full": round(best_obj, 8),
        "obj_full_2way": round(best_obj, 8),
        "obj_true": round(cur_obj_true, 8),
        "H": H_val,
        "n_1way": n_1way,
        "n_2way": n_2way,
        "seg_kinds": seg_kinds,
        "lp_ub": round(lp_ub, 8),
        "mip_dual": round(mip_dual, 8),
        "cuts": cuts,
        "used_topo": used_topo,
        "matched": len(chosen_cands),
        "ws_obj_2way": round(ws["obj_full_2way"], 8) if ws is not None else None,
        "ws_source": ws_source,
        "a1_active": a1_active,
        "a1_skip_reason": a1_skip_reason,
        "c_min_2way": accel["c_min_2way"],
        "c_old": c_old,
        "K_layers": k_eff,
        "vars_1way": vars_1way,
        "vars_2way": total_vars,
        "num_fixed_g": accel["num_fixed_g"],
        "ms": round(ms, 2),
    }
    return plan, stats


def _batch_worker(task):
    json_path, bench, tl_small, tl_large, small_thresh, lag_bin, plan_dir, old_tl = task
    with open(json_path, "r") as f:
        data = json.load(f)
    nl, nr = data["NL"], data["NR"]
    tl_full = tl_small if (nl + nr) <= small_thresh else tl_large

    # 1. Solve old Stage-1 ILP (without guard)
    old_pairs, old_stats = solve_instance(data, time_limit=old_tl)
    old_cands = old_stats.get("chosen_cands", [])
    old_eval = derive_full_solution(data, old_cands)

    # 2. LagFlow warm start & unified full-objective evaluation
    ws_cands = get_lagflow_warm_start_cands(data, lag_bin) if lag_bin else []
    lag_eval = derive_full_solution(data, ws_cands)

    # 3. Solve full ILP (--with-guard), warm-starting with the BEST of {old_ILP, LagFlow}
    ws_dict = {"old_ilp": old_cands}
    if lag_bin:
        ws_dict["lag"] = ws_cands
    plan, full_stats = solve_instance_with_guard(
        data, time_limit=tl_full, warm_start_cands=ws_dict
    )

    if plan_dir:
        os.makedirs(os.path.join(plan_dir, bench), exist_ok=True)
        base = os.path.basename(json_path)
        plan["bench"] = bench
        plan["source_json"] = base
        plan["old_pairs"] = [[u, v] for u, v in old_pairs]
        plan["old_chosen_cands"] = old_cands
        plan["lag_chosen_cands"] = ws_cands
        plan["obj_old"] = old_stats["obj"]
        plan["old_H"] = old_eval["H"] if old_eval else None
        plan["old_obj_full"] = round(old_eval["obj_full"], 8) if old_eval else None
        plan["lag_H"] = lag_eval["H"] if lag_eval else None
        plan["lag_obj_full"] = round(lag_eval["obj_full"], 8) if lag_eval else None
        plan["status_old"] = old_stats["status"]
        with open(os.path.join(plan_dir, bench, base), "w") as pf:
            json.dump(plan, pf)

    lp_ub = full_stats["lp_ub"]
    obj_full = full_stats["obj_full"]
    lp_gap_abs = lp_ub - obj_full
    lp_gap_pct = (lp_gap_abs / max(1e-9, abs(lp_ub))) * 100.0 if abs(lp_ub) > 1e-6 else 0.0
    is_timeout = "Timeout" in full_stats["status"]

    row = {
        "bench": bench,
        "file": os.path.basename(json_path),
        "fn": full_stats["fn"],
        "L": full_stats["L"],
        "R": full_stats["R"],
        "NL": nl,
        "NR": nr,
        "num_c": full_stats["num_c"],
        "non_spec_l": sum(data.get("nonSpecL", [])),
        "non_spec_r": sum(data.get("nonSpecR", [])),
        "is_canon": bool(data.get("isCanonicalDiamond", True)),
        "status": full_stats["status"],
        "is_timeout": is_timeout,
        "status_old": old_stats["status"],
        "obj_old": old_stats["obj"],
        "old_H": old_eval["H"] if old_eval else None,
        "old_obj_full": round(old_eval["obj_full"], 8) if old_eval else None,
        "lag_obj_stage1": round(lag_eval["obj_stage1"], 8) if lag_eval else None,
        "lag_H": lag_eval["H"] if lag_eval else None,
        "lag_obj_full": round(lag_eval["obj_full"], 8) if lag_eval else None,
        "obj_full": obj_full,
        "H": full_stats["H"],
        "lp_ub": lp_ub,
        "mip_dual": full_stats["mip_dual"],
        "lp_gap_abs": round(lp_gap_abs, 6),
        "lp_gap_pct": round(lp_gap_pct, 3),
        "ms": full_stats["ms"],
        "ms_old": old_stats["ms"],
        "cuts": full_stats["cuts"],
        "used_topo": full_stats["used_topo"],
        "matched_old": len(old_cands),
        "matched_lag": len(ws_cands),
        "matched_full": full_stats["matched"],
        "ws_source": full_stats.get("ws_source", "none"),
    }
    return row


def run_self_check():
    """Verify the 3-instruction example from the specification by exact solve."""
    # L: x=load p (nonSpec); t=fmul x,k (spec); store t (nonSpec)
    # R: s=fmul z,k (spec)
    ex = {
        "fn": "self_check", "L": "L", "R": "R",
        "NL": 3, "NR": 1,
        "isCanonicalDiamond": True,
        "costSplit1Way": 4.0, "costSplit2Way": 7.0, "maxBranchSplits": 16,
        "nonSpecL": [1, 0, 1], "nonSpecR": [0],
        "edgesL": [[0, 1], [1, 2]], "edgesR": [],
        "cands": [{"u": 1, "v": 0, "o": 0, "b": 1.0, "reqs": [0]}],
        "selects": [{"sigma": 1.0, "prod": None, "is_exit": False}],
    }
    sol_no_merge = derive_full_solution(ex, [])
    sol_merge = derive_full_solution(ex, [0])
    plan_opt, stats_opt = solve_instance_with_guard(ex, time_limit=10.0)
    assert sol_no_merge["H"] == 1, f"Expected H=1 for no-merge, got {sol_no_merge['H']}"
    assert sol_merge["H"] == 2, f"Expected H=2 for merge, got {sol_merge['H']}"
    assert plan_opt["H"] == 1 and plan_opt["chosen_cands"] == [], (
        f"Expected optimal no-merge H=1, got {plan_opt}"
    )
    print("SELF-CHECK PASS:")
    print(f"  No-merge (x1=0): gL={sol_no_merge['gL']} gR={sol_no_merge['gR']} "
          f"hL={sol_no_merge['hL']} hR={sol_no_merge['hR']} H={sol_no_merge['H']} "
          f"obj={sol_no_merge['obj_full']:.6f}")
    print(f"  Merge    (x1=1): gL={sol_merge['gL']} gR={sol_merge['gR']} "
          f"hL={sol_merge['hL']} hR={sol_merge['hR']} H={sol_merge['H']} "
          f"obj={sol_merge['obj_full']:.6f}")
    print(f"  ILP Opt        : status={stats_opt['status']} chosen={plan_opt['chosen_cands']} "
          f"H={plan_opt['H']} obj={stats_opt['obj_full']:.6f}")


def main():
    # Fast path: preserve exact positional CLI when no --flags are passed
    if len(sys.argv) >= 3 and not any(a.startswith("--") for a in sys.argv[1:]):
        in_path = sys.argv[1]
        out_path = sys.argv[2]
        log_path = sys.argv[3] if len(sys.argv) >= 4 and sys.argv[3] else ""
        tl = float(sys.argv[4]) if len(sys.argv) >= 5 else 8.0
        with open(in_path, "r") as f:
            data = json.load(f)
        pairs, stats = solve_instance(data, time_limit=tl)
        with open(out_path, "w") as f:
            f.write(f"{stats['obj']:.6f}\n")
            for u, v in pairs:
                f.write(f"{u} {v}\n")
        if log_path:
            with open(log_path, "a") as f:
                f.write(json.dumps(stats) + "\n")
        return

    ap = argparse.ArgumentParser(description="Stage-1 / Full Guard ILP Solver (HiGHS)")
    ap.add_argument("in_path", nargs="?", help="Input JSON path (single-block mode)")
    ap.add_argument("out_path", nargs="?", help="Output matching .txt path (single-block mode)")
    ap.add_argument("log_path", nargs="?", default="", help="Optional JSONL log path")
    ap.add_argument("time_limit", nargs="?", type=float, default=60.0, help="Time limit (s)")
    ap.add_argument("--with-guard", action="store_true", help="Enable full ILP with guard segments (G1-G3, L1-L4)")
    ap.add_argument("--with-guard-2way", action="store_true", help="Enable Section 3.4 full ILP distinguishing 1-way (4) vs 2-way (7) guard costs")
    ap.add_argument("--lag-bin", default="", help="Path to lag_offline_verify binary for warm start")
    ap.add_argument("--plan-out", default="", help="Optional output path for full ILP plan JSON")
    ap.add_argument("--self-check", action="store_true", help="Run built-in 3-instruction self-check")
    # Batch parallel mode
    ap.add_argument("--batch-list", default="", help="JSON file listing [{bench, path}, ...] for parallel solve")
    ap.add_argument("--batch-out", default="", help="Output JSONL for batch mode")
    ap.add_argument("--plan-dir", default="", help="Directory to store per-block full ILP plan JSONs")
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 4) // 2))
    ap.add_argument("--tl-small", type=float, default=60.0)
    ap.add_argument("--tl-large", type=float, default=600.0)
    ap.add_argument("--old-tl", type=float, default=60.0)
    ap.add_argument("--small-thresh", type=int, default=80)
    args = ap.parse_args()

    if args.self_check:
        run_self_check()
        return

    if args.batch_list:
        with open(args.batch_list, "r") as f:
            items = json.load(f)
        tasks = [
            (
                it["path"], it["bench"], args.tl_small, args.tl_large,
                args.small_thresh, args.lag_bin, args.plan_dir, args.old_tl,
            )
            for it in items
        ]
        # Sort largest first to avoid straggler tail in multiprocessing pool
        tasks.sort(key=lambda t: os.path.getsize(t[0]), reverse=True)
        rows = []
        with mp.Pool(processes=args.jobs) as pool:
            for row in pool.imap_unordered(_batch_worker, tasks):
                rows.append(row)
        rows.sort(key=lambda r: (r["bench"], r["file"]))
        if args.batch_out:
            os.makedirs(os.path.dirname(os.path.abspath(args.batch_out)), exist_ok=True)
            with open(args.batch_out, "w") as out_f:
                for r in rows:
                    out_f.write(json.dumps(r) + "\n")
        print(f"Batch complete: {len(rows)} blocks -> {args.batch_out}")
        return

    if not args.in_path or not args.out_path:
        ap.print_help(sys.stderr)
        sys.exit(2)

    with open(args.in_path, "r") as f:
        data = json.load(f)

    if not args.with_guard and not args.with_guard_2way:
        pairs, stats = solve_instance(data, time_limit=args.time_limit)
        with open(args.out_path, "w") as f:
            f.write(f"{stats['obj']:.6f}\n")
            for u, v in pairs:
                f.write(f"{u} {v}\n")
        if args.log_path:
            with open(args.log_path, "a") as f:
                f.write(json.dumps(stats) + "\n")
        return

    ws_cands = get_lagflow_warm_start_cands(data, args.lag_bin) if args.lag_bin else None
    if args.with_guard_2way:
        plan, stats = solve_instance_with_guard_2way(
            data, time_limit=args.time_limit, warm_start_cands=ws_cands
        )
        obj_out = stats["obj_full_2way"]
    else:
        plan, stats = solve_instance_with_guard(
            data, time_limit=args.time_limit, warm_start_cands=ws_cands
        )
        obj_out = stats["obj_full"]
    with open(args.out_path, "w") as f:
        f.write(f"{obj_out:.6f}\n")
        for p in plan["pairs"]:
            f.write(f"{p['u']} {p['v']}\n")
    if args.plan_out:
        with open(args.plan_out, "w") as pf:
            json.dump(plan, pf, indent=2)
    if args.log_path:
        with open(args.log_path, "a") as f:
            f.write(json.dumps(stats) + "\n")


if __name__ == "__main__":
    main()
