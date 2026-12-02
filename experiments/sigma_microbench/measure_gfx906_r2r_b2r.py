#!/usr/bin/env python3
"""
Empirical gfx906 (ROCm 6.3.4) microbenchmark suite for R2R & B2R overhead terms:
  1. r2r.flip.cond (`xor i1 %c, true`):
       - cL and cR use distinct predicates (sgt 0 vs eq 5) so select i1(var,var)
         is NOT folded into select(i32)+icmp in baseline.
       - Tests:
           a) single-use icmp cR (backend can invert v_cmp_eq -> v_cmp_ne -> +0!)
           b) multi-use icmp cR (cannot invert in-place -> +1 s_xor_b64 or v_cmp!)
           c) non-icmp i1 cR (`trunc i32 %rv to i1`) feeding select i1(var,var)
           d) same cond (`select i1 %div, %c, !%c`) -> s_xor_b64 (+1 vs 0)
  2. B2R SafeRMWStores (`rr.redun.load` + `rr.store.sel` + `store` on AS=5 static alloca):
       - true scratch-resident ([64 x i32] / [64 x i64], stays in scratch buffer_load/store)
       - SROA-promoted ([4 x i32] / [4 x i64], promoted to VGPRs -> v_cndmask)
  3. B2R ExtraCondBr (`select i1 %div, %inner_c, true` -> non-if-converted `br i1`):
       - both arms contain global stores + heavy compute so branch is NOT if-converted
       - isolates exact marginal ISA of adding `select i1 %div, %inner_c, true` on a real branch
  4. B2R ExtraBlocks (empty replicated block merged with pure block):
       - confirms whether an extra empty/unconditional block generates any gfx906 ISA (+0)
  5. Divergent branch structure baseline check (non-if-converted 1-way and 2-way branches):
       - confirms EXEC-mask + branch overhead (~4 for 1-way, ~7 for 2-way)
  6. Complete minimal B2R end-to-end example (before vs after B2R) with full gfx906 asm.
"""

import argparse
import difflib
import json
import os
import re
import shutil
import subprocess
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent

HEADER = """target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
attributes #0 = { nounwind readnone speculatable willreturn }
"""


def extract_kernel_instructions(asm_text):
    insts = []
    in_fn = False
    for raw in asm_text.splitlines():
        line = raw.strip()
        if not line:
            continue
        if re.match(r"^[a-zA-Z0-9_.$]+:\s*(;.*)?$", line):
            lbl = line.split(":")[0]
            if lbl == "bench":
                in_fn = True
                continue
            elif in_fn and lbl.startswith(".Lfunc_end"):
                break
            elif in_fn and lbl.startswith(".LBB"):
                insts.append(f"{lbl}:")
                continue
        if not in_fn:
            continue
        if line.startswith(".") or line.startswith(";"):
            continue
        code = line.split(";")[0].strip()
        if not code:
            continue
        insts.append(code)
    return insts


def count_real_insts(insts):
    return sum(1 for x in insts if not x.endswith(":"))


def build_cases():
    cases = {}

    # ------------------------------------------------------------------
    # 1. r2r.flip.cond (`xor i1 %cR, true`) with real non-if-converted branch
    # ------------------------------------------------------------------
    def make_flip_br(mode, with_flip):
        # mode: "icmp_singleuse", "icmp_multiuse", "trunc_multiuse"
        if mode == "trunc_multiuse":
            cr_def = "  %cR = trunc i32 %rv to i1\n"
            cr_anc = (
                "  %anc2 = select i1 %cR, i32 %lv, i32 %rv\n"
                "  %pa2 = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 1024\n"
                "  store i32 %anc2, i32 addrspace(1)* %pa2, align 4\n"
            )
        elif mode == "icmp_multiuse":
            cr_def = "  %cR = icmp eq i32 %rv, 5\n"
            cr_anc = (
                "  %anc2 = select i1 %cR, i32 %lv, i32 %rv\n"
                "  %pa2 = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 1024\n"
                "  store i32 %anc2, i32 addrspace(1)* %pa2, align 4\n"
            )
        else:
            cr_def = "  %cR = icmp eq i32 %rv, 5\n"
            cr_anc = ""

        flip_line = "  %cR_use = xor i1 %cR, true\n" if with_flip else ""
        cR_tok = "%cR_use" if with_flip else "%cR"
        return HEADER + f"""
define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inDiv,
    i32 addrspace(1)* noalias readonly %inL,
    i32 addrspace(1)* noalias readonly %inR,
    i32 addrspace(1)* noalias writeonly %outT,
    i32 addrspace(1)* noalias writeonly %outF,
    i32 addrspace(1)* noalias writeonly %outAnc,
    i32 %x0, i32 %y0) {{
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %tid64 = zext i32 %tid to i64
  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64
  %dv = load i32, i32 addrspace(1)* %pd, align 4
  %div = icmp sgt i32 %dv, 0
  %anc = select i1 %div, i32 %x0, i32 %y0
  %pa = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64
  store i32 %anc, i32 addrspace(1)* %pa, align 4
  %pl = getelementptr inbounds i32, i32 addrspace(1)* %inL, i64 %tid64
  %lv = load i32, i32 addrspace(1)* %pl, align 4
  %cL = icmp sgt i32 %lv, 0
  %pr = getelementptr inbounds i32, i32 addrspace(1)* %inR, i64 %tid64
  %rv = load i32, i32 addrspace(1)* %pr, align 4
{cr_def}{cr_anc}{flip_line}  %mcond = select i1 %div, i1 %cL, i1 {cR_tok}
  br i1 %mcond, label %then, label %else
then:
  %t1 = sdiv i32 %lv, %dv
  %pt = getelementptr inbounds i32, i32 addrspace(1)* %outT, i64 %tid64
  store i32 %t1, i32 addrspace(1)* %pt, align 4
  br label %exit
else:
  %f1 = sdiv i32 %rv, %dv
  %pf = getelementptr inbounds i32, i32 addrspace(1)* %outF, i64 %tid64
  store i32 %f1, i32 addrspace(1)* %pf, align 4
  br label %exit
exit:
  ret void
}}
"""
    for m in ("icmp_singleuse", "icmp_multiuse", "trunc_multiuse"):
        cases[f"r2r_flip_{m}"] = (make_flip_br(m, False), make_flip_br(m, True))

    def make_flip_same_cond(with_flip):
        body = (
            "  %not_c = xor i1 %cL, true\n  %mcond = select i1 %div, i1 %cL, i1 %not_c\n"
            if with_flip
            else "  %mcond = add i1 %cL, false\n"
        )
        return HEADER + f"""
define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inDiv,
    i32 addrspace(1)* noalias readonly %inL,
    i32 addrspace(1)* noalias writeonly %outT,
    i32 addrspace(1)* noalias writeonly %outF,
    i32 addrspace(1)* noalias writeonly %outAnc,
    i32 %x0, i32 %y0) {{
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %tid64 = zext i32 %tid to i64
  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64
  %dv = load i32, i32 addrspace(1)* %pd, align 4
  %div = icmp sgt i32 %dv, 0
  %anc = select i1 %div, i32 %x0, i32 %y0
  %pa = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64
  store i32 %anc, i32 addrspace(1)* %pa, align 4
  %pl = getelementptr inbounds i32, i32 addrspace(1)* %inL, i64 %tid64
  %lv = load i32, i32 addrspace(1)* %pl, align 4
  %cL = icmp sgt i32 %lv, 0
{body}  br i1 %mcond, label %then, label %else
then:
  %t1 = sdiv i32 %lv, %dv
  %pt = getelementptr inbounds i32, i32 addrspace(1)* %outT, i64 %tid64
  store i32 %t1, i32 addrspace(1)* %pt, align 4
  br label %exit
else:
  %f1 = sdiv i32 %dv, %lv
  %pf = getelementptr inbounds i32, i32 addrspace(1)* %outF, i64 %tid64
  store i32 %f1, i32 addrspace(1)* %pf, align 4
  br label %exit
exit:
  ret void
}}
"""
    cases["r2r_flip_same_cond_realbr"] = (make_flip_same_cond(False), make_flip_same_cond(True))

    # ------------------------------------------------------------------
    # 2. B2R SafeRMWStores: TRUE scratch-resident ([64 x T] alloca) vs SROA ([4 x T])
    # ------------------------------------------------------------------
    def make_true_scratch_rmw(ty, with_rmw):
        align = 4 if ty == "i32" else 8
        # Initialize via a dynamic-index store first so SROA/DSE cannot eliminate or promote [64 x T]!
        if with_rmw:
            store_seq = (
                f"  %old = load {ty}, {ty} addrspace(5)* %p7, align {align}\n"
                f"  %sv = select i1 %div, {ty} %old, {ty} %nv\n"
                f"  store {ty} %sv, {ty} addrspace(5)* %p7, align {align}\n"
            )
        else:
            store_seq = f"  store {ty} %nv, {ty} addrspace(5)* %p7, align {align}\n"
        return HEADER + f"""
define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inDiv,
    {ty} addrspace(1)* noalias readonly %inInit,
    {ty} addrspace(1)* noalias readonly %inNew,
    {ty} addrspace(1)* noalias writeonly %outR,
    i32 addrspace(1)* noalias writeonly %outAnc,
    i32 %x0, i32 %y0) {{
entry:
  %arr = alloca [64 x {ty}], align 16, addrspace(5)
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %tid64 = zext i32 %tid to i64
  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64
  %dv = load i32, i32 addrspace(1)* %pd, align 4
  %div = icmp sgt i32 %dv, 0
  %anc = select i1 %div, i32 %x0, i32 %y0
  %pa = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64
  store i32 %anc, i32 addrspace(1)* %pa, align 4
  %pi = getelementptr inbounds {ty}, {ty} addrspace(1)* %inInit, i64 %tid64
  %iv = load {ty}, {ty} addrspace(1)* %pi, align {align}
  %pn = getelementptr inbounds {ty}, {ty} addrspace(1)* %inNew, i64 %tid64
  %nv = load {ty}, {ty} addrspace(1)* %pn, align {align}
  %idx_w = and i32 %dv, 63
  %pw = getelementptr inbounds [64 x {ty}], [64 x {ty}] addrspace(5)* %arr, i32 0, i32 %idx_w
  store {ty} %iv, {ty} addrspace(5)* %pw, align {align}
  %p7 = getelementptr inbounds [64 x {ty}], [64 x {ty}] addrspace(5)* %arr, i32 0, i32 7
{store_seq}  %idx_r = and i32 %x0, 63
  %pr = getelementptr inbounds [64 x {ty}], [64 x {ty}] addrspace(5)* %arr, i32 0, i32 %idx_r
  %res = load {ty}, {ty} addrspace(5)* %pr, align {align}
  %po = getelementptr inbounds {ty}, {ty} addrspace(1)* %outR, i64 %tid64
  store {ty} %res, {ty} addrspace(1)* %po, align {align}
  ret void
}}
"""
    cases["b2r_safe_rmw_true_scratch_i32"] = (make_true_scratch_rmw("i32", False), make_true_scratch_rmw("i32", True))
    cases["b2r_safe_rmw_true_scratch_i64"] = (make_true_scratch_rmw("i64", False), make_true_scratch_rmw("i64", True))

    # ------------------------------------------------------------------
    # 3. B2R ExtraCondBr on a REAL non-if-converted branch
    # ------------------------------------------------------------------
    def make_real_extra_cond_br(with_sel_const):
        cond_code = (
            "  %mcond = select i1 %div, i1 true, i1 %ic\n"
            if with_sel_const
            else "  %mcond = add i1 %ic, false\n"
        )
        return HEADER + f"""
define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inDiv,
    i32 addrspace(1)* noalias readonly %inC,
    i32 addrspace(1)* noalias writeonly %outT,
    i32 addrspace(1)* noalias writeonly %outF,
    i32 addrspace(1)* noalias writeonly %outAnc,
    i32 %x0, i32 %y0) {{
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %tid64 = zext i32 %tid to i64
  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64
  %dv = load i32, i32 addrspace(1)* %pd, align 4
  %div = icmp sgt i32 %dv, 0
  %anc = select i1 %div, i32 %x0, i32 %y0
  %pa = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64
  store i32 %anc, i32 addrspace(1)* %pa, align 4
  %pc = getelementptr inbounds i32, i32 addrspace(1)* %inC, i64 %tid64
  %cv = load i32, i32 addrspace(1)* %pc, align 4
  %ic = icmp sgt i32 %cv, 0
{cond_code}  br i1 %mcond, label %then, label %else
then:
  %t1 = sdiv i32 %cv, %dv
  %pt = getelementptr inbounds i32, i32 addrspace(1)* %outT, i64 %tid64
  store i32 %t1, i32 addrspace(1)* %pt, align 4
  br label %exit
else:
  %f1 = sdiv i32 %dv, %cv
  %pf = getelementptr inbounds i32, i32 addrspace(1)* %outF, i64 %tid64
  store i32 %f1, i32 addrspace(1)* %pf, align 4
  br label %exit
exit:
  ret void
}}
"""
    cases["b2r_extra_cond_br_realbr"] = (make_real_extra_cond_br(False), make_real_extra_cond_br(True))

    # ------------------------------------------------------------------
    # 4. Real non-if-converted 1-way and 2-way divergent branch cost (kappa1, kappa2)
    # ------------------------------------------------------------------
    def make_real_branch_cost(kind):
        if kind == "none":
            body = """  %t1 = sdiv i32 %av, %bv
  %p1 = getelementptr inbounds i32, i32 addrspace(1)* %out1, i64 %tid64
  store i32 %t1, i32 addrspace(1)* %p1, align 4
  %f1 = sdiv i32 %bv, %av
  %p2 = getelementptr inbounds i32, i32 addrspace(1)* %out2, i64 %tid64
  store i32 %f1, i32 addrspace(1)* %p2, align 4
  ret void"""
        elif kind == "1way":
            body = """  br i1 %div, label %then, label %after
then:
  %t1 = sdiv i32 %av, %bv
  %p1 = getelementptr inbounds i32, i32 addrspace(1)* %out1, i64 %tid64
  store i32 %t1, i32 addrspace(1)* %p1, align 4
  br label %after
after:
  %f1 = sdiv i32 %bv, %av
  %p2 = getelementptr inbounds i32, i32 addrspace(1)* %out2, i64 %tid64
  store i32 %f1, i32 addrspace(1)* %p2, align 4
  ret void"""
        else:
            body = """  br i1 %div, label %then, label %else
then:
  %t1 = sdiv i32 %av, %bv
  %p1 = getelementptr inbounds i32, i32 addrspace(1)* %out1, i64 %tid64
  store i32 %t1, i32 addrspace(1)* %p1, align 4
  br label %after
else:
  %f1 = sdiv i32 %bv, %av
  %p2 = getelementptr inbounds i32, i32 addrspace(1)* %out2, i64 %tid64
  store i32 %f1, i32 addrspace(1)* %p2, align 4
  br label %after
after:
  ret void"""
        return HEADER + f"""
define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inDiv,
    i32 addrspace(1)* noalias readonly %inA,
    i32 addrspace(1)* noalias readonly %inB,
    i32 addrspace(1)* noalias writeonly %out1,
    i32 addrspace(1)* noalias writeonly %out2,
    i32 addrspace(1)* noalias writeonly %outAnc,
    i32 %x0, i32 %y0) {{
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %tid64 = zext i32 %tid to i64
  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64
  %dv = load i32, i32 addrspace(1)* %pd, align 4
  %div = icmp sgt i32 %dv, 0
  %anc = select i1 %div, i32 %x0, i32 %y0
  %pa = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64
  store i32 %anc, i32 addrspace(1)* %pa, align 4
  %pA = getelementptr inbounds i32, i32 addrspace(1)* %inA, i64 %tid64
  %av = load i32, i32 addrspace(1)* %pA, align 4
  %pB = getelementptr inbounds i32, i32 addrspace(1)* %inB, i64 %tid64
  %bv = load i32, i32 addrspace(1)* %pB, align 4
{body}
}}
"""
    cases["branch_1way_real"] = (make_real_branch_cost("none"), make_real_branch_cost("1way"))
    cases["branch_2way_real"] = (make_real_branch_cost("none"), make_real_branch_cost("2way"))

    # ------------------------------------------------------------------
    # 5. Complete Minimal B2R End-to-End Example (with true scratch [64 x i32] RMW!)
    # ------------------------------------------------------------------
    b2r_e2e_before = HEADER + """
define amdgpu_kernel void @bench(
    i32 addrspace(1)* noalias readonly %inDiv,
    i32 addrspace(1)* noalias readonly %inInner,
    float addrspace(1)* noalias readonly %inA,
    float addrspace(1)* noalias readonly %inB,
    float addrspace(1)* noalias writeonly %outM,
    i32 addrspace(1)* noalias writeonly %outSide,
    i32 addrspace(1)* noalias writeonly %outOther,
    i32 addrspace(1)* noalias writeonly %outScratch,
    i32 %ridx) {
entry:
  %arr = alloca [64 x i32], align 16, addrspace(5)
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %tid64 = zext i32 %tid to i64
  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64
  %dv = load i32, i32 addrspace(1)* %pd, align 4
  %pi = getelementptr inbounds i32, i32 addrspace(1)* %inInner, i64 %tid64
  %iv = load i32, i32 addrspace(1)* %pi, align 4
  %pa = getelementptr inbounds float, float addrspace(1)* %inA, i64 %tid64
  %av = load float, float addrspace(1)* %pa, align 4
  %pb = getelementptr inbounds float, float addrspace(1)* %inB, i64 %tid64
  %bv = load float, float addrspace(1)* %pb, align 4
  %widx = and i32 %dv, 63
  %sw = getelementptr inbounds [64 x i32], [64 x i32] addrspace(5)* %arr, i32 0, i32 %widx
  store i32 %dv, i32 addrspace(5)* %sw, align 4
  %s7 = getelementptr inbounds [64 x i32], [64 x i32] addrspace(5)* %arr, i32 0, i32 7
  %div = icmp sgt i32 %dv, 0
  br i1 %div, label %left_exp, label %r_entry

left_exp:
  %la1 = fmul float %av, %bv
  %la2 = fadd float %la1, %av
  %la3 = fdiv float %la2, %bv
  %pmL = getelementptr inbounds float, float addrspace(1)* %outM, i64 %tid64
  store float %la3, float addrspace(1)* %pmL, align 4
  br label %exit

r_entry:
  %ps = getelementptr inbounds i32, i32 addrspace(1)* %outSide, i64 %tid64
  store i32 %iv, i32 addrspace(1)* %ps, align 4
  %nv = add nsw i32 %iv, 7
  store i32 %nv, i32 addrspace(5)* %s7, align 4
  %ic = icmp sgt i32 %iv, 0
  br i1 %ic, label %r_match, label %r_other

r_match:
  %ra1 = fmul float %bv, %av
  %ra2 = fadd float %ra1, %bv
  %ra3 = fdiv float %ra2, %av
  %pmR = getelementptr inbounds float, float addrspace(1)* %outM, i64 %tid64
  store float %ra3, float addrspace(1)* %pmR, align 4
  br label %r_exit

r_other:
  %po = getelementptr inbounds i32, i32 addrspace(1)* %outOther, i64 %tid64
  store i32 %dv, i32 addrspace(1)* %po, align 4
  br label %r_exit

r_exit:
  br label %exit

exit:
  %dyn = and i32 %ridx, 63
  %pdyn = getelementptr inbounds [64 x i32], [64 x i32] addrspace(5)* %arr, i32 0, i32 %dyn
  %sv = load i32, i32 addrspace(5)* %pdyn, align 4
  %psc = getelementptr inbounds i32, i32 addrspace(1)* %outScratch, i64 %tid64
  store i32 %sv, i32 addrspace(1)* %psc, align 4
  ret void
}
"""
    cases["b2r_minimal_real_opt"] = (b2r_e2e_before, None)  # targ generated by our opt -cfmelder!

    return cases


def compile_on_z390(cases, opt_bin, host="z390"):
    work = Path("/tmp/u1c_r2r_b2r_microbench")
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)

    for name, (base_ir, targ_ir) in cases.items():
        base_path = work / f"{name}__base.ll"
        targ_path = work / f"{name}__targ.ll"
        base_path.write_text(base_ir)
        if targ_ir is None:
            # Run our own opt -cfmelder to produce the genuine B2R IR!
            cmd = [
                opt_bin, "-S", "-cfmelder", "-cfmelder-b2b-mode=ddg",
                "-darm-region-tree-dp", "-darm-use-builtin-ilp",
                "-darm-skip-uniform-branch",
                str(base_path), "-o", str(targ_path)
            ]
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode != 0:
                raise RuntimeError(f"opt failed: {r.stderr}")
            print(f"[Generated {name}__targ.ll via our opt -cfmelder]\n{r.stderr[:400]}")
        else:
            targ_path.write_text(targ_ir)

    remote_script = r"""
set -e
rm -rf /tmp/u1c_r2r_b2r_microbench
mkdir -p /tmp/u1c_r2r_b2r_microbench
cd /tmp/u1c_r2r_b2r_microbench
tar -xf -
for f in *.ll; do
  b="${f%.ll}"
  /opt/rocm/llvm/bin/opt -O3 -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906 "$f" -o "${b}.bc"
  /opt/rocm/llvm/bin/llc -O3 -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906 "${b}.bc" -o "${b}.s"
done
tar -cf - *.s
"""
    env = os.environ.copy()
    env["COPYFILE_DISABLE"] = "1"
    tar_in = subprocess.run(
        ["tar", "--no-xattrs", "-C", str(work), "-cf", "-", "."],
        capture_output=True, check=True, env=env
    )
    res = subprocess.run(
        ["ssh", host, remote_script],
        input=tar_in.stdout, capture_output=True, check=True
    )
    out_dir = work / "asm"
    out_dir.mkdir()
    subprocess.run(["tar", "-C", str(out_dir), "-xf", "-"], input=res.stdout, check=True)

    results = {}
    for name in cases:
        base_s = (out_dir / f"{name}__base.s").read_text()
        targ_s = (out_dir / f"{name}__targ.s").read_text()
        bi = extract_kernel_instructions(base_s)
        ti = extract_kernel_instructions(targ_s)
        bc = count_real_insts(bi)
        tc = count_real_insts(ti)
        diff = list(difflib.unified_diff(bi, ti, fromfile="base", tofile="targ", lineterm="", n=3))
        results[name] = {
            "base_isa": bc,
            "targ_isa": tc,
            "delta_isa": tc - bc,
            "base_insts": bi,
            "targ_insts": ti,
            "diff": diff,
        }
    return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="z390")
    ap.add_argument("--opt", default="/Users/chh/.gemini/antigravity/scratch/cgo22ae-darm-code/build/bin/opt")
    ap.add_argument("--out", default=str(SCRIPT_DIR / "gfx906_r2r_b2r_results.json"))
    args = ap.parse_args()

    cases = build_cases()
    results = compile_on_z390(cases, args.opt, args.host)
    Path(args.out).write_text(json.dumps(results, indent=2))

    print(f"\n{'Case':<34} {'Base':>5} {'Targ':>5} {'Delta':>6}")
    print("-" * 56)
    for name, r in results.items():
        print(f"{name:<34} {r['base_isa']:>5} {r['targ_isa']:>5} {r['delta_isa']:>+6}")
    print("\n--- Detailed Diffs ---")
    for name, r in results.items():
        print(f"\n=== {name} (base={r['base_isa']}, targ={r['targ_isa']}, delta={r['delta_isa']:+d}) ===")
        for line in r["diff"]:
            print("  " + line)


if __name__ == "__main__":
    main()
