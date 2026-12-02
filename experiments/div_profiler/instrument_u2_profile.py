#!/usr/bin/env python3
"""
U2a Wavefront Profile Instrumenter for unmerged AMDGPU LLVM IR (.ll).

Records three exact per-wavefront quantities into one exported global buffer
@__darm_u2_prof_buf ([4608 x i64]):
  1. Basic-block wavefront execution counts (slots [0, 1024)):
       n(B) = number of wavefront entries into B with EXEC != 0.
  2. Conditional branch divergence counts (slots [1024, 2560), 3 per branch):
       (only_T, only_F, both) via llvm.amdgcn.ballot.i64.
  3. Joint wavefront counts for B2R & R2R candidate pairs (slots [2560, 4608)):
       n_both(B1, B2) = number of wavefront instances where BOTH B1 and B2 had
       active lanes:
         - For B2R pairs (SingleBB on one side of D, MatchBB inside D's other
           region): saves %has_other = (other_mask != 0) from ballot(cond) at D
           in pure SSA and checks it at MatchBB's entry.
         - For nested R2R isomorphic pairs (B1 in T-region, B2 in F-region,
           neither direct succ): tracks per-HW-wavefront visit counts via
           HW_REG_HW_ID (s_getreg) in @__darm_u2_wave_cnt so min(c1, c2) is
           counted exact even across loops and arbitrary T/F execution order.

Block keys are stable across LLVM IR and C++ DARMProfileInfo:
  - Named BB: exact BB name (e.g. "if.then11")
  - Unnamed BB: "#<0-based BB index in function>" (matches Function iteration order)
"""
import argparse
import json
import re
import subprocess
import sys
from collections import defaultdict, deque
from pathlib import Path

BB_BASE = 0
BB_MAX = 1024
BR_BASE = 1024
BR_MAX = 512          # 3 slots each -> [1024, 2560)
JOINT_BASE = 2560
JOINT_MAX = 2048      # [2560, 4608)
BUF_LEN = 4608
WAVE_SLOTS = 8192     # 13-bit HW_ID (SE:2, SH:1, CU:4, SIMD:2, WAVE:4)
MAX_R2R_BBS = 192     # max unique blocks tracked in wave_cnt per module


def parse_functions(lines):
    chunks = []
    i, n = 0, len(lines)
    while i < n:
        if lines[i].startswith("define "):
            m = re.search(r"@([^\s(]+)\(", lines[i])
            fn_name = m.group(1) if m else "unknown"
            j = i + 1
            while j < n and not lines[j].startswith("}"):
                j += 1
            chunks.append((True, fn_name, i, j + 1))
            i = j + 1
        else:
            j = i + 1
            while j < n and not lines[j].startswith("define "):
                j += 1
            chunks.append((False, None, i, j))
            i = j
    return chunks


def get_bb_label(line):
    m1 = re.match(r'^([^;\s][^:]*):', line)
    if m1:
        lbl = m1.group(1).strip()
        # Purely numeric labels (e.g. `276:`) are unnamed BBs in LLVM IR (BB->getName() == "")
        return lbl, (not lbl.isdigit())
    m2 = re.match(r'^;\s*<label>:(\d+):', line)
    if m2:
        return m2.group(1), False
    return None, False


def find_implicit_entry_label(fn_lines):
    explicit = set()
    first_inst = None
    for idx in range(1, len(fn_lines) - 1):
        lbl, _ = get_bb_label(fn_lines[idx])
        if lbl is not None:
            explicit.add(lbl)
            if first_inst is None:
                return None
        else:
            s = fn_lines[idx].strip()
            if s and not s.startswith(";"):
                if first_inst is None:
                    first_inst = idx
    phi_refs = set()
    for line in fn_lines[1:-1]:
        if " = phi " in line:
            for m in re.finditer(r',\s*%([^\]\s,]+)\s*\]', line):
                if m.group(1) not in explicit:
                    phi_refs.add(m.group(1))
    if len(phi_refs) == 1:
        return next(iter(phi_refs))
    return None


def compute_dom_pdom(bb_labels, succs):
    if not bb_labels:
        return {}, {}
    preds = defaultdict(list)
    for u, vs in succs.items():
        for v in vs:
            preds[v].append(u)
    entry = bb_labels[0]
    all_s = set(bb_labels)
    dom = {b: ({entry} if b == entry else set(all_s)) for b in bb_labels}
    changed = True
    while changed:
        changed = False
        for b in bb_labels[1:]:
            nd = ({b} if not preds[b] else set.intersection(*(dom[p] for p in preds[b])) | {b})
            if nd != dom[b]:
                dom[b] = nd
                changed = True

    exits = [b for b in bb_labels if not succs.get(b)]
    V = "__EXIT__"
    all_p = all_s | {V}
    pdom = {b: set(all_p) for b in bb_labels}
    pdom[V] = {V}
    changed = True
    while changed:
        changed = False
        for b in reversed(bb_labels):
            outs = succs.get(b, []) or [V]
            nd = set.intersection(*(pdom[s] for s in outs)) | {b}
            if nd != pdom[b]:
                pdom[b] = nd
                changed = True
    return dom, pdom


def find_isomorphic_r2r_pairs(start_l, start_r, rt, rf, succs, exit_stop):
    """Find isomorphic (B1, B2) block pairs between T-region and F-region
    (exploring up to 2^k branch flips with k<=6, matching RegionComparator)."""
    # Collect up to 2^k orientations via backtracking DFS
    found_pairs = set()
    # Limit exploration to reasonable region sizes
    if len(rt) > 64 or len(rf) > 64 or len(rt) != len(rf):
        # Also allow sub-region matching at same BFS depth if sizes differ slightly
        return found_pairs

    def term_arity(b):
        return len(succs.get(b, []))

    def dfs(stack, map_lr, map_rl, flips_used):
        if len(found_pairs) > 256:
            return
        if not stack:
            for k, v in map_lr.items():
                found_pairs.add((k, v))
            return
        u, v = stack[-1]
        rest = stack[:-1]
        su = succs.get(u, [])
        sv = succs.get(v, [])
        if len(su) != len(sv):
            return
        orders = [list(range(len(su)))]
        if len(su) == 2 and flips_used < 6:
            orders.append([1, 0])
        for ord_r in orders:
            n_flip = flips_used + (1 if ord_r == [1, 0] else 0)
            ok = True
            new_lr = dict(map_lr)
            new_rl = dict(map_rl)
            new_stack = list(rest)
            for idx_l, idx_r in enumerate(ord_r):
                nl = su[idx_l]
                nr = sv[idx_r]
                in_l = nl in rt and nl not in exit_stop
                in_r = nr in rf and nr not in exit_stop
                if in_l != in_r:
                    ok = False
                    break
                if not in_l:
                    continue
                if nl in new_lr:
                    if new_lr[nl] != nr:
                        ok = False
                        break
                elif nr in new_rl:
                    ok = False
                    break
                else:
                    new_lr[nl] = nr
                    new_rl[nr] = nl
                    new_stack.append((nl, nr))
            if ok:
                dfs(new_stack, new_lr, new_rl, n_flip)

    if term_arity(start_l) == term_arity(start_r):
        dfs([(start_l, start_r)], {start_l: start_r}, {start_r: start_l}, 0)
    return found_pairs


def instrument_u2_module(in_ll_path, out_ll_path, manifest_path):
    txt = Path(in_ll_path).read_text()
    lines = txt.splitlines()

    has_ballot = "@llvm.amdgcn.ballot.i64(" in txt
    has_mbcnt_lo = "@llvm.amdgcn.mbcnt.lo(" in txt
    has_mbcnt_hi = "@llvm.amdgcn.mbcnt.hi(" in txt
    has_cttz = "@llvm.cttz.i64(" in txt
    has_getreg = "@llvm.amdgcn.s.getreg(" in txt

    chunks = parse_functions(lines)
    out_lines = []

    bb_manifest = []
    br_manifest = []
    joint_manifest = []

    next_bb_id = 0
    next_br_id = 0
    next_joint_id = 0
    next_r2r_bb_slot = 0
    used_wave_cnt = False

    for is_fn, fn_name, s_idx, e_idx in chunks:
        fn_lines = lines[s_idx:e_idx]
        if not is_fn:
            out_lines.extend(fn_lines)
            continue

        implicit_entry = find_implicit_entry_label(fn_lines)

        # Pass 1: parse BBs (in exact Function iteration order), their entry
        # insertion line (after PHIs and entry allocas), and terminators.
        bb_order = []         # list of raw_label
        bb_is_named = {}      # raw_label -> bool
        bb_stable_key = {}    # raw_label -> stable key ("name" or "#idx")
        bb_entry_line = {}    # raw_label -> line idx inside fn_lines where entry code goes BEFORE
        bb_br_info = {}       # raw_label -> (line_idx, cond, T, F, orig_line)
        succs = defaultdict(list)

        cur_bb = implicit_entry if implicit_entry is not None else "__entry__"
        cur_named = False
        cur_seen = False
        bb_start_idx = {}

        # Scan blocks
        for idx in range(1, len(fn_lines) - 1):
            line = fn_lines[idx]
            lbl, is_named = get_bb_label(line)
            if lbl is not None:
                cur_bb = lbl
                cur_named = is_named
                cur_seen = True
                bb_idx_in_fn = len(bb_order)
                bb_order.append(cur_bb)
                bb_is_named[cur_bb] = is_named
                bb_stable_key[cur_bb] = cur_bb if is_named else f"#{bb_idx_in_fn}"
                bb_start_idx[cur_bb] = idx + 1
                continue
            s = line.strip()
            if not s or s.startswith(";"):
                continue
            if not cur_seen:
                cur_seen = True
                bb_idx_in_fn = len(bb_order)
                bb_order.append(cur_bb)
                bb_is_named[cur_bb] = False
                bb_stable_key[cur_bb] = f"#{bb_idx_in_fn}"
                bb_start_idx[cur_bb] = idx

            mb = re.match(
                r'^br\s+i1\s+([^,]+),\s+label\s+%([^,\s]+),\s+label\s+%([^\s,]+)(.*)$', s
            )
            mu = re.match(r'^br\s+label\s+%([^\s,]+)', s)
            ms = re.match(r'^switch\s+.*label\s+%([^\s,\[]+)', s)
            if mb:
                cond, T, F = mb.group(1).strip(), mb.group(2).strip(), mb.group(3).strip()
                succs[cur_bb] = [T, F]
                bb_br_info[cur_bb] = (idx, cond, T, F, line)
            elif mu:
                succs[cur_bb] = [mu.group(1).strip()]
            elif ms:
                succs[cur_bb].append(ms.group(1).strip())
            elif s.startswith("i") and ", label %" in s:
                mcase = re.search(r'label\s+%([^\s,\]]+)', s)
                if mcase:
                    succs[cur_bb].append(mcase.group(1).strip())

        if not bb_order:
            out_lines.extend(fn_lines)
            continue

        # Find exact entry insertion point per BB (after PHIs and after entry allocas)
        for bi, b in enumerate(bb_order):
            start = bb_start_idx[b]
            end = (bb_start_idx[bb_order[bi + 1]] - 1) if bi + 1 < len(bb_order) else (len(fn_lines) - 1)
            ins = start
            for k in range(start, end):
                st = fn_lines[k].strip()
                if not st or st.startswith(";"):
                    ins = k + 1
                    continue
                if " = phi " in st or (bi == 0 and " = alloca " in st):
                    ins = k + 1
                    continue
                ins = k
                break
            bb_entry_line[b] = ins

        # Assign BB IDs
        bb_id_map = {}
        for b in bb_order:
            if next_bb_id >= BB_MAX:
                raise RuntimeError(f"Exceeded BB_MAX={BB_MAX} in {in_ll_path}")
            bb_id_map[b] = next_bb_id
            bb_manifest.append({
                "bb_id": next_bb_id,
                "fn": fn_name,
                "raw_bb": b,
                "key": bb_stable_key[b],
                "is_named": bb_is_named[b],
            })
            next_bb_id += 1

        # Compute dom/pdom to find B2R (SSA) and R2R (HW_ID) candidate pairs
        dom, pdom = compute_dom_pdom(bb_order, succs)

        # Assign Branch IDs (non-self-loop conditional branches)
        br_id_map = {}
        # SSA B2R checks at block M entry: bb -> list of (joint_id, cond_ssa_var_name)
        ssa_joint_at_bb = defaultdict(list)
        # HW_ID R2R tracking:
        #   r2r_clear_at_br[div_bb] = set of r2r_bb_slot to clear before branching
        #   r2r_check_at_bb[bb] = list of (joint_id, partner_r2r_slot)
        r2r_bb_slot = {}
        r2r_clear_at_br = defaultdict(set)
        r2r_check_at_bb = defaultdict(list)
        seen_joint_pairs = set()

        for b in bb_order:
            if b not in bb_br_info:
                continue
            _, cond, T, F, _ = bb_br_info[b]
            if T == b or F == b:
                continue
            if next_br_id >= BR_MAX:
                raise RuntimeError(f"Exceeded BR_MAX={BR_MAX} in {in_ll_path}")
            bid = next_br_id
            br_id_map[b] = bid
            br_manifest.append({
                "br_id": bid,
                "fn": fn_name,
                "raw_bb": b,
                "key": bb_stable_key[b],
                "cond": cond,
                "T_key": bb_stable_key.get(T, T),
                "F_key": bb_stable_key.get(F, F),
            })
            next_br_id += 1

        # Discover B2R & R2R candidate pairs for each non-latch divergent branch
        for d in bb_order:
            if d not in br_id_map:
                continue
            _, _, T, F, _ = bb_br_info[d]
            if T in dom[d] or F in dom[d]:
                continue  # loop backedge
            stop = {x for x in pdom[d] if x != d and x != "__EXIT__"}

            def reach_bfs(start):
                vis = []
                seen = set()
                q = deque()
                if start != d and start not in stop and d in dom[start]:
                    seen.add(start)
                    vis.append(start)
                    q.append(start)
                while q:
                    u = q.popleft()
                    for v in succs.get(u, []):
                        if v != d and v not in seen and v not in stop and d in dom[v]:
                            seen.add(v)
                            vis.append(v)
                            q.append(v)
                return vis, seen

            rt_list, rt = reach_bfs(T)
            rf_list, rf = reach_bfs(F)
            if not rt or not rf:
                continue
            bid = br_id_map[d]

            # 1) B2R SSA pairs: (T, M) for M in rf\{F}, and (M, F) for M in rt\{T}
            #    Use BFS order so immediate post-entry / region MatchBBs (e.g.
            #    pcm_bs128 for.body166.preheader) are always captured first.
            for m in rf_list[:64]:
                if m == F or m == d:
                    continue
                pk = tuple(sorted((bb_stable_key[T], bb_stable_key[m])))
                if pk in seen_joint_pairs or next_joint_id >= JOINT_MAX:
                    continue
                seen_joint_pairs.add(pk)
                jid = next_joint_id
                next_joint_id += 1
                ssa_joint_at_bb[m].append((jid, f"%__u2_hast_{bid}"))
                joint_manifest.append({
                    "joint_id": jid, "fn": fn_name, "kind": "B2R_SSA",
                    "div_key": bb_stable_key[d],
                    "b1_key": pk[0], "b2_key": pk[1],
                })
            for m in rt_list[:64]:
                if m == T or m == d:
                    continue
                pk = tuple(sorted((bb_stable_key[m], bb_stable_key[F])))
                if pk in seen_joint_pairs or next_joint_id >= JOINT_MAX:
                    continue
                seen_joint_pairs.add(pk)
                jid = next_joint_id
                next_joint_id += 1
                ssa_joint_at_bb[m].append((jid, f"%__u2_hasf_{bid}"))
                joint_manifest.append({
                    "joint_id": jid, "fn": fn_name, "kind": "B2R_SSA",
                    "div_key": bb_stable_key[d],
                    "b1_key": pk[0], "b2_key": pk[1],
                })

            # 2) Nested R2R isomorphic pairs: (B1 in rt, B2 in rf)
            #    Note: when b1==T and b2==F, branch[d].both is ONLY exact if
            #    neither T nor F is a loop header inside its own region (has an
            #    internal backedge predecessor in rt / rf). Loop-header (T, F)
            #    pairs (e.g. pcm_bs32/64 for.body25/for.body61) MUST use the
            #    HW_ID per-wavefront min(c1, c2) counter so every iteration of
            #    both loops is counted accurately.
            t_is_loop_hdr = any(T in succs.get(u, []) for u in rt)
            f_is_loop_hdr = any(F in succs.get(u, []) for u in rf)
            iso_pairs = set()
            if len(rt) > 1 and len(rf) > 1 and len(rt) <= 64 and len(rf) <= 64:
                iso_pairs |= find_isomorphic_r2r_pairs(T, F, rt, rf, succs, stop)
            if t_is_loop_hdr or f_is_loop_hdr:
                iso_pairs.add((T, F))
            if iso_pairs:
                for b1, b2 in sorted(iso_pairs):
                    if b1 == T and b2 == F and not (t_is_loop_hdr or f_is_loop_hdr):
                        continue  # exact from branch[d].both (acyclic entry pair)
                    pk = tuple(sorted((bb_stable_key[b1], bb_stable_key[b2])))
                    if pk in seen_joint_pairs or next_joint_id >= JOINT_MAX:
                        continue
                    if b1 == T and b2 != F and not t_is_loop_hdr:
                        seen_joint_pairs.add(pk)
                        jid = next_joint_id
                        next_joint_id += 1
                        ssa_joint_at_bb[b2].append((jid, f"%__u2_hast_{bid}"))
                        joint_manifest.append({
                            "joint_id": jid, "fn": fn_name, "kind": "R2R_SSA",
                            "div_key": bb_stable_key[d],
                            "b1_key": pk[0], "b2_key": pk[1],
                        })
                        continue
                    if b2 == F and b1 != T and not f_is_loop_hdr:
                        seen_joint_pairs.add(pk)
                        jid = next_joint_id
                        next_joint_id += 1
                        ssa_joint_at_bb[b1].append((jid, f"%__u2_hasf_{bid}"))
                        joint_manifest.append({
                            "joint_id": jid, "fn": fn_name, "kind": "R2R_SSA",
                            "div_key": bb_stable_key[d],
                            "b1_key": pk[0], "b2_key": pk[1],
                        })
                        continue
                    # Truly nested on BOTH sides (or loop-header entry pair) -> HW_ID counter tracking
                    if (b1 not in r2r_bb_slot and next_r2r_bb_slot >= MAX_R2R_BBS) or \
                       (b2 not in r2r_bb_slot and next_r2r_bb_slot + (0 if b1 in r2r_bb_slot else 1) >= MAX_R2R_BBS):
                        continue
                    if b1 not in r2r_bb_slot:
                        r2r_bb_slot[b1] = next_r2r_bb_slot
                        next_r2r_bb_slot += 1
                    if b2 not in r2r_bb_slot:
                        r2r_bb_slot[b2] = next_r2r_bb_slot
                        next_r2r_bb_slot += 1
                    s1, s2 = r2r_bb_slot[b1], r2r_bb_slot[b2]
                    seen_joint_pairs.add(pk)
                    jid = next_joint_id
                    next_joint_id += 1
                    r2r_clear_at_br[d].add(s1)
                    r2r_clear_at_br[d].add(s2)
                    r2r_check_at_bb[b1].append((jid, s2))
                    r2r_check_at_bb[b2].append((jid, s1))
                    used_wave_cnt = True
                    joint_manifest.append({
                        "joint_id": jid, "fn": fn_name, "kind": "R2R_HWID",
                        "div_key": bb_stable_key[d],
                        "b1_key": pk[0], "b2_key": pk[1],
                    })

        # Pass 2: build PHI pred rewrite map.
        # Every block B gets its entry split into:
        #   B -> __u2_bb_upd_<id> -> __u2_bb_body_<id>
        # And if B ends with an instrumented branch D (br_id):
        #   __u2_bb_body_<id> -> __u2_br_upd_<bid> -> __u2_br_done_<bid> -> T / F
        # So the actual final block label that jumps to B's successors is:
        #   final_pred[B] = __u2_br_done_<bid>  (if B has instrumented branch)
        #                   __u2_bb_body_<id>   (otherwise!)
        phi_rewrites = defaultdict(list)  # target_bb -> list of (old_pred, new_pred)
        for b in bb_order:
            if b == "__entry__":
                continue
            final_lbl = f"__u2_br_done_{br_id_map[b]}" if b in br_id_map else f"__u2_bb_body_{bb_id_map[b]}"
            for dst in set(succs.get(b, [])):
                phi_rewrites[dst].append((b, final_lbl))

        # Helper to emit HW_ID wave slot calculation (prefix unique per site)
        def emit_hw_slot(pfx):
            return [
                f"  %{pfx}_hwid = call i32 @llvm.amdgcn.s.getreg(i32 28676)",
                f"  %{pfx}_lo6 = and i32 %{pfx}_hwid, 63",
                f"  %{pfx}_hi7m = and i32 %{pfx}_hwid, 32512",
                f"  %{pfx}_hi7 = lshr i32 %{pfx}_hi7m, 2",
                f"  %{pfx}_slot32 = or i32 %{pfx}_hi7, %{pfx}_lo6",
                f"  %{pfx}_slot = zext i32 %{pfx}_slot32 to i64",
            ]

        # Pass 3: emit instrumented function lines
        entry_map = {bb_entry_line[b]: b for b in bb_order}
        br_line_map = {bb_br_info[b][0]: b for b in bb_order if b in br_id_map}

        new_fn = [fn_lines[0]]
        cur_bb = bb_order[0]
        in_phi_zone = False

        for idx in range(1, len(fn_lines) - 1):
            line = fn_lines[idx]
            lbl, _ = get_bb_label(line)
            if lbl is not None:
                cur_bb = lbl
                in_phi_zone = True
                new_fn.append(line)
                continue

            # Rewrite PHIs at the top of cur_bb BEFORE inserting entry instrumentation
            if in_phi_zone and " = phi " in line and cur_bb in phi_rewrites:
                rew = line
                for old_p, new_p in phi_rewrites[cur_bb]:
                    pat = r'(,\s*)%' + re.escape(old_p) + r'(\s*\])'
                    rew = re.sub(pat, r'\1%' + new_p + r'\2', rew)
                new_fn.append(rew)
                continue
            elif line.strip() and not line.strip().startswith(";"):
                in_phi_zone = False

            # Insert BB entry instrumentation right before entry_map[idx]
            if idx in entry_map:
                b = entry_map[idx]
                bbid = bb_id_map[b]
                upd = f"__u2_bb_upd_{bbid}"
                body = f"__u2_bb_body_{bbid}"
                p = f"u2bb{bbid}"
                snip = [
                    f"  %{p}_exec = call i64 @llvm.amdgcn.ballot.i64(i1 true)",
                    f"  %{p}_lo = call i32 @llvm.amdgcn.mbcnt.lo(i32 -1, i32 0)",
                    f"  %{p}_lane = call i32 @llvm.amdgcn.mbcnt.hi(i32 -1, i32 %{p}_lo)",
                    f"  %{p}_f64 = call i64 @llvm.cttz.i64(i64 %{p}_exec, i1 true)",
                    f"  %{p}_fst = trunc i64 %{p}_f64 to i32",
                    f"  %{p}_lead = icmp eq i32 %{p}_lane, %{p}_fst",
                    f"  br i1 %{p}_lead, label %{upd}, label %{body}",
                    f"{upd}:",
                    f"  %{p}_ptr = getelementptr inbounds [{BUF_LEN} x i64], [{BUF_LEN} x i64] addrspace(1)* @__darm_u2_prof_buf, i64 0, i64 {BB_BASE + bbid}",
                    f"  %{p}_old = atomicrmw add i64 addrspace(1)* %{p}_ptr, i64 1 monotonic",
                ]
                # Pure-SSA B2R / R2R joint checks at block entry (branchless atomic add of 0 or 1!)
                for ci, (jid, flag_ssa) in enumerate(ssa_joint_at_bb.get(b, [])):
                    snip += [
                        f"  %{p}_inc{ci} = zext i1 {flag_ssa} to i64",
                        f"  %{p}_jp{ci} = getelementptr inbounds [{BUF_LEN} x i64], [{BUF_LEN} x i64] addrspace(1)* @__darm_u2_prof_buf, i64 0, i64 {JOINT_BASE + jid}",
                        f"  %{p}_jo{ci} = atomicrmw add i64 addrspace(1)* %{p}_jp{ci}, i64 %{p}_inc{ci} monotonic",
                    ]
                # HW_ID nested R2R visit count & partner checks
                if b in r2r_bb_slot:
                    myslot = r2r_bb_slot[b]
                    snip += emit_hw_slot(f"{p}_hw")
                    snip += [
                        f"  %{p}_cp = getelementptr inbounds [{WAVE_SLOTS} x [{MAX_R2R_BBS} x i16]], [{WAVE_SLOTS} x [{MAX_R2R_BBS} x i16]] addrspace(1)* @__darm_u2_wave_cnt, i64 0, i64 %{p}_hw_slot, i64 {myslot}",
                        f"  %{p}_cold = load atomic i16, i16 addrspace(1)* %{p}_cp monotonic, align 2",
                        f"  %{p}_cnew = add i16 %{p}_cold, 1",
                        f"  store atomic i16 %{p}_cnew, i16 addrspace(1)* %{p}_cp monotonic, align 2",
                    ]
                    for ri, (jid, pslot) in enumerate(r2r_check_at_bb.get(b, [])):
                        snip += [
                            f"  %{p}_pp{ri} = getelementptr inbounds [{WAVE_SLOTS} x [{MAX_R2R_BBS} x i16]], [{WAVE_SLOTS} x [{MAX_R2R_BBS} x i16]] addrspace(1)* @__darm_u2_wave_cnt, i64 0, i64 %{p}_hw_slot, i64 {pslot}",
                            f"  %{p}_pc{ri} = load atomic i16, i16 addrspace(1)* %{p}_pp{ri} monotonic, align 2",
                            f"  %{p}_le{ri} = icmp ule i16 %{p}_cnew, %{p}_pc{ri}",
                            f"  %{p}_ri{ri} = zext i1 %{p}_le{ri} to i64",
                            f"  %{p}_rjp{ri} = getelementptr inbounds [{BUF_LEN} x i64], [{BUF_LEN} x i64] addrspace(1)* @__darm_u2_prof_buf, i64 0, i64 {JOINT_BASE + jid}",
                            f"  %{p}_rjo{ri} = atomicrmw add i64 addrspace(1)* %{p}_rjp{ri}, i64 %{p}_ri{ri} monotonic",
                        ]
                snip += [
                    f"  br label %{body}",
                    f"{body}:",
                ]
                new_fn.extend(snip)

            # Expand instrumented conditional branch
            if idx in br_line_map:
                b = br_line_map[idx]
                bid = br_id_map[b]
                _, cond, T, F, orig_line = bb_br_info[b]
                s0 = BR_BASE + 3 * bid
                s1 = s0 + 1
                s2 = s0 + 2
                upd = f"__u2_br_upd_{bid}"
                done = f"__u2_br_done_{bid}"
                snip = [
                    f"  %__u2_exec_{bid} = call i64 @llvm.amdgcn.ballot.i64(i1 true)",
                    f"  %__u2_tmask_{bid} = call i64 @llvm.amdgcn.ballot.i64(i1 {cond})",
                    f"  %__u2_hast_{bid} = icmp ne i64 %__u2_tmask_{bid}, 0",
                    f"  %__u2_hasf_{bid} = icmp ne i64 %__u2_tmask_{bid}, %__u2_exec_{bid}",
                    f"  %__u2_both_{bid} = and i1 %__u2_hast_{bid}, %__u2_hasf_{bid}",
                    f"  %__u2_idx0_{bid} = select i1 %__u2_hast_{bid}, i64 {s0}, i64 {s1}",
                    f"  %__u2_idx_{bid} = select i1 %__u2_both_{bid}, i64 {s2}, i64 %__u2_idx0_{bid}",
                    f"  %__u2_lo_{bid} = call i32 @llvm.amdgcn.mbcnt.lo(i32 -1, i32 0)",
                    f"  %__u2_lane_{bid} = call i32 @llvm.amdgcn.mbcnt.hi(i32 -1, i32 %__u2_lo_{bid})",
                    f"  %__u2_f64_{bid} = call i64 @llvm.cttz.i64(i64 %__u2_exec_{bid}, i1 true)",
                    f"  %__u2_fst_{bid} = trunc i64 %__u2_f64_{bid} to i32",
                    f"  %__u2_lead_{bid} = icmp eq i32 %__u2_lane_{bid}, %__u2_fst_{bid}",
                    f"  br i1 %__u2_lead_{bid}, label %{upd}, label %{done}",
                    f"{upd}:",
                    f"  %__u2_ptr_{bid} = getelementptr inbounds [{BUF_LEN} x i64], [{BUF_LEN} x i64] addrspace(1)* @__darm_u2_prof_buf, i64 0, i64 %__u2_idx_{bid}",
                    f"  %__u2_old_{bid} = atomicrmw add i64 addrspace(1)* %__u2_ptr_{bid}, i64 1 monotonic",
                ]
                # Clear HW_ID wave_cnt slots belonging to this branch's R2R subtrees
                clrs = sorted(r2r_clear_at_br.get(b, set()))
                if clrs:
                    snip += emit_hw_slot(f"__u2_clrhw_{bid}")
                    for ci, sl in enumerate(clrs):
                        snip += [
                            f"  %__u2_clrp_{bid}_{ci} = getelementptr inbounds [{WAVE_SLOTS} x [{MAX_R2R_BBS} x i16]], [{WAVE_SLOTS} x [{MAX_R2R_BBS} x i16]] addrspace(1)* @__darm_u2_wave_cnt, i64 0, i64 %__u2_clrhw_{bid}_slot, i64 {sl}",
                            f"  store atomic i16 0, i16 addrspace(1)* %__u2_clrp_{bid}_{ci} monotonic, align 2",
                        ]
                snip += [
                    f"  br label %{done}",
                    f"{done}:",
                    orig_line,
                ]
                new_fn.extend(snip)
            else:
                new_fn.append(line)

        new_fn.append(fn_lines[-1])
        out_lines.extend(new_fn)

    footer = [
        "",
        f"@__darm_u2_prof_buf = addrspace(1) global [{BUF_LEN} x i64] zeroinitializer, align 8",
    ]
    if used_wave_cnt:
        footer.append(
            f"@__darm_u2_wave_cnt = addrspace(1) global [{WAVE_SLOTS} x [{MAX_R2R_BBS} x i16]] zeroinitializer, align 2"
        )
    if not has_ballot:
        footer.append("declare i64 @llvm.amdgcn.ballot.i64(i1)")
    if not has_mbcnt_lo:
        footer.append("declare i32 @llvm.amdgcn.mbcnt.lo(i32, i32)")
    if not has_mbcnt_hi:
        footer.append("declare i32 @llvm.amdgcn.mbcnt.hi(i32, i32)")
    if not has_cttz:
        footer.append("declare i64 @llvm.cttz.i64(i64, i1 immarg)")
    if used_wave_cnt and not has_getreg:
        footer.append("declare i32 @llvm.amdgcn.s.getreg(i32 immarg)")

    out_lines.extend(footer)
    Path(out_ll_path).parent.mkdir(parents=True, exist_ok=True)
    Path(out_ll_path).write_text("\n".join(out_lines) + "\n")
    manifest = {
        "bb_base": BB_BASE,
        "br_base": BR_BASE,
        "joint_base": JOINT_BASE,
        "buf_len": BUF_LEN,
        "used_wave_cnt": used_wave_cnt,
        "bbs": bb_manifest,
        "branches": br_manifest,
        "joints": joint_manifest,
    }
    Path(manifest_path).write_text(json.dumps(manifest, indent=2))
    return len(bb_manifest), len(br_manifest), len(joint_manifest)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("in_ll")
    ap.add_argument("out_ll")
    ap.add_argument("manifest_json")
    ap.add_argument("--verify-opt", default="")
    args = ap.parse_args()
    nbb, nbr, nj = instrument_u2_module(args.in_ll, args.out_ll, args.manifest_json)
    if args.verify_opt:
        p = subprocess.run(
            [args.verify_opt, "-verify", "-disable-output", args.out_ll],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        if p.returncode != 0:
            print(f"VERIFY FAILED for {args.out_ll}:\n{p.stderr}", file=sys.stderr)
            sys.exit(1)
    print(f"Instrumented {nbb} BBs, {nbr} branches, {nj} joint pairs -> {args.out_ll}")


if __name__ == "__main__":
    main()
