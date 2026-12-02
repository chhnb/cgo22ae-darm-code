#!/usr/bin/env python3
"""
Instrument conditional branches in unmerged AMDGPU LLVM IR (.ll) files using
llvm.amdgcn.ballot.i64 to count per-wavefront branch divergence:
  - slot 3*id + 0 : only_T  (all active lanes took True)
  - slot 3*id + 1 : only_F  (all active lanes took False)
  - slot 3*id + 2 : both    (some active lanes took True AND some took False)

Writes a module-level external global:
  @__darm_div_prof_buf = addrspace(1) global [4096 x i64] zeroinitializer, align 8

Only one active leader lane per wavefront executes the monotonic 64-bit
global atomic add, preserving exact semantics and minimizing overhead.
"""
import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

BUF_LEN = 4096  # supports up to 1365 branches per module


def parse_functions(lines):
    """Split module lines into list of (is_fn, fn_name, start_idx, end_idx)."""
    chunks = []
    i = 0
    n = len(lines)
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
    """Return BB label name (without % or :) if line starts a basic block, else None."""
    m1 = re.match(r'^([^;\s][^:]*):', line)
    if m1:
        lbl = m1.group(1).strip()
        # Strip quotes if LLVM quoted label
        return lbl
    m2 = re.match(r'^;\s*<label>:(\d+):', line)
    if m2:
        return m2.group(1)
    return None


def find_implicit_entry_label(fn_lines):
    """If the entry block has no explicit label, find its implicit label (e.g. '4')
    if any PHI node in the function references a numeric label not explicitly defined."""
    explicit = set()
    first_inst_line = None
    for idx in range(1, len(fn_lines) - 1):
        lbl = get_bb_label(fn_lines[idx])
        if lbl is not None:
            explicit.add(lbl)
            if first_inst_line is None:
                return None  # entry block HAS an explicit label
        else:
            s = fn_lines[idx].strip()
            if s and not s.startswith(";"):
                if first_inst_line is None:
                    first_inst_line = idx
    # Find any PHI incoming label not in explicit
    phi_refs = set()
    for line in fn_lines[1:-1]:
        if " = phi " in line:
            for m in re.finditer(r',\s*%([^\]\s,]+)\s*\]', line):
                ref = m.group(1)
                if ref not in explicit:
                    phi_refs.add(ref)
    if len(phi_refs) == 1:
        return next(iter(phi_refs))
    return None


def instrument_module(in_ll_path, out_ll_path, manifest_path, only_fns=None, skip_self_loops=True):
    txt = Path(in_ll_path).read_text()
    lines = txt.splitlines()

    # Check existing intrinsic declarations
    has_ballot = "@llvm.amdgcn.ballot.i64(" in txt
    has_mbcnt_lo = "@llvm.amdgcn.mbcnt.lo(" in txt
    has_mbcnt_hi = "@llvm.amdgcn.mbcnt.hi(" in txt
    has_cttz = "@llvm.cttz.i64(" in txt

    chunks = parse_functions(lines)
    out_lines = []
    manifest = []
    br_id = 0

    for is_fn, fn_name, s_idx, e_idx in chunks:
        fn_lines = lines[s_idx:e_idx]
        if not is_fn or (only_fns and fn_name not in only_fns):
            out_lines.extend(fn_lines)
            continue

        # Identify implicit entry label if needed
        implicit_entry = find_implicit_entry_label(fn_lines)

        # Pass 1: locate basic blocks and conditional branches in this function
        cur_bb = implicit_entry if implicit_entry is not None else "__entry__"
        br_targets = {}  # line_idx_in_fn -> (br_id, cur_bb, cond, T, F, orig_line)
        phi_rewrites = {}  # target_bb -> list of (old_pred_bb, new_pred_bb)

        for idx in range(1, len(fn_lines) - 1):
            line = fn_lines[idx]
            lbl = get_bb_label(line)
            if lbl is not None:
                cur_bb = lbl
                continue
            s = line.strip()
            mb = re.match(
                r'^br\s+i1\s+([^,]+),\s+label\s+%([^,\s]+),\s+label\s+%([^\s,]+)(.*)$',
                s,
            )
            if mb:
                cond = mb.group(1).strip()
                T = mb.group(2).strip()
                F = mb.group(3).strip()
                if skip_self_loops and (T == cur_bb or F == cur_bb):
                    continue
                if 3 * (br_id + 1) > BUF_LEN:
                    raise RuntimeError(f"Exceeded BUF_LEN={BUF_LEN} in {in_ll_path}")
                new_done = f"__darm_div_done_{br_id}"
                br_targets[idx] = (br_id, cur_bb, cond, T, F, line)
                if cur_bb != "__entry__":
                    for dst in {T, F}:
                        phi_rewrites.setdefault(dst, []).append((cur_bb, new_done))
                manifest.append({
                    "br_id": br_id,
                    "fn": fn_name,
                    "bb": cur_bb,
                    "cond": cond,
                    "T": T,
                    "F": F,
                    "orig_line": s_idx + idx + 1,
                })
                br_id += 1

        if not br_targets:
            out_lines.extend(fn_lines)
            continue

        # Pass 2: rewrite PHIs in target blocks and expand instrumented branches
        cur_bb = implicit_entry if implicit_entry is not None else "__entry__"
        in_phi_zone = False
        new_fn_lines = [fn_lines[0]]
        for idx in range(1, len(fn_lines) - 1):
            line = fn_lines[idx]
            lbl = get_bb_label(line)
            if lbl is not None:
                cur_bb = lbl
                in_phi_zone = True
                new_fn_lines.append(line)
                continue

            if in_phi_zone and " = phi " in line and cur_bb in phi_rewrites:
                rewritten = line
                for old_p, new_p in phi_rewrites[cur_bb]:
                    # Exact predecessor token match inside [ val, %old_p ]
                    pat = r'(,\s*)%' + re.escape(old_p) + r'(\s*\])'
                    rewritten = re.sub(pat, r'\1%' + new_p + r'\2', rewritten)
                new_fn_lines.append(rewritten)
                continue
            elif line.strip() and not line.strip().startswith(";"):
                in_phi_zone = False

            if idx in br_targets:
                bid, _, cond, T, F, orig_line = br_targets[idx]
                s0 = 3 * bid
                s1 = 3 * bid + 1
                s2 = 3 * bid + 2
                upd = f"__darm_div_upd_{bid}"
                done = f"__darm_div_done_{bid}"
                # Handle constant i1 condition cleanly (LLVM accepts i1 true/false in ballot)
                snippet = [
                    f"  %__div_exec_{bid} = call i64 @llvm.amdgcn.ballot.i64(i1 true)",
                    f"  %__div_tmask_{bid} = call i64 @llvm.amdgcn.ballot.i64(i1 {cond})",
                    f"  %__div_hast_{bid} = icmp ne i64 %__div_tmask_{bid}, 0",
                    f"  %__div_hasf_{bid} = icmp ne i64 %__div_tmask_{bid}, %__div_exec_{bid}",
                    f"  %__div_both_{bid} = and i1 %__div_hast_{bid}, %__div_hasf_{bid}",
                    f"  %__div_idx0_{bid} = select i1 %__div_hast_{bid}, i64 {s0}, i64 {s1}",
                    f"  %__div_idx_{bid} = select i1 %__div_both_{bid}, i64 {s2}, i64 %__div_idx0_{bid}",
                    f"  %__div_lo_{bid} = call i32 @llvm.amdgcn.mbcnt.lo(i32 -1, i32 0)",
                    f"  %__div_lane_{bid} = call i32 @llvm.amdgcn.mbcnt.hi(i32 -1, i32 %__div_lo_{bid})",
                    f"  %__div_f64_{bid} = call i64 @llvm.cttz.i64(i64 %__div_exec_{bid}, i1 true)",
                    f"  %__div_fst_{bid} = trunc i64 %__div_f64_{bid} to i32",
                    f"  %__div_lead_{bid} = icmp eq i32 %__div_lane_{bid}, %__div_fst_{bid}",
                    f"  br i1 %__div_lead_{bid}, label %{upd}, label %{done}",
                    f"{upd}:",
                    f"  %__div_ptr_{bid} = getelementptr inbounds [{BUF_LEN} x i64], [{BUF_LEN} x i64] addrspace(1)* @__darm_div_prof_buf, i64 0, i64 %__div_idx_{bid}",
                    f"  %__div_old_{bid} = atomicrmw add i64 addrspace(1)* %__div_ptr_{bid}, i64 1 monotonic",
                    f"  br label %{done}",
                    f"{done}:",
                    orig_line,
                ]
                new_fn_lines.extend(snippet)
            else:
                new_fn_lines.append(line)

        new_fn_lines.append(fn_lines[-1])
        out_lines.extend(new_fn_lines)

    # Append global buffer and missing intrinsic declarations
    footer = [
        "",
        f"@__darm_div_prof_buf = addrspace(1) global [{BUF_LEN} x i64] zeroinitializer, align 8",
    ]
    if not has_ballot:
        footer.append("declare i64 @llvm.amdgcn.ballot.i64(i1)")
    if not has_mbcnt_lo:
        footer.append("declare i32 @llvm.amdgcn.mbcnt.lo(i32, i32)")
    if not has_mbcnt_hi:
        footer.append("declare i32 @llvm.amdgcn.mbcnt.hi(i32, i32)")
    if not has_cttz:
        footer.append("declare i64 @llvm.cttz.i64(i64, i1 immarg)")

    out_lines.extend(footer)
    Path(out_ll_path).parent.mkdir(parents=True, exist_ok=True)
    Path(out_ll_path).write_text("\n".join(out_lines) + "\n")
    Path(manifest_path).write_text(json.dumps(manifest, indent=2))
    return len(manifest)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("in_ll")
    ap.add_argument("out_ll")
    ap.add_argument("manifest_json")
    ap.add_argument("--verify-opt", default="")
    ap.add_argument("--only-fn", action="append", default=[])
    args = ap.parse_args()
    n = instrument_module(
        args.in_ll, args.out_ll, args.manifest_json,
        only_fns=set(args.only_fn) if args.only_fn else None,
    )
    if args.verify_opt:
        p = subprocess.run(
            [args.verify_opt, "-verify", "-disable-output", args.out_ll],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        if p.returncode != 0:
            print(f"VERIFY FAILED for {args.out_ll}:\n{p.stderr}", file=sys.stderr)
            sys.exit(1)
    print(f"Instrumented {n} branches -> {args.out_ll}")


if __name__ == "__main__":
    main()
