#!/usr/bin/env python3
# Counts matched-pair select ISA deltas for SelectSigmaTable in insts mode.
# The cycles overrides in getSelectCost use the separate cycle suite.
"""
Empirical gfx906 (ROCm 6.3.4) `select` instruction-lowering microbenchmark suite.

For each (type, operand_kind, consumer_kind) case, generates a matched pair of
minimal AMDGCN LLVM IR kernels:
  - baseline: loads inputs, computes the divergent condition %cond (kept live),
              and uses operand %a directly (no target `select`)
  - target:   identical kernel, except replaces %a with `select i1 %cond, T %a, T %b`

Tests every case BOTH:
  - outside a divergent branch (`straight`)
  - inside a divergent branch (`in_div_br`)

Compiles on z390 using the exact U0 pipeline:
  /opt/rocm/llvm/bin/opt -O3 -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906
  /opt/rocm/llvm/bin/llc -O3 -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906

Computes exact marginal ISA instructions (`ISA(target) - ISA(baseline)`), saves
line-by-line assembly diffs for human verification, and derives:
  sigma(case) = marginal_isa(case) / marginal_isa(i32_var_var)
"""

import argparse
import difflib
import json
import os
import re
import subprocess
import sys
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent


def make_data_kernel(case_name, ty, a_expr, b_expr, extra_loads, store_ty, store_conv, in_div_br=False):
    """Build matched (baseline_ir, target_ir) for a data/pointer/vector select."""
    # Common header: cond = (inC[tid] > 0), and an unrelated anchor use of %cond
    # (written to anchor_out[tid]) so %cond is ALWAYS computed identically in both
    # baseline and target, preventing cond computation from leaking into ΔISA.
    # Also write raw loaded operands to sink_a/sink_b when needed so dead loads
    # are never eliminated in baseline.
    ptr_ty = f"{ty} addrspace(1)*"
    store_ptr_ty = f"{store_ty} addrspace(1)*"

    def build_body(use_select):
        lines = []
        lines.append("entry:")
        lines.append("  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()")
        lines.append("  %tid64 = zext i32 %tid to i64")
        lines.append("  %pc = getelementptr inbounds i32, i32 addrspace(1)* %inC, i64 %tid64")
        lines.append("  %cv = load i32, i32 addrspace(1)* %pc, align 4")
        lines.append("  %cond = icmp sgt i32 %cv, 0")
        # Anchor %cond so it is always live in an SGPR wave mask in both baseline and target
        lines.append("  %c_anc = select i1 %cond, i32 %x0, i32 %y0")
        lines.append("  %p_anc = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64")
        lines.append("  store i32 %c_anc, i32 addrspace(1)* %p_anc, align 4")

        if in_div_br:
            lines.append("  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64")
            lines.append("  %dv = load i32, i32 addrspace(1)* %pd, align 4")
            lines.append("  %div_br = icmp sgt i32 %dv, 0")
            lines.append("  br i1 %div_br, label %then, label %exit")
            lines.append("then:")

        # Extra loads & live sinks for loaded operands (keeps both %va, %vb live in baseline AND target)
        for el in extra_loads:
            lines.append("  " + el)

        if use_select:
            lines.append(f"  %res = select i1 %cond, {ty} {a_expr}, {ty} {b_expr}")
        else:
            # No select; directly forward %a_expr (or dummy zero-cost identity)
            if a_expr.startswith("%"):
                lines.append(f"  ; baseline uses {a_expr} directly")
            else:
                lines.append(f"  ; baseline uses constant {a_expr} directly")
        val_tok = "%res" if use_select else a_expr

        if store_conv:
            lines.append("  " + store_conv.format(val=val_tok))
            out_tok = "%out_val"
        else:
            out_tok = val_tok

        lines.append(f"  %po = getelementptr inbounds {store_ty}, {store_ptr_ty} %outR, i64 %tid64")
        lines.append(f"  store {store_ty} {out_tok}, {store_ptr_ty} %po, align 16")

        if in_div_br:
            lines.append("  br label %exit")
            lines.append("exit:")
        lines.append("  ret void")
        return "\n".join(lines)

    header = f"""target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-G1-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
attributes #0 = {{ nounwind readnone speculatable willreturn }}

define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inC,
    i32 addrspace(1)* noalias readonly %inDiv,
    {ptr_ty} noalias readonly %inA,
    {ptr_ty} noalias readonly %inB,
    {store_ptr_ty} noalias writeonly %outR,
    {store_ptr_ty} noalias writeonly %sinkA,
    {store_ptr_ty} noalias writeonly %sinkB,
    i32 addrspace(1)* noalias writeonly %outAnc,
    i32 %x0, i32 %y0) {{
"""
    base_ir = header + build_body(False) + "\n}\n"
    targ_ir = header + build_body(True) + "\n}\n"
    return base_ir, targ_ir


def make_ptr_kernel(case_name, addrspace, in_div_br=False):
    """Build matched (baseline_ir, target_ir) for 32-bit (LDS/private) or 64-bit (global) pointer select."""
    pty = f"i32 addrspace({addrspace})*"
    int_ty = "i32" if addrspace in (3, 5) else "i64"
    # Use ptrtoint/inttoptr or store pointer directly? Store ptrtoint to outR so
    # the pointer select itself cannot be sunk into a memory addressing mode,
    # AND test a second variant where the selected pointer feeds a load (realistic GEP consumer)!
    def build_body(use_select, consumer):
        lines = ["entry:"]
        lines.append("  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()")
        lines.append("  %tid64 = zext i32 %tid to i64")
        lines.append("  %pc = getelementptr inbounds i32, i32 addrspace(1)* %inC, i64 %tid64")
        lines.append("  %cv = load i32, i32 addrspace(1)* %pc, align 4")
        lines.append("  %cond = icmp sgt i32 %cv, 0")
        lines.append("  %c_anc = select i1 %cond, i32 %x0, i32 %y0")
        lines.append("  %p_anc = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64")
        lines.append("  store i32 %c_anc, i32 addrspace(1)* %p_anc, align 4")
        if in_div_br:
            lines.append("  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64")
            lines.append("  %dv = load i32, i32 addrspace(1)* %pd, align 4")
            lines.append("  %div_br = icmp sgt i32 %dv, 0")
            lines.append("  br i1 %div_br, label %then, label %exit")
            lines.append("then:")

        lines.append("  %pi1 = getelementptr inbounds i32, i32 addrspace(1)* %inIdxA, i64 %tid64")
        lines.append("  %i1 = load i32, i32 addrspace(1)* %pi1, align 4")
        lines.append("  %pi2 = getelementptr inbounds i32, i32 addrspace(1)* %inIdxB, i64 %tid64")
        lines.append("  %i2 = load i32, i32 addrspace(1)* %pi2, align 4")
        if addrspace == 5:
            lines.append("  %arr = alloca [64 x i32], align 4, addrspace(5)")
            lines.append("  %pa = getelementptr inbounds [64 x i32], [64 x i32] addrspace(5)* %arr, i32 0, i32 %i1")
            lines.append("  %pb = getelementptr inbounds [64 x i32], [64 x i32] addrspace(5)* %arr, i32 0, i32 %i2")
            # Initialize elements so alloca isn't undef/DCE'd
            lines.append("  store i32 %x0, i32 addrspace(5)* %pa, align 4")
            lines.append("  store i32 %y0, i32 addrspace(5)* %pb, align 4")
        elif addrspace == 3:
            lines.append("  %pa = getelementptr inbounds [256 x i32], [256 x i32] addrspace(3)* @lds_buf, i32 0, i32 %i1")
            lines.append("  %pb = getelementptr inbounds [256 x i32], [256 x i32] addrspace(3)* @lds_buf, i32 0, i32 %i2")
            lines.append("  %ia = ptrtoint i32 addrspace(3)* %pa to i32")
            lines.append("  %ib = ptrtoint i32 addrspace(3)* %pb to i32")
            lines.append("  %psa = getelementptr inbounds i32, i32 addrspace(1)* %sinkA, i64 %tid64")
            lines.append("  store i32 %ia, i32 addrspace(1)* %psa, align 4")
            lines.append("  %psb = getelementptr inbounds i32, i32 addrspace(1)* %sinkB, i64 %tid64")
            lines.append("  store i32 %ib, i32 addrspace(1)* %psb, align 4")
        else:
            lines.append("  %i1_64 = sext i32 %i1 to i64")
            lines.append("  %i2_64 = sext i32 %i2 to i64")
            lines.append(f"  %pa = getelementptr inbounds i32, {pty} %basePtr, i64 %i1_64")
            lines.append(f"  %pb = getelementptr inbounds i32, {pty} %basePtr, i64 %i2_64")
            lines.append(f"  %ia = ptrtoint {pty} %pa to i64")
            lines.append(f"  %ib = ptrtoint {pty} %pb to i64")
            lines.append("  %psa = getelementptr inbounds i64, i64 addrspace(1)* %sinkA64, i64 %tid64")
            lines.append("  store i64 %ia, i64 addrspace(1)* %psa, align 8")
            lines.append("  %psb = getelementptr inbounds i64, i64 addrspace(1)* %sinkB64, i64 %tid64")
            lines.append("  store i64 %ib, i64 addrspace(1)* %psb, align 8")

        if use_select:
            lines.append(f"  %psel = select i1 %cond, {pty} %pa, {pty} %pb")
            ptok = "%psel"
        else:
            ptok = "%pa"

        if consumer == "load":
            lines.append(f"  %lv = load i32, {pty} {ptok}, align 4")
            lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR, i64 %tid64")
            lines.append("  store i32 %lv, i32 addrspace(1)* %po, align 4")
        else:
            lines.append(f"  %pi = ptrtoint {pty} {ptok} to {int_ty}")
            if int_ty == "i32":
                lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR, i64 %tid64")
                lines.append("  store i32 %pi, i32 addrspace(1)* %po, align 4")
            else:
                lines.append("  %po = getelementptr inbounds i64, i64 addrspace(1)* %outR64, i64 %tid64")
                lines.append("  store i64 %pi, i64 addrspace(1)* %po, align 8")

        if in_div_br:
            lines.append("  br label %exit")
            lines.append("exit:")
        lines.append("  ret void")
        return "\n".join(lines)

    lds_decl = "@lds_buf = internal addrspace(3) global [256 x i32] undef, align 4\n" if addrspace == 3 else ""
    extra_arg = f"{pty} noalias readonly %basePtr," if addrspace not in (3, 5) else ""
    header = f"""target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-G1-ni:7"
target triple = "amdgcn-amd-amdhsa"

{lds_decl}declare i32 @llvm.amdgcn.workitem.id.x() #0
attributes #0 = {{ nounwind readnone speculatable willreturn }}

define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inC,
    i32 addrspace(1)* noalias readonly %inDiv,
    i32 addrspace(1)* noalias readonly %inIdxA,
    i32 addrspace(1)* noalias readonly %inIdxB,
    {extra_arg}
    i32 addrspace(1)* noalias writeonly %outR,
    i64 addrspace(1)* noalias writeonly %outR64,
    i32 addrspace(1)* noalias writeonly %sinkA,
    i32 addrspace(1)* noalias writeonly %sinkB,
    i64 addrspace(1)* noalias writeonly %sinkA64,
    i64 addrspace(1)* noalias writeonly %sinkB64,
    i32 addrspace(1)* noalias writeonly %outAnc,
    i32 %x0, i32 %y0) {{
"""
    return header + build_body(False, "load") + "\n}\n", header + build_body(True, "load") + "\n}\n"


def make_i1_kernel(op_kind, consumer, in_div_br=False):
    """
    Build matched (baseline_ir, target_ir) for `select i1 %cond, i1 A, i1 B`.
      op_kind:  'var_var' | 'var_true' | 'var_false' | 'true_false' | 'false_true'
      consumer: 'select_i32' (exact melded-select consumer, as in pcm_bs32!)
              | 'zext_i32'   (zext/store consumer)
              | 'br_i1'      (divergent branch consumer)
    Both %cmpA and %cmpB are kept live via separate anchor uses so their icmp
    instructions exist in BOTH baseline and target (measuring strictly the select i1!).
    """
    def build_body(use_select):
        lines = ["entry:"]
        lines.append("  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()")
        lines.append("  %tid64 = zext i32 %tid to i64")
        lines.append("  %pc = getelementptr inbounds i32, i32 addrspace(1)* %inC, i64 %tid64")
        lines.append("  %cv = load i32, i32 addrspace(1)* %pc, align 4")
        lines.append("  %cond = icmp sgt i32 %cv, 0")
        lines.append("  %c_anc = select i1 %cond, i32 %x0, i32 %y0")
        lines.append("  %p_anc = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64")
        lines.append("  store i32 %c_anc, i32 addrspace(1)* %p_anc, align 4")
        if in_div_br:
            lines.append("  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64")
            lines.append("  %dv = load i32, i32 addrspace(1)* %pd, align 4")
            lines.append("  %div_br = icmp sgt i32 %dv, 0")
            lines.append("  br i1 %div_br, label %then, label %exit")
            lines.append("then:")

        lines.append("  %pa = getelementptr inbounds i32, i32 addrspace(1)* %inA, i64 %tid64")
        lines.append("  %va = load i32, i32 addrspace(1)* %pa, align 4")
        lines.append("  %pb = getelementptr inbounds i32, i32 addrspace(1)* %inB, i64 %tid64")
        lines.append("  %vb = load i32, i32 addrspace(1)* %pb, align 4")
        lines.append("  %px = getelementptr inbounds i32, i32 addrspace(1)* %inX, i64 %tid64")
        lines.append("  %vx = load i32, i32 addrspace(1)* %px, align 4")
        lines.append("  %py = getelementptr inbounds i32, i32 addrspace(1)* %inY, i64 %tid64")
        lines.append("  %vy = load i32, i32 addrspace(1)* %py, align 4")
        # Two divergent icmp results (kept live in BOTH baseline and target!)
        lines.append("  %cmpA = icmp sgt i32 %va, %vb")
        lines.append("  %cmpB = icmp sgt i32 %vb, %vx")
        lines.append("  %ka = select i1 %cmpA, i32 %vx, i32 %x0")
        lines.append("  %pka = getelementptr inbounds i32, i32 addrspace(1)* %sinkA, i64 %tid64")
        lines.append("  store i32 %ka, i32 addrspace(1)* %pka, align 4")
        lines.append("  %kb = select i1 %cmpB, i32 %vy, i32 %y0")
        lines.append("  %pkb = getelementptr inbounds i32, i32 addrspace(1)* %sinkB, i64 %tid64")
        lines.append("  store i32 %kb, i32 addrspace(1)* %pkb, align 4")

        if use_select:
            if op_kind == "var_var":
                lines.append("  %msel = select i1 %cond, i1 %cmpA, i1 %cmpB")
            elif op_kind == "var_true":
                lines.append("  %msel = select i1 %cond, i1 %cmpA, i1 true")
            elif op_kind == "var_false":
                lines.append("  %msel = select i1 %cond, i1 %cmpA, i1 false")
            elif op_kind == "true_false":
                lines.append("  %msel = select i1 %cond, i1 true, i1 false")
            elif op_kind == "false_true":
                lines.append("  %msel = select i1 %cond, i1 false, i1 true")
            tok = "%msel"
        else:
            # Baseline feeds %cmpA directly (no select i1)
            tok = "%cmpA"

        if consumer == "select_i32":
            lines.append(f"  %rv = select i1 {tok}, i32 %vx, i32 %vy")
            lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR, i64 %tid64")
            lines.append("  store i32 %rv, i32 addrspace(1)* %po, align 4")
        elif consumer == "zext_i32":
            lines.append(f"  %rv = zext i1 {tok} to i32")
            lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR, i64 %tid64")
            lines.append("  store i32 %rv, i32 addrspace(1)* %po, align 4")
        elif consumer == "br_i1":
            lines.append(f"  br i1 {tok}, label %bt, label %bf")
            lines.append("bt:")
            lines.append("  %po1 = getelementptr inbounds i32, i32 addrspace(1)* %outR, i64 %tid64")
            lines.append("  store i32 %vx, i32 addrspace(1)* %po1, align 4")
            lines.append("  br label %after_b")
            lines.append("bf:")
            lines.append("  %po2 = getelementptr inbounds i32, i32 addrspace(1)* %outR, i64 %tid64")
            lines.append("  store i32 %vy, i32 addrspace(1)* %po2, align 4")
            lines.append("  br label %after_b")
            lines.append("after_b:")

        if in_div_br:
            lines.append("  br label %exit")
            lines.append("exit:")
        lines.append("  ret void")
        return "\n".join(lines)

    header = """target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-G1-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
attributes #0 = { nounwind readnone speculatable willreturn }

define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inC,
    i32 addrspace(1)* noalias readonly %inDiv,
    i32 addrspace(1)* noalias readonly %inA,
    i32 addrspace(1)* noalias readonly %inB,
    i32 addrspace(1)* noalias readonly %inX,
    i32 addrspace(1)* noalias readonly %inY,
    i32 addrspace(1)* noalias writeonly %outR,
    i32 addrspace(1)* noalias writeonly %sinkA,
    i32 addrspace(1)* noalias writeonly %sinkB,
    i32 addrspace(1)* noalias writeonly %outAnc,
    i32 %x0, i32 %y0) {
"""
    return header + build_body(False) + "\n}\n", header + build_body(True) + "\n}\n"


def build_all_cases():
    """Return list of (case_id, group, desc, base_ir, targ_ir)."""
    cases = []

    def add_data(cid, grp, desc, ty, a_expr, b_expr, need_a=True, need_b=True, store_ty=None, store_conv=None):
        st = store_ty or ty
        loads = []
        if need_a:
            loads.append(f"%pa = getelementptr inbounds {ty}, {ty} addrspace(1)* %inA, i64 %tid64")
            loads.append(f"%va = load {ty}, {ty} addrspace(1)* %pa, align 16")
            if store_conv:
                loads.append(store_conv.format(val="%va").replace("%out_val", "%sa_val"))
                loads.append(f"%psa = getelementptr inbounds {st}, {st} addrspace(1)* %sinkA, i64 %tid64")
                loads.append(f"store {st} %sa_val, {st} addrspace(1)* %psa, align 16")
            else:
                loads.append(f"%psa = getelementptr inbounds {st}, {st} addrspace(1)* %sinkA, i64 %tid64")
                loads.append(f"store {st} %va, {st} addrspace(1)* %psa, align 16")
        if need_b:
            loads.append(f"%pb = getelementptr inbounds {ty}, {ty} addrspace(1)* %inB, i64 %tid64")
            loads.append(f"%vb = load {ty}, {ty} addrspace(1)* %pb, align 16")
            if store_conv:
                loads.append(store_conv.format(val="%vb").replace("%out_val", "%sb_val"))
                loads.append(f"%psb = getelementptr inbounds {st}, {st} addrspace(1)* %sinkB, i64 %tid64")
                loads.append(f"store {st} %sb_val, {st} addrspace(1)* %psb, align 16")
            else:
                loads.append(f"%psb = getelementptr inbounds {st}, {st} addrspace(1)* %sinkB, i64 %tid64")
                loads.append(f"store {st} %vb, {st} addrspace(1)* %psb, align 16")

        for ctx, flag in [("straight", False), ("in_div_br", True)]:
            b_ir, t_ir = make_data_kernel(cid, ty, a_expr, b_expr, loads, st, store_conv, in_div_br=flag)
            cases.append((f"{cid}__{ctx}", cid, grp, ctx, desc, b_ir, t_ir))

    # 1. i1 cases (3 operand classes × 3 consumer contexts × 2 branch contexts)
    for op_k, op_desc in [
        ("var_var", "i1 (var, var) — two divergent icmp masks"),
        ("var_true", "i1 (var, true) — one divergent icmp + const true"),
        ("var_false", "i1 (var, false) — one divergent icmp + const false"),
        ("true_false", "i1 (true, false) — both const (identity)"),
        ("false_true", "i1 (false, true) — both const (negated)"),
    ]:
        for cons in ["select_i32", "zext_i32", "br_i1"]:
            for ctx, flag in [("straight", False), ("in_div_br", True)]:
                cid = f"i1_{op_k}_to_{cons}"
                b_ir, t_ir = make_i1_kernel(op_k, cons, in_div_br=flag)
                cases.append((f"{cid}__{ctx}", cid, "i1", ctx, f"{op_desc} -> {cons}", b_ir, t_ir))

    # 2. Scalar integers: i8, i16, i32, i64
    add_data("i8_var_var", "scalar_int", "i8 (var, var)", "i8", "%va", "%vb")
    add_data("i16_var_var", "scalar_int", "i16 (var, var)", "i16", "%va", "%vb")
    add_data("i32_var_var", "scalar_int", "i32 (var, var) [REFERENCE=1.0]", "i32", "%va", "%vb")
    add_data("i64_var_var", "scalar_int", "i64 (var, var)", "i64", "%va", "%vb")

    # 3. Scalar floats: half, float, double
    add_data("half_var_var", "scalar_fp", "half (var, var)", "half", "%va", "%vb")
    add_data("float_var_var", "scalar_fp", "float (var, var)", "float", "%va", "%vb")
    add_data("double_var_var", "scalar_fp", "double (var, var)", "double", "%va", "%vb")

    # 4. Constant-operand rules (+0.75 dual non-inline constant verification!)
    # Tested with BOTH store consumer AND ALU consumer (add/fadd %x, <sel>) so baseline
    # does NOT carry a store-forced v_mov_b32 when the unmerged op could fold an immediate!
    def add_alu_const(cid, desc, ty, alu_op, a_expr, b_expr, need_a=False):
        loads = []
        loads.append(f"%px = getelementptr inbounds {ty}, {ty} addrspace(1)* %inB, i64 %tid64")
        loads.append(f"%vx = load {ty}, {ty} addrspace(1)* %px, align 16")
        if need_a:
            loads.append(f"%pa = getelementptr inbounds {ty}, {ty} addrspace(1)* %inA, i64 %tid64")
            loads.append(f"%va = load {ty}, {ty} addrspace(1)* %pa, align 16")
            loads.append(f"%psa = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkA, i64 %tid64")
            loads.append(f"store {ty} %va, {ty} addrspace(1)* %psa, align 16")
        conv = f"%out_val = {alu_op} {ty} %vx, {{val}}"
        for ctx, flag in [("straight", False), ("in_div_br", True)]:
            b_ir, t_ir = make_data_kernel(cid, ty, a_expr, b_expr, loads, ty, conv, in_div_br=flag)
            cases.append((f"{cid}__{ctx}", cid, "const_alu", ctx, desc, b_ir, t_ir))

    # i32 constants (ALU consumer: add %vx, <sel>)
    add_alu_const("i32_alu_var_inline", "add i32 %x, sel(var, inline=1)", "i32", "add", "%va", "1", need_a=True)
    add_alu_const("i32_alu_var_lit", "add i32 %x, sel(var, lit=123456)", "i32", "add", "%va", "123456", need_a=True)
    add_alu_const("i32_alu_inl_inl", "add i32 %x, sel(inline=1, inline=2)", "i32", "add", "1", "2")
    add_alu_const("i32_alu_inl_lit", "add i32 %x, sel(inline=1, lit=123456)", "i32", "add", "1", "123456")
    add_alu_const("i32_alu_lit_lit", "add i32 %x, sel(lit=123456, lit=789012)", "i32", "add", "123456", "789012")
    # float constants (ALU consumer: fadd %vx, <sel>)
    add_alu_const("f32_alu_var_inline", "fadd f32 %x, sel(var, inline=1.0)", "float", "fadd", "%va", "1.000000e+00", need_a=True)
    add_alu_const("f32_alu_var_lit", "fadd f32 %x, sel(var, lit=3.14159)", "float", "fadd", "%va", "0x400921FB60000000", need_a=True)
    add_alu_const("f32_alu_inl_inl", "fadd f32 %x, sel(inline=1.0, inline=2.0)", "float", "fadd", "1.000000e+00", "2.000000e+00")
    add_alu_const("f32_alu_inl_lit", "fadd f32 %x, sel(inline=1.0, lit=3.14159)", "float", "fadd", "1.000000e+00", "0x400921FB60000000")
    add_alu_const("f32_alu_lit_lit", "fadd f32 %x, sel(lit=3.14159, lit=2.71828)", "float", "fadd", "0x400921FB60000000", "0x4005BF0A80000000")
    # double constants (ALU consumer: fadd double %vx, <sel>)
    add_alu_const("f64_alu_var_inline", "fadd f64 %x, sel(var, inline=1.0)", "double", "fadd", "%va", "1.000000e+00", need_a=True)
    add_alu_const("f64_alu_var_lit", "fadd f64 %x, sel(var, lit=pi)", "double", "fadd", "%va", "0x400921FB54442D18", need_a=True)
    add_alu_const("f64_alu_inl_inl", "fadd f64 %x, sel(inline=1.0, inline=2.0)", "double", "fadd", "1.000000e+00", "2.000000e+00")
    add_alu_const("f64_alu_inl_lit", "fadd f64 %x, sel(inline=1.0, lit=pi)", "double", "fadd", "1.000000e+00", "0x400921FB54442D18")
    add_alu_const("f64_alu_lit_lit", "fadd f64 %x, sel(lit=pi, lit=e)", "double", "fadd", "0x400921FB54442D18", "0x4005BF0A8B145769")
    # i64 constants (ALU consumer: add i64 %vx, <sel>)
    add_alu_const("i64_alu_inl_inl", "add i64 %x, sel(inline=1, inline=2)", "i64", "add", "1", "2")
    add_alu_const("i64_alu_lit_lit", "add i64 %x, sel(lit64_A, lit64_B)", "i64", "add", "1311768467463790320", "1147797409030816545")

    # Store-consumer constants (for comparison)
    add_data("i32_st_inline_inline", "const_st", "store sel i32 (1, 2)", "i32", "1", "2", False, False)
    add_data("i32_st_inline_lit", "const_st", "store sel i32 (1, 123456)", "i32", "1", "123456", False, False)
    add_data("i32_st_lit_lit", "const_st", "store sel i32 (123456, 789012)", "i32", "123456", "789012", False, False)
    add_data("f32_st_lit_lit", "const_st", "store sel f32 (pi, e)", "float", "0x400921FB60000000", "0x4005BF0A80000000", False, False)
    add_data("f64_st_lit_lit", "const_st", "store sel f64 (pi, e)", "double", "0x400921FB54442D18", "0x4005BF0A8B145769", False, False)

    # 5. Pointers: global (as 1, 64b), LDS (as 3, 32b), private (as 5, 32b), flat/generic (as 0, 64b)
    for as_num, cname, cdesc in [
        (1, "ptr_global_64", "ptr addrspace(1) global (64-bit)"),
        (0, "ptr_flat_64", "ptr addrspace(0) flat (64-bit)"),
        (3, "ptr_lds_32", "ptr addrspace(3) LDS (32-bit)"),
        (5, "ptr_priv_32", "ptr addrspace(5) private (32-bit)"),
    ]:
        for ctx, flag in [("straight", False), ("in_div_br", True)]:
            b_ir, t_ir = make_ptr_kernel(cname, as_num, in_div_br=flag)
            cases.append((f"{cname}__{ctx}", cname, "pointer", ctx, cdesc, b_ir, t_ir))

    # 6. Common vector types
    add_data("v2f16_var_var", "vector", "<2 x half> (var, var)", "<2 x half>", "%va", "%vb")
    add_data("v2f32_var_var", "vector", "<2 x float> (var, var)", "<2 x float>", "%va", "%vb")
    add_data("v4f32_var_var", "vector", "<4 x float> (var, var)", "<4 x float>", "%va", "%vb")
    add_data("v2i32_var_var", "vector", "<2 x i32> (var, var)", "<2 x i32>", "%va", "%vb")
    add_data("v4i32_var_var", "vector", "<4 x i32> (var, var)", "<4 x i32>", "%va", "%vb")
    add_data("v2f64_var_var", "vector", "<2 x double> (var, var)", "<2 x double>", "%va", "%vb")

    return cases


REMOTE_RUNNER = r'''#!/usr/bin/env python3
import concurrent.futures, difflib, json, os, re, subprocess, sys
from pathlib import Path

WORK = Path(sys.argv[1])
ROCM_LLVM = Path(sys.argv[2])
ARCH = "gfx906"

def parse_asm(s_path):
    txt = Path(s_path).read_text()
    instrs = []
    in_fn = False
    for ln in txt.splitlines():
        st = ln.strip()
        if st.startswith(".type") and "@function" in st:
            in_fn = True; continue
        if st.startswith(".Lfunc_end"):
            in_fn = False; continue
        if not in_fn or not st or st.startswith((";", ".")) or st.endswith(":"):
            continue
        code = st.split(";")[0].strip()
        if code:
            instrs.append(code)
    vgpr = max([int(x) for x in re.findall(r"\.amdhsa_next_free_vgpr\s+(\d+)", txt)] or [0])
    sgpr = max([int(x) for x in re.findall(r"\.amdhsa_next_free_sgpr\s+(\d+)", txt)] or [0])
    return instrs, vgpr, sgpr

def compile_ll(ll_path, tag_dir):
    o3 = tag_dir / (ll_path.stem + "_o3.ll")
    asm = tag_dir / (ll_path.stem + ".s")
    subprocess.run([str(ROCM_LLVM / "opt"), "-O3", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}",
                    str(ll_path), "-S", "-o", str(o3)], check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    subprocess.run([str(ROCM_LLVM / "llc"), "-O3", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}",
                    str(o3), "-o", str(asm)], check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return parse_asm(asm)

def run_one(meta):
    full_id = meta["full_id"]
    cdir = WORK / "cases" / full_id
    b_ins, b_v, b_s = compile_ll(cdir / "base.ll", cdir)
    t_ins, t_v, t_s = compile_ll(cdir / "targ.ll", cdir)
    # Opcode multiset diff (immune to regalloc renumbering!)
    from collections import Counter
    cb = Counter(x.split()[0] for x in b_ins)
    ct = Counter(x.split()[0] for x in t_ins)
    op_diff = {}
    for op in sorted(set(cb) | set(ct)):
        d = ct[op] - cb[op]
        if d != 0:
            op_diff[op] = d
    # Also compute instruction diff lines ignoring register numbers? Keep raw diff snippet too.
    diff_lines = list(difflib.unified_diff(b_ins, t_ins, fromfile="base", tofile="targ", n=0))
    return {
        **meta,
        "base_isa": len(b_ins), "targ_isa": len(t_ins),
        "delta_isa": len(t_ins) - len(b_ins),
        "base_vgpr": b_v, "targ_vgpr": t_v, "delta_vgpr": t_v - b_v,
        "base_sgpr": b_s, "targ_sgpr": t_s, "delta_sgpr": t_s - b_s,
        "op_diff": op_diff,
        "added_instrs": [ln[1:] for ln in diff_lines if ln.startswith("+") and not ln.startswith("+++")],
        "removed_instrs": [ln[1:] for ln in diff_lines if ln.startswith("-") and not ln.startswith("---")],
    }

def main():
    metas = json.loads((WORK / "manifest.json").read_text())
    with concurrent.futures.ThreadPoolExecutor(max_workers=12) as ex:
        res = list(ex.map(run_one, metas))
    (WORK / "results.json").write_text(json.dumps(res, indent=2))
    print(f"[z390] Compiled {len(res)} microbenchmark pairs cleanly.", flush=True)

if __name__ == "__main__":
    main()
'''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out-json", required=True)
    ap.add_argument("--work-dir", required=True, type=Path)
    ap.add_argument("--rocm-llvm-bin", type=Path, default=Path("/opt/rocm/llvm/bin"))
    ap.add_argument("--case", help="Run both contexts for one case name")
    args = ap.parse_args()

    cases = build_all_cases()
    if args.case:
        if not any(c[1] == args.case for c in cases):
            ap.error("unknown case")
        cases = [c for c in cases if c[1] in (args.case, "i32_var_var")]
    stage = args.work_dir.resolve()
    stage.mkdir(parents=True, exist_ok=True)

    metas = []
    for full_id, cid, grp, ctx, desc, b_ir, t_ir in cases:
        cdir = stage / "cases" / full_id
        cdir.mkdir(parents=True, exist_ok=True)
        (cdir / "base.ll").write_text(b_ir)
        (cdir / "targ.ll").write_text(t_ir)
        metas.append({"full_id": full_id, "cid": cid, "group": grp, "ctx": ctx, "desc": desc})

    (stage / "manifest.json").write_text(json.dumps(metas, indent=2))
    (stage / "run_z390.py").write_text(REMOTE_RUNNER)

    subprocess.run([sys.executable, str(stage / "run_z390.py"), str(stage),
                    str(args.rocm_llvm_bin.resolve())], check=True)
    Path(args.out_json).write_bytes((stage / "results.json").read_bytes())

    res = json.loads(Path(args.out_json).read_text())
    # Group straight vs in_div_br
    by_cid = {}
    for r in res:
        by_cid.setdefault(r["cid"], {})[r["ctx"]] = r

    ref_delta = by_cid["i32_var_var"]["straight"]["delta_isa"]
    print(f"\n=== gfx906 (ROCm 6.3.4 opt -O3 + llc -O3) Select Microbenchmark Results (ref i32_var_var = {ref_delta}) ===")
    print(f"{'Case':28s} {'Group':11s} {'Straight ΔISA':14s} {'InDivBr ΔISA':13s} {'σ(str)':7s} {'σ(div)':7s}  Opcode Diff (straight)")
    for cid, d in by_cid.items():
        rs = d["straight"]
        rd = d["in_div_br"]
        ss = rs["delta_isa"] / float(ref_delta) if ref_delta else 0.0
        sd = rd["delta_isa"] / float(ref_delta) if ref_delta else 0.0
        od = ", ".join(f"{k}:{v:+d}" for k, v in rs["op_diff"].items())
        ctx_diff = " [CTX-DIFF!]" if rs["delta_isa"] != rd["delta_isa"] else ""
        print(f"{cid:28s} {rs['group']:11s} {rs['delta_isa']:+4d} ({rs['base_isa']}->{rs['targ_isa']}) {rd['delta_isa']:+4d} ({rd['base_isa']}->{rd['targ_isa']})  {ss:6.2f}  {sd:6.2f}  {od}{ctx_diff}")


if __name__ == "__main__":
    main()
