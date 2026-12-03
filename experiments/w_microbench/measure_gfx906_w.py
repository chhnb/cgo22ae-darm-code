#!/usr/bin/env python3
"""
Empirical gfx906 (ROCm 6.3.4) instruction-lowering microbenchmark suite for W.

Follows the exact methodology of `experiments/sigma_microbench/measure_gfx906_sigma.py`:
  - Matched (baseline, target) minimal AMDGCN LLVM IR kernels for every
    instruction category and type;
  - Every case measured BOTH outside a divergent branch (`straight`) AND
    inside a divergent branch (`in_div_br`);
  - Compiled on z390 using the exact ROCm 6.3.4 backend pipeline:
      /opt/rocm/llvm/bin/opt -O3 -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906
      /opt/rocm/llvm/bin/llc -O3 -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906
    (with ocml.bc + oclc_*.bc linked via llvm-link for OCML math libcalls);
  - Reports exact marginal ISA instructions (`ISA(target) - ISA(baseline)`),
    `delta_no_waitcnt` (excluding `s_waitcnt`/`s_nop` scheduling artifacts),
    opcode multiset diff (`op_diff`), AMDGPU TTI (LLVM 11 & ROCm 6.3.4, both
    `code-size` and `throughput`), and current v4.0 `W` for side-by-side audit.
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
LOCAL_OPT = "/Users/chh/.gemini/antigravity/scratch/cgo22ae-darm-code/build/bin/opt"

DL_ROCM = (
    'target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-'
    'p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-'
    'v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-G1-ni:7"\n'
    'target triple = "amdgcn-amd-amdhsa"\n'
)

COMMON_DECLS = (
    "declare i32 @llvm.amdgcn.workitem.id.x() #0\n"
    "attributes #0 = { nounwind readnone speculatable willreturn }\n"
)


def div_prefix(in_div_br):
    if not in_div_br:
        return []
    return [
        "  %pd = getelementptr inbounds i32, i32 addrspace(1)* %inDiv, i64 %tid64",
        "  %dv = load i32, i32 addrspace(1)* %pd, align 4",
        "  %div_br = icmp sgt i32 %dv, 0",
        "  br i1 %div_br, label %then, label %exit",
        "then:",
    ]


def div_suffix(in_div_br):
    if not in_div_br:
        return ["  ret void"]
    return ["  br label %exit", "exit:", "  ret void"]


def wrap_kernel(args_str, body_lines, extra_decls="", globals_str=""):
    return (
        DL_ROCM
        + globals_str
        + COMMON_DECLS
        + extra_decls
        + f"define amdgpu_kernel void @bench(\n    {args_str}) {{\n"
        + "entry:\n"
        + "  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()\n"
        + "  %tid64 = zext i32 %tid to i64\n"
        + "\n".join(body_lines)
        + "\n}\n"
    )


def type_info(ty):
    """Return (align, comb_op, elem_ty, is_fp, slots)."""
    if ty == "i1":
        return (1, "xor", "i1", False, 1)
    if ty == "i8":
        return (1, "add", "i8", False, 1)
    if ty == "i32":
        return (4, "add", "i32", False, 1)
    if ty == "i64":
        return (8, "add", "i64", False, 2)
    if ty == "half":
        return (2, "fadd", "half", True, 1)
    if ty == "float":
        return (4, "fadd", "float", True, 1)
    if ty == "double":
        return (8, "fadd", "double", True, 2)
    if ty == "<2 x float>":
        return (8, "fadd", "<2 x float>", True, 2)
    if ty == "<4 x float>":
        return (16, "fadd", "<4 x float>", True, 4)
    raise ValueError(ty)


# ---------------------------------------------------------------------------
# 1. Load / Store across address spaces (1=global, 0=flat, 3=LDS, 5=scratch, 4=constant)
# ---------------------------------------------------------------------------
def make_load_case(as_num, ty, in_div_br=False):
    align, comb_op, _, _, _ = type_info(ty)
    pty = f"{ty} addrspace({as_num})*"
    ptr_int = "i32" if as_num in (3, 5) else "i64"
    g_decl = ""
    if as_num == 3:
        g_decl = f"@lds_a = internal addrspace(3) global [256 x {ty}] undef, align {align}\n"
        g_decl += f"@lds_b = internal addrspace(3) global [256 x {ty}] undef, align {align}\n"
    elif as_num == 0:
        g_decl = f"@lds_f = internal addrspace(3) global [256 x {ty}] undef, align {align}\n"

    def build(is_target):
        lines = list(div_prefix(in_div_br))
        # Load %vi (fallback value) and anchor it so it's never dead in target
        lines.append(f"  %pi = getelementptr inbounds {ty}, {ty} addrspace(1)* %inInit, i64 %tid64")
        lines.append(f"  %vi = load {ty}, {ty} addrspace(1)* %pi, align {align}")
        lines.append(f"  %psi = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkInit, i64 %tid64")
        lines.append(f"  store {ty} %vi, {ty} addrspace(1)* %psi, align {align}")
        # Load %v0 from global %inA (always present so comb_op exists in both)
        lines.append(f"  %p0 = getelementptr inbounds {ty}, {ty} addrspace(1)* %inA, i64 %tid64")
        lines.append(f"  %v0 = load {ty}, {ty} addrspace(1)* %p0, align {align}")

        if as_num == 5:
            # Scratch/private alloca indexed by 3 independent runtime indices
            # so opt -O3 cannot store-to-load forward %pb.
            lines.append(f"  %arr = alloca [32 x {ty}], align {align}, addrspace(5)")
            lines.append("  %pix1 = getelementptr inbounds i32, i32 addrspace(1)* %inIdx, i64 %tid64")
            lines.append("  %ix1 = load i32, i32 addrspace(1)* %pix1, align 4")
            lines.append("  %pix2 = getelementptr inbounds i32, i32 addrspace(1)* %inIdx2, i64 %tid64")
            lines.append("  %ix2 = load i32, i32 addrspace(1)* %pix2, align 4")
            lines.append("  %pix3 = getelementptr inbounds i32, i32 addrspace(1)* %inIdx3, i64 %tid64")
            lines.append("  %ix3 = load i32, i32 addrspace(1)* %pix3, align 4")
            lines.append(f"  %ps0 = getelementptr inbounds [32 x {ty}], [32 x {ty}] addrspace(5)* %arr, i32 0, i32 %ix1")
            lines.append(f"  store {ty} %v0, {ty} addrspace(5)* %ps0, align {align}")
            lines.append(f"  %ps1 = getelementptr inbounds [32 x {ty}], [32 x {ty}] addrspace(5)* %arr, i32 0, i32 %ix2")
            lines.append(f"  store {ty} %vi, {ty} addrspace(5)* %ps1, align {align}")
            lines.append(f"  %pb = getelementptr inbounds [32 x {ty}], [32 x {ty}] addrspace(5)* %arr, i32 0, i32 %ix3")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i32")
            lines.append("  %psp = getelementptr inbounds i32, i32 addrspace(1)* %sinkPtr32, i64 %tid64")
            lines.append("  store i32 %pbi, i32 addrspace(1)* %psp, align 4")
            lines.append(f"  %keep = load {ty}, {ty} addrspace(5)* %ps0, align {align}")
            lines.append(f"  %psk = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkKeep, i64 %tid64")
            lines.append(f"  store {ty} %keep, {ty} addrspace(1)* %psk, align {align}")
        elif as_num == 3:
            lines.append("  %pix1 = getelementptr inbounds i32, i32 addrspace(1)* %inIdx, i64 %tid64")
            lines.append("  %ix1 = load i32, i32 addrspace(1)* %pix1, align 4")
            lines.append(f"  %pb = getelementptr inbounds [256 x {ty}], [256 x {ty}] addrspace(3)* @lds_b, i32 0, i32 %ix1")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i32")
            lines.append("  %psp = getelementptr inbounds i32, i32 addrspace(1)* %sinkPtr32, i64 %tid64")
            lines.append("  store i32 %pbi, i32 addrspace(1)* %psp, align 4")
        elif as_num == 4:
            # Constant addrspace(4): uniform scalar index %uIdx -> SMEM s_load
            lines.append("  %u64 = zext i32 %uIdx to i64")
            lines.append(f"  %pb = getelementptr inbounds {ty}, {pty} %inSrc, i64 %u64")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i64")
            lines.append("  %psp = getelementptr inbounds i64, i64 addrspace(1)* %sinkPtr64, i64 %tid64")
            lines.append("  store i64 %pbi, i64 addrspace(1)* %psp, align 8")
        elif as_num == 0:
            # True generic/flat pointer: runtime select between global and LDS addrspacecast
            # so InferAddressSpaces cannot collapse it to global.
            lines.append("  %pix1 = getelementptr inbounds i32, i32 addrspace(1)* %inIdx, i64 %tid64")
            lines.append("  %ix1 = load i32, i32 addrspace(1)* %pix1, align 4")
            lines.append("  %is_g = icmp sgt i32 %ix1, 0")
            lines.append(f"  %pg1 = getelementptr inbounds {ty}, {ty} addrspace(1)* %inSrcG, i64 %tid64")
            lines.append(f"  %pg0 = addrspacecast {ty} addrspace(1)* %pg1 to {ty} addrspace(0)*")
            lines.append(f"  %pl3 = getelementptr inbounds [256 x {ty}], [256 x {ty}] addrspace(3)* @lds_f, i32 0, i32 %ix1")
            lines.append(f"  %pl0 = addrspacecast {ty} addrspace(3)* %pl3 to {ty} addrspace(0)*")
            lines.append(f"  %pb = select i1 %is_g, {ty} addrspace(0)* %pg0, {ty} addrspace(0)* %pl0")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i64")
            lines.append("  %psp = getelementptr inbounds i64, i64 addrspace(1)* %sinkPtr64, i64 %tid64")
            lines.append("  store i64 %pbi, i64 addrspace(1)* %psp, align 8")
        else:
            # Global (1)
            lines.append(f"  %pb = getelementptr inbounds {ty}, {pty} %inSrc, i64 %tid64")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i64")
            lines.append("  %psp = getelementptr inbounds i64, i64 addrspace(1)* %sinkPtr64, i64 %tid64")
            lines.append("  store i64 %pbi, i64 addrspace(1)* %psp, align 8")

        if is_target:
            lines.append(f"  %res = load {ty}, {pty} %pb, align {align}")
            rhs = "%res"
        else:
            rhs = "%vi"

        lines.append(f"  %acc = {comb_op} {ty} %v0, {rhs}")
        lines.append(f"  %po = getelementptr inbounds {ty}, {ty} addrspace(1)* %outR, i64 %tid64")
        lines.append(f"  store {ty} %acc, {ty} addrspace(1)* %po, align {align}")
        lines.extend(div_suffix(in_div_br))
        return lines

    src_arg = f"{pty} %inSrc, " if as_num in (1, 4) else (f"{ty} addrspace(1)* %inSrcG, " if as_num == 0 else "")
    args = (
        f"i32 addrspace(1)* noalias readonly %inDiv, "
        f"i32 addrspace(1)* noalias readonly %inIdx, "
        f"i32 addrspace(1)* noalias readonly %inIdx2, "
        f"i32 addrspace(1)* noalias readonly %inIdx3, "
        f"{src_arg}"
        f"{ty} addrspace(1)* noalias readonly %inA, "
        f"{ty} addrspace(1)* noalias readonly %inInit, "
        f"{ty} addrspace(1)* noalias writeonly %outR, "
        f"{ty} addrspace(1)* noalias writeonly %sinkInit, "
        f"{ty} addrspace(1)* noalias writeonly %sinkKeep, "
        f"i32 addrspace(1)* noalias writeonly %sinkPtr32, "
        f"i64 addrspace(1)* noalias writeonly %sinkPtr64, "
        f"i32 %uIdx"
    )
    return (
        wrap_kernel(args, build(False), globals_str=g_decl),
        wrap_kernel(args, build(True), globals_str=g_decl),
        "%res = load ",
    )


def make_store_case(as_num, ty, in_div_br=False):
    align, _, _, _, _ = type_info(ty)
    pty = f"{ty} addrspace({as_num})*"
    g_decl = ""
    if as_num in (0, 3):
        g_decl = f"@lds_s = internal addrspace(3) global [256 x {ty}] undef, align {align}\n"

    def build(is_target):
        lines = list(div_prefix(in_div_br))
        lines.append(f"  %p0 = getelementptr inbounds {ty}, {ty} addrspace(1)* %inA, i64 %tid64")
        lines.append(f"  %v0 = load {ty}, {ty} addrspace(1)* %p0, align {align}")
        lines.append(f"  %po = getelementptr inbounds {ty}, {ty} addrspace(1)* %outR, i64 %tid64")
        lines.append(f"  store {ty} %v0, {ty} addrspace(1)* %po, align {align}")

        if as_num == 5:
            lines.append(f"  %arr = alloca [32 x {ty}], align {align}, addrspace(5)")
            lines.append("  %pix1 = getelementptr inbounds i32, i32 addrspace(1)* %inIdx, i64 %tid64")
            lines.append("  %ix1 = load i32, i32 addrspace(1)* %pix1, align 4")
            lines.append("  %ix2 = add i32 %ix1, 1")
            lines.append(f"  %ps0 = getelementptr inbounds [32 x {ty}], [32 x {ty}] addrspace(5)* %arr, i32 0, i32 %ix1")
            lines.append(f"  store {ty} %v0, {ty} addrspace(5)* %ps0, align {align}")
            lines.append(f"  %pb = getelementptr inbounds [32 x {ty}], [32 x {ty}] addrspace(5)* %arr, i32 0, i32 %ix2")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i32")
            lines.append("  %psp = getelementptr inbounds i32, i32 addrspace(1)* %sinkPtr32, i64 %tid64")
            lines.append("  store i32 %pbi, i32 addrspace(1)* %psp, align 4")
            if is_target:
                lines.append(f"  store {ty} %v0, {pty} %pb, align {align}")
            # Read back dynamic index %ixRead so scratch stores cannot be DCE'd
            lines.append("  %pixr = getelementptr inbounds i32, i32 addrspace(1)* %inIdxR, i64 %tid64")
            lines.append("  %ixr = load i32, i32 addrspace(1)* %pixr, align 4")
            lines.append(f"  %pr = getelementptr inbounds [32 x {ty}], [32 x {ty}] addrspace(5)* %arr, i32 0, i32 %ixr")
            lines.append(f"  %vr = load {ty}, {ty} addrspace(5)* %pr, align {align}")
            lines.append(f"  %pkr = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkKeep, i64 %tid64")
            lines.append(f"  store {ty} %vr, {ty} addrspace(1)* %pkr, align {align}")
        elif as_num == 3:
            lines.append("  %pix1 = getelementptr inbounds i32, i32 addrspace(1)* %inIdx, i64 %tid64")
            lines.append("  %ix1 = load i32, i32 addrspace(1)* %pix1, align 4")
            lines.append(f"  %pb = getelementptr inbounds [256 x {ty}], [256 x {ty}] addrspace(3)* @lds_s, i32 0, i32 %ix1")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i32")
            lines.append("  %psp = getelementptr inbounds i32, i32 addrspace(1)* %sinkPtr32, i64 %tid64")
            lines.append("  store i32 %pbi, i32 addrspace(1)* %psp, align 4")
            if is_target:
                lines.append(f"  store {ty} %v0, {pty} %pb, align {align}")
            lines.append("  %pixr = getelementptr inbounds i32, i32 addrspace(1)* %inIdxR, i64 %tid64")
            lines.append("  %ixr = load i32, i32 addrspace(1)* %pixr, align 4")
            lines.append(f"  %pr = getelementptr inbounds [256 x {ty}], [256 x {ty}] addrspace(3)* @lds_s, i32 0, i32 %ixr")
            lines.append(f"  %vr = load {ty}, {ty} addrspace(3)* %pr, align {align}")
            lines.append(f"  %pkr = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkKeep, i64 %tid64")
            lines.append(f"  store {ty} %vr, {ty} addrspace(1)* %pkr, align {align}")
        elif as_num == 0:
            lines.append("  %pix1 = getelementptr inbounds i32, i32 addrspace(1)* %inIdx, i64 %tid64")
            lines.append("  %ix1 = load i32, i32 addrspace(1)* %pix1, align 4")
            lines.append("  %is_g = icmp sgt i32 %ix1, 0")
            lines.append(f"  %pg1 = getelementptr inbounds {ty}, {ty} addrspace(1)* %outDstG, i64 %tid64")
            lines.append(f"  %pg0 = addrspacecast {ty} addrspace(1)* %pg1 to {ty} addrspace(0)*")
            lines.append(f"  %pl3 = getelementptr inbounds [256 x {ty}], [256 x {ty}] addrspace(3)* @lds_s, i32 0, i32 %ix1")
            lines.append(f"  %pl0 = addrspacecast {ty} addrspace(3)* %pl3 to {ty} addrspace(0)*")
            lines.append(f"  %pb = select i1 %is_g, {ty} addrspace(0)* %pg0, {ty} addrspace(0)* %pl0")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i64")
            lines.append("  %psp = getelementptr inbounds i64, i64 addrspace(1)* %sinkPtr64, i64 %tid64")
            lines.append("  store i64 %pbi, i64 addrspace(1)* %psp, align 8")
            if is_target:
                lines.append(f"  store {ty} %v0, {pty} %pb, align {align}")
        else:
            lines.append(f"  %pb = getelementptr inbounds {ty}, {pty} %outDst, i64 %tid64")
            lines.append(f"  %pbi = ptrtoint {pty} %pb to i64")
            lines.append("  %psp = getelementptr inbounds i64, i64 addrspace(1)* %sinkPtr64, i64 %tid64")
            lines.append("  store i64 %pbi, i64 addrspace(1)* %psp, align 8")
            if is_target:
                lines.append(f"  store {ty} %v0, {pty} %pb, align {align}")

        lines.extend(div_suffix(in_div_br))
        return lines

    dst_arg = f"{pty} %outDst, " if as_num == 1 else (f"{ty} addrspace(1)* %outDstG, " if as_num == 0 else "")
    args = (
        f"i32 addrspace(1)* noalias readonly %inDiv, "
        f"i32 addrspace(1)* noalias readonly %inIdx, "
        f"i32 addrspace(1)* noalias readonly %inIdxR, "
        f"{dst_arg}"
        f"{ty} addrspace(1)* noalias readonly %inA, "
        f"{ty} addrspace(1)* noalias writeonly %outR, "
        f"{ty} addrspace(1)* noalias writeonly %sinkKeep, "
        f"i32 addrspace(1)* noalias writeonly %sinkPtr32, "
        f"i64 addrspace(1)* noalias writeonly %sinkPtr64"
    )
    return (
        wrap_kernel(args, build(False), globals_str=g_decl),
        wrap_kernel(args, build(True), globals_str=g_decl),
        f"store {ty} %v0, {pty} %pb",
    )


# ---------------------------------------------------------------------------
# 2. AtomicRMW & CmpXchg (global as1, LDS as3)
# ---------------------------------------------------------------------------
def make_atomic_case(as_num, kind, op, ty, in_div_br=False):
    align = 4 if ty == "i32" else 8
    pty = f"{ty} addrspace({as_num})*"
    g_decl = f"@lds_at = internal addrspace(3) global [256 x {ty}] undef, align {align}\n" if as_num == 3 else ""

    def build(is_target):
        lines = list(div_prefix(in_div_br))
        lines.append(f"  %pa = getelementptr inbounds {ty}, {ty} addrspace(1)* %inA, i64 %tid64")
        lines.append(f"  %va = load {ty}, {ty} addrspace(1)* %pa, align {align}")
        lines.append(f"  %psa = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkA, i64 %tid64")
        lines.append(f"  store {ty} %va, {ty} addrspace(1)* %psa, align {align}")
        lines.append(f"  %pb_v = getelementptr inbounds {ty}, {ty} addrspace(1)* %inB, i64 %tid64")
        lines.append(f"  %vb = load {ty}, {ty} addrspace(1)* %pb_v, align {align}")
        lines.append(f"  %psb = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkB, i64 %tid64")
        lines.append(f"  store {ty} %vb, {ty} addrspace(1)* %psb, align {align}")

        if as_num == 3:
            lines.append("  %pix = getelementptr inbounds i32, i32 addrspace(1)* %inIdx, i64 %tid64")
            lines.append("  %ix = load i32, i32 addrspace(1)* %pix, align 4")
            lines.append(f"  %ptr = getelementptr inbounds [256 x {ty}], [256 x {ty}] addrspace(3)* @lds_at, i32 0, i32 %ix")
            lines.append(f"  %pi = ptrtoint {pty} %ptr to i32")
            lines.append("  %psp = getelementptr inbounds i32, i32 addrspace(1)* %sinkPtr32, i64 %tid64")
            lines.append("  store i32 %pi, i32 addrspace(1)* %psp, align 4")
        else:
            lines.append(f"  %ptr = getelementptr inbounds {ty}, {pty} %atBuf, i64 %tid64")
            lines.append(f"  %pi = ptrtoint {pty} %ptr to i64")
            lines.append("  %psp = getelementptr inbounds i64, i64 addrspace(1)* %sinkPtr64, i64 %tid64")
            lines.append("  store i64 %pi, i64 addrspace(1)* %psp, align 8")

        if is_target:
            if kind == "rmw":
                scope = 'syncscope("agent") ' if op.endswith("_agent") else ""
                real_op = op[:-6] if op.endswith("_agent") else op
                lines.append(f"  %res = atomicrmw {real_op} {pty} %ptr, {ty} %va {scope}monotonic")
            else:
                lines.append(f"  %cx = cmpxchg {pty} %ptr, {ty} %vb, {ty} %va monotonic monotonic")
                lines.append(f"  %res = extractvalue {{ {ty}, i1 }} %cx, 0")
            out_tok = "%res"
        else:
            out_tok = "%va"

        lines.append(f"  %po = getelementptr inbounds {ty}, {ty} addrspace(1)* %outR, i64 %tid64")
        lines.append(f"  store {ty} {out_tok}, {ty} addrspace(1)* %po, align {align}")
        lines.extend(div_suffix(in_div_br))
        return lines

    buf_arg = f"{pty} %atBuf, " if as_num == 1 else ""
    args = (
        f"i32 addrspace(1)* noalias readonly %inDiv, "
        f"i32 addrspace(1)* noalias readonly %inIdx, "
        f"{buf_arg}"
        f"{ty} addrspace(1)* noalias readonly %inA, "
        f"{ty} addrspace(1)* noalias readonly %inB, "
        f"{ty} addrspace(1)* noalias writeonly %outR, "
        f"{ty} addrspace(1)* noalias writeonly %sinkA, "
        f"{ty} addrspace(1)* noalias writeonly %sinkB, "
        f"i32 addrspace(1)* noalias writeonly %sinkPtr32, "
        f"i64 addrspace(1)* noalias writeonly %sinkPtr64"
    )
    pat = "%res = atomicrmw " if kind == "rmw" else "%cx = cmpxchg "
    return (
        wrap_kernel(args, build(False), globals_str=g_decl),
        wrap_kernel(args, build(True), globals_str=g_decl),
        pat,
    )


# ---------------------------------------------------------------------------
# 3 & 4. Binary & Unary ALU (Integer + Float) + Intrinsics / OCML Calls
# ---------------------------------------------------------------------------
def make_alu_case(ty, target_expr, arity=2, extra_decls="", in_div_br=False):
    align, _, _, _, _ = type_info(ty)

    def build(is_target):
        lines = list(div_prefix(in_div_br))
        lines.append(f"  %pa = getelementptr inbounds {ty}, {ty} addrspace(1)* %inA, i64 %tid64")
        lines.append(f"  %va = load {ty}, {ty} addrspace(1)* %pa, align {align}")
        lines.append(f"  %psa = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkA, i64 %tid64")
        lines.append(f"  store {ty} %va, {ty} addrspace(1)* %psa, align {align}")
        if arity >= 2:
            lines.append(f"  %pb = getelementptr inbounds {ty}, {ty} addrspace(1)* %inB, i64 %tid64")
            lines.append(f"  %vb = load {ty}, {ty} addrspace(1)* %pb, align {align}")
            lines.append(f"  %psb = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkB, i64 %tid64")
            lines.append(f"  store {ty} %vb, {ty} addrspace(1)* %psb, align {align}")
        if arity >= 3:
            lines.append(f"  %pc = getelementptr inbounds {ty}, {ty} addrspace(1)* %inC, i64 %tid64")
            lines.append(f"  %vc = load {ty}, {ty} addrspace(1)* %pc, align {align}")
            lines.append(f"  %psc = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkC, i64 %tid64")
            lines.append(f"  store {ty} %vc, {ty} addrspace(1)* %psc, align {align}")
        if "%vi32" in target_expr:
            lines.append("  %pi32 = getelementptr inbounds i32, i32 addrspace(1)* %inI32, i64 %tid64")
            lines.append("  %vi32 = load i32, i32 addrspace(1)* %pi32, align 4")
            lines.append("  %psi32 = getelementptr inbounds i32, i32 addrspace(1)* %sinkI32, i64 %tid64")
            lines.append("  store i32 %vi32, i32 addrspace(1)* %psi32, align 4")

        if is_target:
            lines.append(f"  %res = {target_expr}")
            out_tok = "%res"
        else:
            out_tok = "%va"

        lines.append(f"  %po = getelementptr inbounds {ty}, {ty} addrspace(1)* %outR, i64 %tid64")
        lines.append(f"  store {ty} {out_tok}, {ty} addrspace(1)* %po, align {align}")
        lines.extend(div_suffix(in_div_br))
        return lines

    args = (
        f"i32 addrspace(1)* noalias readonly %inDiv, "
        f"{ty} addrspace(1)* noalias readonly %inA, "
        f"{ty} addrspace(1)* noalias readonly %inB, "
        f"{ty} addrspace(1)* noalias readonly %inC, "
        f"i32 addrspace(1)* noalias readonly %inI32, "
        f"{ty} addrspace(1)* noalias writeonly %outR, "
        f"{ty} addrspace(1)* noalias writeonly %sinkA, "
        f"{ty} addrspace(1)* noalias writeonly %sinkB, "
        f"{ty} addrspace(1)* noalias writeonly %sinkC, "
        f"i32 addrspace(1)* noalias writeonly %sinkI32"
    )
    return (
        wrap_kernel(args, build(False), extra_decls=extra_decls),
        wrap_kernel(args, build(True), extra_decls=extra_decls),
        "%res = ",
    )


# ---------------------------------------------------------------------------
# 5. Compare (icmp / fcmp)
# ---------------------------------------------------------------------------
def make_cmp_case(ty, cmp_op, pred, in_div_br=False):
    align, _, _, _, _ = type_info(ty)

    def build(is_target):
        lines = list(div_prefix(in_div_br))
        lines.append("  %p0 = getelementptr inbounds i32, i32 addrspace(1)* %inC0, i64 %tid64")
        lines.append("  %v0 = load i32, i32 addrspace(1)* %p0, align 4")
        lines.append("  %c0 = icmp sgt i32 %v0, 0")
        lines.append("  %anc = select i1 %c0, i32 %x0, i32 %y0")
        lines.append("  %panc = getelementptr inbounds i32, i32 addrspace(1)* %outAnc, i64 %tid64")
        lines.append("  store i32 %anc, i32 addrspace(1)* %panc, align 4")

        lines.append(f"  %pa = getelementptr inbounds {ty}, {ty} addrspace(1)* %inA, i64 %tid64")
        lines.append(f"  %va = load {ty}, {ty} addrspace(1)* %pa, align {align}")
        lines.append(f"  %psa = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkA, i64 %tid64")
        lines.append(f"  store {ty} %va, {ty} addrspace(1)* %psa, align {align}")
        lines.append(f"  %pb = getelementptr inbounds {ty}, {ty} addrspace(1)* %inB, i64 %tid64")
        lines.append(f"  %vb = load {ty}, {ty} addrspace(1)* %pb, align {align}")
        lines.append(f"  %psb = getelementptr inbounds {ty}, {ty} addrspace(1)* %sinkB, i64 %tid64")
        lines.append(f"  store {ty} %vb, {ty} addrspace(1)* %psb, align {align}")

        if is_target:
            lines.append(f"  %res = {cmp_op} {pred} {ty} %va, %vb")
            ctok = "%res"
        else:
            ctok = "%c0"

        lines.append(f"  %sel = select i1 {ctok}, i32 %x1, i32 %y1")
        lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR, i64 %tid64")
        lines.append("  store i32 %sel, i32 addrspace(1)* %po, align 4")
        lines.extend(div_suffix(in_div_br))
        return lines

    args = (
        f"i32 addrspace(1)* noalias readonly %inDiv, "
        f"i32 addrspace(1)* noalias readonly %inC0, "
        f"{ty} addrspace(1)* noalias readonly %inA, "
        f"{ty} addrspace(1)* noalias readonly %inB, "
        f"i32 addrspace(1)* noalias writeonly %outR, "
        f"i32 addrspace(1)* noalias writeonly %outAnc, "
        f"{ty} addrspace(1)* noalias writeonly %sinkA, "
        f"{ty} addrspace(1)* noalias writeonly %sinkB, "
        f"i32 %x0, i32 %y0, i32 %x1, i32 %y1"
    )
    return (
        wrap_kernel(args, build(False)),
        wrap_kernel(args, build(True)),
        f"%res = {cmp_op} ",
    )


# ---------------------------------------------------------------------------
# 6. Casts (scalar / pointer / addrspacecast)
# ---------------------------------------------------------------------------
def make_cast_case(cast_op, src_ty, dst_ty, in_div_br=False):
    def build(is_target):
        lines = list(div_prefix(in_div_br))
        # Load source
        if src_ty == "i1":
            lines.append("  %pa = getelementptr inbounds i32, i32 addrspace(1)* %inA32, i64 %tid64")
            lines.append("  %va32 = load i32, i32 addrspace(1)* %pa, align 4")
            lines.append("  %va = icmp sgt i32 %va32, 0")
            lines.append("  %anc = select i1 %va, i32 %x0, i32 %y0")
            lines.append("  %psa = getelementptr inbounds i32, i32 addrspace(1)* %sinkA32, i64 %tid64")
            lines.append("  store i32 %anc, i32 addrspace(1)* %psa, align 4")
        elif "*" in src_ty:
            # Pointer source (addrspace 0, 1, 3, 5)
            as_m = re.search(r"addrspace\((\d+)\)", src_ty)
            as_s = int(as_m.group(1)) if as_m else 0
            if as_s == 3:
                lines.append("  %pix = getelementptr inbounds i32, i32 addrspace(1)* %inA32, i64 %tid64")
                lines.append("  %ix = load i32, i32 addrspace(1)* %pix, align 4")
                lines.append("  %va = getelementptr inbounds [256 x i32], [256 x i32] addrspace(3)* @lds_c, i32 0, i32 %ix")
                lines.append("  %vai = ptrtoint i32 addrspace(3)* %va to i32")
                lines.append("  %psa = getelementptr inbounds i32, i32 addrspace(1)* %sinkA32, i64 %tid64")
                lines.append("  store i32 %vai, i32 addrspace(1)* %psa, align 4")
            elif as_s == 5:
                lines.append("  %arr = alloca [32 x i32], align 4, addrspace(5)")
                lines.append("  %pix = getelementptr inbounds i32, i32 addrspace(1)* %inA32, i64 %tid64")
                lines.append("  %ix = load i32, i32 addrspace(1)* %pix, align 4")
                lines.append("  %va = getelementptr inbounds [32 x i32], [32 x i32] addrspace(5)* %arr, i32 0, i32 %ix")
                lines.append("  store i32 %x0, i32 addrspace(5)* %va, align 4")
                lines.append("  %vai = ptrtoint i32 addrspace(5)* %va to i32")
                lines.append("  %psa = getelementptr inbounds i32, i32 addrspace(1)* %sinkA32, i64 %tid64")
                lines.append("  store i32 %vai, i32 addrspace(1)* %psa, align 4")
            elif as_s == 0:
                # True runtime flat pointer (select between global and LDS/scratch)
                # so InferAddressSpaces does not fold addrspace(0) -> global.
                lines.append("  %pix = getelementptr inbounds i32, i32 addrspace(1)* %inA32, i64 %tid64")
                lines.append("  %ix = load i32, i32 addrspace(1)* %pix, align 4")
                lines.append("  %isg = icmp sgt i32 %ix, 0")
                lines.append("  %pg1 = getelementptr inbounds i32, i32 addrspace(1)* %inPtrG, i64 %tid64")
                lines.append("  %pg0 = addrspacecast i32 addrspace(1)* %pg1 to i32 addrspace(0)*")
                if "addrspace(5)" in dst_ty:
                    lines.append("  %arr0 = alloca [32 x i32], align 4, addrspace(5)")
                    lines.append("  %po5 = getelementptr inbounds [32 x i32], [32 x i32] addrspace(5)* %arr0, i32 0, i32 %ix")
                    lines.append("  store i32 %x0, i32 addrspace(5)* %po5, align 4")
                    lines.append("  %po0 = addrspacecast i32 addrspace(5)* %po5 to i32 addrspace(0)*")
                else:
                    lines.append("  %po3 = getelementptr inbounds [256 x i32], [256 x i32] addrspace(3)* @lds_src0, i32 0, i32 %ix")
                    lines.append("  %po0 = addrspacecast i32 addrspace(3)* %po3 to i32 addrspace(0)*")
                lines.append("  %va = select i1 %isg, i32 addrspace(0)* %pg0, i32 addrspace(0)* %po0")
                lines.append("  %vai = ptrtoint i32 addrspace(0)* %va to i64")
                lines.append("  %psa = getelementptr inbounds i64, i64 addrspace(1)* %sinkA64, i64 %tid64")
                lines.append("  store i64 %vai, i64 addrspace(1)* %psa, align 8")
            else:
                lines.append(f"  %va = getelementptr inbounds i32, {src_ty} %inPtrSrc, i64 %tid64")
                lines.append(f"  %vai = ptrtoint {src_ty} %va to i64")
                lines.append("  %psa = getelementptr inbounds i64, i64 addrspace(1)* %sinkA64, i64 %tid64")
                lines.append("  store i64 %vai, i64 addrspace(1)* %psa, align 8")
        else:
            sa = type_info(src_ty)[0]
            lines.append(f"  %pa = getelementptr inbounds {src_ty}, {src_ty} addrspace(1)* %inA, i64 %tid64")
            lines.append(f"  %va = load {src_ty}, {src_ty} addrspace(1)* %pa, align {sa}")
            lines.append(f"  %psa = getelementptr inbounds {src_ty}, {src_ty} addrspace(1)* %sinkA, i64 %tid64")
            lines.append(f"  store {src_ty} %va, {src_ty} addrspace(1)* %psa, align {sa}")

        # Dummy destination value (for baseline)
        if dst_ty == "i1":
            lines.append("  %pd0 = getelementptr inbounds i32, i32 addrspace(1)* %inD32, i64 %tid64")
            lines.append("  %vd0 = load i32, i32 addrspace(1)* %pd0, align 4")
            lines.append("  %vd = icmp sgt i32 %vd0, 0")
            lines.append("  %ancd = select i1 %vd, i32 %x0, i32 %y0")
            lines.append("  %psd = getelementptr inbounds i32, i32 addrspace(1)* %sinkD32, i64 %tid64")
            lines.append("  store i32 %ancd, i32 addrspace(1)* %psd, align 4")
        elif "*" in dst_ty:
            as_d = int(re.search(r"addrspace\((\d+)\)", dst_ty).group(1))
            if as_d == 3:
                lines.append("  %vd = getelementptr inbounds [256 x i32], [256 x i32] addrspace(3)* @lds_d, i32 0, i32 %tid")
                lines.append("  %vdi = ptrtoint i32 addrspace(3)* %vd to i32")
                lines.append("  %psd = getelementptr inbounds i32, i32 addrspace(1)* %sinkD32, i64 %tid64")
                lines.append("  store i32 %vdi, i32 addrspace(1)* %psd, align 4")
            elif as_d == 5:
                lines.append("  %arrd = alloca [32 x i32], align 4, addrspace(5)")
                lines.append("  %vd = getelementptr inbounds [32 x i32], [32 x i32] addrspace(5)* %arrd, i32 0, i32 %tid")
                lines.append("  store i32 %y0, i32 addrspace(5)* %vd, align 4")
                lines.append("  %vdi = ptrtoint i32 addrspace(5)* %vd to i32")
                lines.append("  %psd = getelementptr inbounds i32, i32 addrspace(1)* %sinkD32, i64 %tid64")
                lines.append("  store i32 %vdi, i32 addrspace(1)* %psd, align 4")
            else:
                lines.append(f"  %vd = getelementptr inbounds i32, {dst_ty} %inPtrDst, i64 %tid64")
                lines.append(f"  %vdi = ptrtoint {dst_ty} %vd to i64")
                lines.append("  %psd = getelementptr inbounds i64, i64 addrspace(1)* %sinkD64, i64 %tid64")
                lines.append("  store i64 %vdi, i64 addrspace(1)* %psd, align 8")
        else:
            da = type_info(dst_ty)[0]
            lines.append(f"  %pdst = getelementptr inbounds {dst_ty}, {dst_ty} addrspace(1)* %inD, i64 %tid64")
            lines.append(f"  %vd = load {dst_ty}, {dst_ty} addrspace(1)* %pdst, align {da}")
            lines.append(f"  %psd = getelementptr inbounds {dst_ty}, {dst_ty} addrspace(1)* %sinkD, i64 %tid64")
            lines.append(f"  store {dst_ty} %vd, {dst_ty} addrspace(1)* %psd, align {da}")

        if is_target:
            lines.append(f"  %res = {cast_op} {src_ty} %va to {dst_ty}")
            out_tok = "%res"
        else:
            out_tok = "%vd"

        # Consume out_tok
        if dst_ty == "i1":
            lines.append(f"  %s = select i1 {out_tok}, i32 %x1, i32 %y1")
            lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR32, i64 %tid64")
            lines.append("  store i32 %s, i32 addrspace(1)* %po, align 4")
        elif "*" in dst_ty:
            as_d = int(re.search(r"addrspace\((\d+)\)", dst_ty).group(1))
            if as_d in (3, 5):
                lines.append(f"  %pi_out = ptrtoint {dst_ty} {out_tok} to i32")
                lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR32, i64 %tid64")
                lines.append("  store i32 %pi_out, i32 addrspace(1)* %po, align 4")
            else:
                lines.append(f"  %lv = load i32, {dst_ty} {out_tok}, align 4")
                lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR32, i64 %tid64")
                lines.append("  store i32 %lv, i32 addrspace(1)* %po, align 4")
        else:
            da = type_info(dst_ty)[0]
            lines.append(f"  %po = getelementptr inbounds {dst_ty}, {dst_ty} addrspace(1)* %outR, i64 %tid64")
            lines.append(f"  store {dst_ty} {out_tok}, {dst_ty} addrspace(1)* %po, align {da}")

        lines.extend(div_suffix(in_div_br))
        return lines

    g_decl = ""
    if "addrspace(3)" in src_ty:
        g_decl += "@lds_c = internal addrspace(3) global [256 x i32] undef, align 4\n"
    if "addrspace(0)" in src_ty and "addrspace(5)" not in dst_ty:
        g_decl += "@lds_src0 = internal addrspace(3) global [256 x i32] undef, align 4\n"
    if "addrspace(3)" in dst_ty:
        g_decl += "@lds_d = internal addrspace(3) global [256 x i32] undef, align 4\n"

    arg_list = ["i32 addrspace(1)* noalias readonly %inDiv"]
    if src_ty == "i1" or "*" in src_ty:
        arg_list += [
            "i32 addrspace(1)* noalias readonly %inA32",
            "i32 addrspace(1)* noalias writeonly %sinkA32",
            "i64 addrspace(1)* noalias writeonly %sinkA64",
        ]
        if "*" in src_ty and "addrspace(0)" in src_ty:
            arg_list.append("i32 addrspace(1)* %inPtrG")
        elif "*" in src_ty and "addrspace(3)" not in src_ty and "addrspace(5)" not in src_ty:
            arg_list.append(f"{src_ty} %inPtrSrc")
    else:
        arg_list += [
            f"{src_ty} addrspace(1)* noalias readonly %inA",
            f"{src_ty} addrspace(1)* noalias writeonly %sinkA",
        ]

    if dst_ty == "i1" or "*" in dst_ty:
        arg_list += [
            "i32 addrspace(1)* noalias readonly %inD32",
            "i32 addrspace(1)* noalias writeonly %sinkD32",
            "i64 addrspace(1)* noalias writeonly %sinkD64",
            "i32 addrspace(1)* noalias writeonly %outR32",
        ]
        if "*" in dst_ty and "addrspace(3)" not in dst_ty and "addrspace(5)" not in dst_ty:
            arg_list.append(f"{dst_ty} %inPtrDst")
    else:
        arg_list += [
            f"{dst_ty} addrspace(1)* noalias readonly %inD",
            f"{dst_ty} addrspace(1)* noalias writeonly %sinkD",
            f"{dst_ty} addrspace(1)* noalias writeonly %outR",
        ]
    arg_list += ["i32 %x0", "i32 %y0", "i32 %x1", "i32 %y1"]
    args = ", ".join(arg_list)
    return (
        wrap_kernel(args, build(False), globals_str=g_decl),
        wrap_kernel(args, build(True), globals_str=g_decl),
        f"%res = {cast_op} ",
    )


# ---------------------------------------------------------------------------
# 7. GEP (const offset vs var offset, across as 1, 0, 3, 5, 4; standalone vs load-fed)
# ---------------------------------------------------------------------------
def make_gep_case(as_num, offset_kind, consumer, in_div_br=False):
    pty = f"i32 addrspace({as_num})*"
    idx_ty = "i32" if as_num in (3, 5) else "i64"
    g_decl = "@lds_g = internal addrspace(3) global [256 x i32] undef, align 4\n" if as_num == 3 else ""

    def build(is_target):
        lines = list(div_prefix(in_div_br))
        # Load dynamic offset %off and anchor it
        if offset_kind == "var":
            if as_num == 4:
                lines.append("  %off = zext i32 %uOff to i64")
                lines.append("  %psoff = getelementptr inbounds i64, i64 addrspace(1)* %sinkOff64, i64 %tid64")
                lines.append("  store i64 %off, i64 addrspace(1)* %psoff, align 8")
            elif idx_ty == "i64":
                lines.append("  %poff = getelementptr inbounds i64, i64 addrspace(1)* %inOff64, i64 %tid64")
                lines.append("  %off = load i64, i64 addrspace(1)* %poff, align 8")
                lines.append("  %psoff = getelementptr inbounds i64, i64 addrspace(1)* %sinkOff64, i64 %tid64")
                lines.append("  store i64 %off, i64 addrspace(1)* %psoff, align 8")
            else:
                lines.append("  %poff = getelementptr inbounds i32, i32 addrspace(1)* %inOff32, i64 %tid64")
                lines.append("  %off = load i32, i32 addrspace(1)* %poff, align 4")
                lines.append("  %psoff = getelementptr inbounds i32, i32 addrspace(1)* %sinkOff32, i64 %tid64")
                lines.append("  store i32 %off, i32 addrspace(1)* %psoff, align 4")
            off_tok = "%off"
        else:
            off_tok = "4"

        # Base pointer %pbase (already computed and anchored in both base and target)
        if as_num == 3:
            lines.append("  %pidx = getelementptr inbounds i32, i32 addrspace(1)* %inBaseIdx, i64 %tid64")
            lines.append("  %bidx = load i32, i32 addrspace(1)* %pidx, align 4")
            lines.append("  %pbase = getelementptr inbounds [256 x i32], [256 x i32] addrspace(3)* @lds_g, i32 0, i32 %bidx")
        elif as_num == 5:
            lines.append("  %arr = alloca [64 x i32], align 4, addrspace(5)")
            lines.append("  %pidx = getelementptr inbounds i32, i32 addrspace(1)* %inBaseIdx, i64 %tid64")
            lines.append("  %bidx = load i32, i32 addrspace(1)* %pidx, align 4")
            lines.append("  %pidx2 = getelementptr inbounds i32, i32 addrspace(1)* %inOff32, i64 %tid64")
            lines.append("  %bidx2 = load i32, i32 addrspace(1)* %pidx2, align 4")
            lines.append("  %pinit = getelementptr inbounds [64 x i32], [64 x i32] addrspace(5)* %arr, i32 0, i32 %bidx2")
            lines.append("  store i32 %x0, i32 addrspace(5)* %pinit, align 4")
            lines.append("  %pbase = getelementptr inbounds [64 x i32], [64 x i32] addrspace(5)* %arr, i32 0, i32 %bidx")
        elif as_num == 4:
            lines.append("  %u64 = zext i32 %uBase to i64")
            lines.append(f"  %pbase = getelementptr inbounds i32, {pty} %inPtr, i64 %u64")
        else:
            lines.append(f"  %pbase = getelementptr inbounds i32, {pty} %inPtr, i64 %tid64")

        lines.append(f"  %pbi = ptrtoint {pty} %pbase to {idx_ty}")
        if idx_ty == "i32":
            lines.append("  %psp = getelementptr inbounds i32, i32 addrspace(1)* %sinkPtr32, i64 %tid64")
            lines.append("  store i32 %pbi, i32 addrspace(1)* %psp, align 4")
        else:
            lines.append("  %psp = getelementptr inbounds i64, i64 addrspace(1)* %sinkPtr64, i64 %tid64")
            lines.append("  store i64 %pbi, i64 addrspace(1)* %psp, align 8")

        if is_target:
            lines.append(f"  %res = getelementptr inbounds i32, {pty} %pbase, {idx_ty} {off_tok}")
            ptok = "%res"
        else:
            ptok = "%pbase"

        if consumer == "load":
            lines.append(f"  %lv = load i32, {pty} {ptok}, align 4")
            lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR32, i64 %tid64")
            lines.append("  store i32 %lv, i32 addrspace(1)* %po, align 4")
        else:
            lines.append(f"  %pi = ptrtoint {pty} {ptok} to {idx_ty}")
            if idx_ty == "i32":
                lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR32, i64 %tid64")
                lines.append("  store i32 %pi, i32 addrspace(1)* %po, align 4")
            else:
                lines.append("  %po = getelementptr inbounds i64, i64 addrspace(1)* %outR64, i64 %tid64")
                lines.append("  store i64 %pi, i64 addrspace(1)* %po, align 8")

        lines.extend(div_suffix(in_div_br))
        return lines

    ptr_arg = f"{pty} %inPtr, " if as_num in (0, 1, 4) else ""
    args = (
        f"i32 addrspace(1)* noalias readonly %inDiv, "
        f"{ptr_arg}"
        f"i32 addrspace(1)* noalias readonly %inBaseIdx, "
        f"i32 addrspace(1)* noalias readonly %inOff32, "
        f"i64 addrspace(1)* noalias readonly %inOff64, "
        f"i32 addrspace(1)* noalias writeonly %sinkOff32, "
        f"i64 addrspace(1)* noalias writeonly %sinkOff64, "
        f"i32 addrspace(1)* noalias writeonly %sinkPtr32, "
        f"i64 addrspace(1)* noalias writeonly %sinkPtr64, "
        f"i32 addrspace(1)* noalias writeonly %outR32, "
        f"i64 addrspace(1)* noalias writeonly %outR64, "
        f"i32 %uBase, i32 %uOff, i32 %x0"
    )
    return (
        wrap_kernel(args, build(False), globals_str=g_decl),
        wrap_kernel(args, build(True), globals_str=g_decl),
        "%res = getelementptr ",
    )


# ---------------------------------------------------------------------------
# 9. Uniform SALU / SMEM sanity check
# ---------------------------------------------------------------------------
def make_uniform_case(kind, in_div_br=False):
    def build(is_target):
        lines = list(div_prefix(in_div_br))
        # Anchor both %u1 and %u2 and %up so kernarg s_load layout is identical
        lines.append("  %pa = getelementptr inbounds i32, i32 addrspace(1)* %inA, i64 %tid64")
        lines.append("  %va = load i32, i32 addrspace(1)* %pa, align 4")
        lines.append("  %psu1 = getelementptr inbounds i32, i32 addrspace(1)* %sinkU1, i64 %tid64")
        lines.append("  store i32 %u1, i32 addrspace(1)* %psu1, align 4")
        lines.append("  %psu2 = getelementptr inbounds i32, i32 addrspace(1)* %sinkU2, i64 %tid64")
        lines.append("  store i32 %u2, i32 addrspace(1)* %psu2, align 4")
        if kind == "u_load_global_i32":
            lines.append("  %u64 = zext i32 %u2 to i64")
            lines.append("  %up = getelementptr inbounds i32, i32 addrspace(1)* %inU, i64 %u64")
            lines.append("  %upi = ptrtoint i32 addrspace(1)* %up to i64")
            lines.append("  %psup = getelementptr inbounds i64, i64 addrspace(1)* %sinkUPtr, i64 %tid64")
            lines.append("  store i64 %upi, i64 addrspace(1)* %psup, align 8")
        if is_target:
            if kind == "u_add_i32":
                lines.append("  %res = add i32 %u1, %u2")
            elif kind == "u_mul_i32":
                lines.append("  %res = mul i32 %u1, %u2")
            elif kind == "u_and_i32":
                lines.append("  %res = and i32 %u1, %u2")
            elif kind == "u_load_global_i32":
                lines.append("  %res = load i32, i32 addrspace(1)* %up, align 4")
            tok = "%res"
        else:
            tok = "%u1"
        lines.append(f"  %out = add i32 %va, {tok}")
        lines.append("  %po = getelementptr inbounds i32, i32 addrspace(1)* %outR, i64 %tid64")
        lines.append("  store i32 %out, i32 addrspace(1)* %po, align 4")
        lines.extend(div_suffix(in_div_br))
        return lines

    args = (
        "i32 addrspace(1)* noalias readonly %inDiv, "
        "i32 addrspace(1)* noalias readonly %inA, "
        "i32 addrspace(1)* noalias readonly %inU, "
        "i32 addrspace(1)* noalias writeonly %outR, "
        "i32 addrspace(1)* noalias writeonly %sinkU1, "
        "i32 addrspace(1)* noalias writeonly %sinkU2, "
        "i64 addrspace(1)* noalias writeonly %sinkUPtr, "
        "i32 %u1, i32 %u2"
    )
    return (
        wrap_kernel(args, build(False)),
        wrap_kernel(args, build(True)),
        "%res = ",
    )


def build_all_cases():
    cases = []

    def add(cid, grp, desc, fn, v4_w, link_ocml=False):
        for ctx, flag in [("straight", False), ("in_div_br", True)]:
            b_ir, t_ir, pat = fn(flag)
            cases.append({
                "full_id": f"{cid}__{ctx}",
                "cid": cid,
                "group": grp,
                "ctx": ctx,
                "desc": desc,
                "v4_w": v4_w,
                "link_ocml": link_ocml,
                "target_pat": pat,
                "base_ir": b_ir,
                "targ_ir": t_ir,
            })

    # 1. Load & Store
    as_names = [(1, "global", 10.0), (0, "flat", 10.0), (3, "lds", 5.0), (5, "scratch", 6.0), (4, "const", 2.0)]
    mem_types = [("i32", "i32"), ("i64", "i64"), ("float", "f32"), ("double", "f64"), ("<2 x float>", "v2f32"), ("<4 x float>", "v4f32")]
    for as_num, as_name, w_v4 in as_names:
        for ty, tn in mem_types:
            add(f"load_{as_name}_{tn}", "load", f"load {as_name}(as{as_num}) {ty}",
                lambda fl, a=as_num, t=ty: make_load_case(a, t, fl), w_v4)
            if as_num != 4:
                add(f"store_{as_name}_{tn}", "store", f"store {as_name}(as{as_num}) {ty}",
                    lambda fl, a=as_num, t=ty: make_store_case(a, t, fl), w_v4)

    # 2. AtomicRMW & CmpXchg
    for as_num, as_name in [(1, "global"), (3, "lds")]:
        for ty in ["i32", "i64"]:
            ops = ["add", "max_agent", "max", "xchg"] if as_num == 1 else ["add", "max", "xchg"]
            for op in ops:
                add(f"atomic_{op}_{as_name}_{ty}", "atomic", f"atomicrmw {op} {as_name} {ty}",
                    lambda fl, a=as_num, o=op, t=ty: make_atomic_case(a, "rmw", o, t, fl), 12.0)
            add(f"cmpxchg_{as_name}_{ty}", "atomic", f"cmpxchg {as_name} {ty}",
                lambda fl, a=as_num, t=ty: make_atomic_case(a, "cx", "", t, fl), 12.0)

    # 3. Integer ALU
    for ty, slots in [("i32", 1), ("i64", 2)]:
        for op in ["add", "sub", "and", "or", "xor", "shl", "lshr", "ashr"]:
            add(f"int_{op}_{ty}", "int_alu", f"{op} {ty}",
                lambda fl, o=op, t=ty: make_alu_case(t, f"{o} {t} %va, %vb", 2, "", fl), float(slots))
        add(f"int_mul_{ty}", "int_alu", f"mul {ty}",
            lambda fl, t=ty: make_alu_case(t, f"mul {t} %va, %vb", 2, "", fl), 1.5 if ty == "i32" else 4.0)
        for op in ["udiv", "sdiv", "urem", "srem"]:
            add(f"int_{op}_{ty}", "int_div", f"{op} {ty}",
                lambda fl, o=op, t=ty: make_alu_case(t, f"{o} {t} %va, %vb", 2, "", fl), 6.0 if ty == "i32" else 18.0)

    # 4. Float ALU
    for ty, tn, w_add, w_div in [("half", "f16", 1.0, 6.0), ("float", "f32", 1.0, 6.0), ("double", "f64", 4.0, 18.0)]:
        for op in ["fadd", "fsub", "fmul"]:
            add(f"fp_{op}_{tn}", "fp_alu", f"{op} {ty}",
                lambda fl, o=op, t=ty: make_alu_case(t, f"{o} {t} %va, %vb", 2, "", fl), w_add)
        add(f"fp_fneg_{tn}", "fp_alu", f"fneg {ty}",
            lambda fl, t=ty: make_alu_case(t, f"fneg {t} %va", 1, "", fl), 4.0 if ty == "double" else 1.0)
        add(f"fp_fdiv_{tn}", "fp_div", f"fdiv {ty}",
            lambda fl, t=ty: make_alu_case(t, f"fdiv {t} %va, %vb", 2, "", fl), w_div)
        if ty in ("float", "double"):
            # frem lowers via ocml fmod in ROCm; link ocml.bc
            ocml_fn = f"__ocml_fmod_{tn}"
            decl = f"declare {ty} @{ocml_fn}({ty}, {ty}) #0\n"
            add(f"fp_frem_ocml_{tn}", "fp_div", f"frem (ocml_fmod) {ty}",
                lambda fl, t=ty, f=ocml_fn, d=decl: make_alu_case(t, f"tail call {t} @{f}({t} %va, {t} %vb)", 2, d, fl),
                w_div, link_ocml=True)

    # 5. Compare
    for ty, tn in [("i32", "i32"), ("i64", "i64")]:
        add(f"icmp_{tn}", "cmp", f"icmp slt {ty}",
            lambda fl, t=ty: make_cmp_case(t, "icmp", "slt", fl), 1.0)
    for ty, tn in [("half", "f16"), ("float", "f32"), ("double", "f64")]:
        add(f"fcmp_{tn}", "cmp", f"fcmp olt {ty}",
            lambda fl, t=ty: make_cmp_case(t, "fcmp", "olt", fl), 1.0)

    # 6. Casts
    cast_specs = [
        ("zext_i1_i32", "zext", "i1", "i32", 1.0),
        ("zext_i8_i32", "zext", "i8", "i32", 1.0),
        ("zext_i32_i64", "zext", "i32", "i64", 2.0),
        ("sext_i1_i32", "sext", "i1", "i32", 1.0),
        ("sext_i8_i32", "sext", "i8", "i32", 1.0),
        ("sext_i32_i64", "sext", "i32", "i64", 2.0),
        ("trunc_i64_i32", "trunc", "i64", "i32", 1.0),
        ("trunc_i32_i8", "trunc", "i32", "i8", 1.0),
        ("trunc_i32_i1", "trunc", "i32", "i1", 1.0),
        ("fptosi_f32_i32", "fptosi", "float", "i32", 1.0),
        ("fptosi_f64_i32", "fptosi", "double", "i32", 1.0),
        ("fptosi_f32_i64", "fptosi", "float", "i64", 2.0),
        ("fptosi_f64_i64", "fptosi", "double", "i64", 2.0),
        ("sitofp_i32_f32", "sitofp", "i32", "float", 1.0),
        ("sitofp_i32_f64", "sitofp", "i32", "double", 4.0),
        ("sitofp_i64_f32", "sitofp", "i64", "float", 1.0),
        ("sitofp_i64_f64", "sitofp", "i64", "double", 4.0),
        ("fpext_f16_f32", "fpext", "half", "float", 1.0),
        ("fpext_f32_f64", "fpext", "float", "double", 4.0),
        ("fptrunc_f64_f32", "fptrunc", "double", "float", 1.0),
        ("fptrunc_f32_f16", "fptrunc", "float", "half", 1.0),
        ("bitcast_i32_f32", "bitcast", "i32", "float", 0.5),
        ("bitcast_i64_f64", "bitcast", "i64", "double", 0.5),
        ("ptrtoint_as1_i64", "ptrtoint", "i32 addrspace(1)*", "i64", 0.5),
        ("ptrtoint_as3_i32", "ptrtoint", "i32 addrspace(3)*", "i32", 0.5),
        ("inttoptr_i64_as1", "inttoptr", "i64", "i32 addrspace(1)*", 0.5),
        ("inttoptr_i32_as3", "inttoptr", "i32", "i32 addrspace(3)*", 0.5),
        ("asc_global_flat", "addrspacecast", "i32 addrspace(1)*", "i32 addrspace(0)*", 0.5),
        ("asc_lds_flat", "addrspacecast", "i32 addrspace(3)*", "i32 addrspace(0)*", 0.5),
        ("asc_scratch_flat", "addrspacecast", "i32 addrspace(5)*", "i32 addrspace(0)*", 0.5),
        ("asc_flat_global", "addrspacecast", "i32 addrspace(0)*", "i32 addrspace(1)*", 0.5),
        ("asc_flat_lds", "addrspacecast", "i32 addrspace(0)*", "i32 addrspace(3)*", 0.5),
        ("asc_flat_scratch", "addrspacecast", "i32 addrspace(0)*", "i32 addrspace(5)*", 0.5),
    ]
    for cid, op, st, dt, wv4 in cast_specs:
        add(cid, "cast", f"{op} {st} -> {dt}",
            lambda fl, o=op, s=st, d=dt: make_cast_case(o, s, d, fl), wv4)

    # 7. GEP (const vs var, standalone vs load-fed, across all 5 address spaces)
    for as_num, as_name in [(1, "global"), (0, "flat"), (3, "lds"), (5, "scratch"), (4, "const")]:
        for ok in ["const", "var"]:
            for cons in ["standalone", "load"]:
                add(f"gep_{as_name}_{ok}_{cons}", "gep", f"gep {as_name} {ok} ({cons})",
                    lambda fl, a=as_num, o=ok, c=cons: make_gep_case(a, o, c, fl), 0.5)

    # 8. Intrinsics & Math (all special cases in getInstructionBenefit())
    for ty, tn in [("float", "f32"), ("double", "f64")]:
        # Native LLVM intrinsics (no ocml needed)
        for iname, arity, wv4 in [
            ("fma", 3, 2.0), ("fmuladd", 3, 2.0),
            ("sqrt", 1, 6.0),
            ("fabs", 1, 1.0), ("copysign", 2, 1.0),
            ("minnum", 2, 1.0), ("maxnum", 2, 1.0),
        ]:
            args_sig = ", ".join([ty] * arity)
            call_args = ", ".join([f"{ty} %v{c}" for c in ["a", "b", "c"][:arity]])
            decl = f"declare {ty} @llvm.{iname}.{tn}({args_sig}) #0\n"
            add(f"intr_{iname}_{tn}", "intrinsic", f"llvm.{iname}.{tn}",
                lambda fl, t=ty, n=iname, s=tn, ca=call_args, ar=arity, d=decl:
                    make_alu_case(t, f"tail call {t} @llvm.{n}.{s}({ca})", ar, d, fl),
                wv4)

        # Transcendental intrinsics / OCML calls (linked with ocml.bc -> real ROCm lowering)
        for mname, arity, wv4 in [
            ("sin", 1, 6.0), ("cos", 1, 6.0),
            ("exp", 1, 6.0), ("exp2", 1, 6.0),
            ("log", 1, 6.0), ("log2", 1, 6.0),
            ("pow", 2, 6.0), ("sqrt", 1, 6.0),
        ]:
            args_sig = ", ".join([ty] * arity)
            call_args = ", ".join([f"{ty} %v{c}" for c in ["a", "b"][:arity]])
            decl = f"declare {ty} @__ocml_{mname}_{tn}({args_sig}) #0\n"
            add(f"ocml_{mname}_{tn}", "math_ocml", f"__ocml_{mname}_{tn}",
                lambda fl, t=ty, n=mname, s=tn, ca=call_args, ar=arity, d=decl:
                    make_alu_case(t, f"tail call {t} @__ocml_{n}_{s}({ca})", ar, d, fl),
                wv4, link_ocml=True)

        # llvm.powi (float/double, i32) via ocml pown
        decl_pi = f"declare {ty} @__ocml_pown_{tn}({ty}, i32) #0\n"
        add(f"ocml_pown_{tn}", "math_ocml", f"__ocml_pown_{tn} (powi)",
            lambda fl, t=ty, s=tn, d=decl_pi:
                make_alu_case(t, f"tail call {t} @__ocml_pown_{s}({t} %va, i32 %vi32)", 1, d, fl),
            6.0, link_ocml=True)

    # 9. Uniform SALU / SMEM sanity checks
    for uk, desc, wv4 in [
        ("u_add_i32", "uniform add i32 (SALU)", 0.2),
        ("u_mul_i32", "uniform mul i32 (SALU)", 0.3),
        ("u_and_i32", "uniform and i32 (SALU)", 0.2),
        ("u_load_global_i32", "uniform load global i32 (SMEM)", 2.0),
    ]:
        add(uk, "uniform", desc, lambda fl, k=uk: make_uniform_case(k, fl), wv4)

    return cases


REMOTE_RUNNER = r'''#!/usr/bin/env python3
import concurrent.futures, json, os, re, subprocess
from collections import Counter
from pathlib import Path

WORK = Path("/tmp/v41_w_bench")
ROCM_LLVM = Path("/opt/rocm/llvm/bin")
BC_DIR = Path("/opt/rocm/amdgcn/bitcode")
ARCH = "gfx906"

BCLIBS = [
    str(BC_DIR / b) for b in [
        "ocml.bc", "ockl.bc",
        "oclc_daz_opt_off.bc", "oclc_unsafe_math_off.bc",
        "oclc_finite_only_off.bc", "oclc_correctly_rounded_sqrt_on.bc",
        "oclc_wavefrontsize64_on.bc", "oclc_isa_version_906.bc",
        "oclc_abi_version_400.bc",
    ] if (BC_DIR / b).exists()
]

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
    return instrs

def compile_ll(ll_path, tag_dir, link_ocml=False):
    inp = ll_path
    if link_ocml:
        linked = tag_dir / (ll_path.stem + "_linked.bc")
        subprocess.run(
            [str(ROCM_LLVM / "llvm-link"), str(ll_path), "--internalize", "--only-needed"]
            + BCLIBS + ["-o", str(linked)],
            check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        )
        inp = linked
    o3 = tag_dir / (ll_path.stem + "_o3.ll")
    asm = tag_dir / (ll_path.stem + ".s")
    subprocess.run(
        [str(ROCM_LLVM / "opt"), "-O3", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}",
         str(inp), "-S", "-o", str(o3)],
        check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    )
    subprocess.run(
        [str(ROCM_LLVM / "llc"), "-O3", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}",
         str(o3), "-o", str(asm)],
        check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    )
    return parse_asm(asm)

def query_rocm_tti(ll_path, target_pat):
    res = {}
    for kind in ("code-size", "throughput"):
        p = subprocess.run(
            [str(ROCM_LLVM / "opt"), "-passes=print<cost-model>", "-disable-output",
             "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={ARCH}", f"-cost-kind={kind}", str(ll_path)],
            capture_output=True, text=True,
        )
        txt = p.stdout + "\n" + p.stderr
        val = "N/A"
        for ln in txt.splitlines():
            if "Cost Model: Found an estimated cost of" in ln and target_pat in ln:
                m = re.search(r"estimated cost of\s+(\S+)\s+for instruction:", ln)
                if m:
                    val = int(m.group(1)) if m.group(1).isdigit() else m.group(1)
                    break
        res[kind] = val
    return res

def run_one(meta):
    full_id = meta["full_id"]
    cdir = WORK / "cases" / full_id
    link_ocml = meta.get("link_ocml", False)
    try:
        b_ins = compile_ll(cdir / "base.ll", cdir, link_ocml=link_ocml)
        t_ins = compile_ll(cdir / "targ.ll", cdir, link_ocml=link_ocml)
        cb = Counter(x.split()[0] for x in b_ins)
        ct = Counter(x.split()[0] for x in t_ins)
        op_diff = {op: ct[op] - cb[op] for op in sorted(set(cb) | set(ct)) if ct[op] != cb[op]}
        delta_all = len(t_ins) - len(b_ins)
        delta_no_wait = sum(v for k, v in op_diff.items() if k not in ("s_waitcnt", "s_nop"))
        r18_tti = query_rocm_tti(cdir / "targ.ll", meta["target_pat"]) if meta["ctx"] == "straight" else {}
        return {
            **meta,
            "ok": True,
            "base_isa": len(b_ins),
            "targ_isa": len(t_ins),
            "delta_isa": delta_all,
            "delta_no_wait": delta_no_wait,
            "op_diff": op_diff,
            "rocm18_tti": r18_tti,
        }
    except Exception as e:
        return {**meta, "ok": False, "error": str(e)[:300]}

def main():
    metas = json.loads((WORK / "manifest.json").read_text())
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
        res = list(ex.map(run_one, metas))
    (WORK / "results.json").write_text(json.dumps(res, indent=2))
    n_ok = sum(1 for r in res if r.get("ok"))
    print(f"[z390] Compiled {n_ok}/{len(res)} W microbenchmark pairs cleanly.", flush=True)

if __name__ == "__main__":
    main()
'''


def query_local_llvm11_tti(ir_text, target_pat):
    ir11 = ir_text.replace("-S32-A5-G1-ni:7", "-S32-A5-ni:7")
    out = {}
    for kind in ("code-size", "throughput"):
        p = subprocess.run(
            [LOCAL_OPT, "-analyze", "-cost-model",
             "-mtriple=amdgcn-amd-amdhsa", "-mcpu=gfx906", f"-cost-kind={kind}"],
            input=ir11, capture_output=True, text=True,
        )
        txt = p.stdout + "\n" + p.stderr
        val = "N/A"
        for ln in txt.splitlines():
            if "Cost Model: Found an estimated cost of" in ln and target_pat in ln:
                m = re.search(r"estimated cost of\s+(\S+)\s+for instruction:", ln)
                if m:
                    val = int(m.group(1)) if m.group(1).isdigit() else m.group(1)
                    break
        out[kind] = val
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out-json", default=str(SCRIPT_DIR / "gfx906_w_results.json"))
    args = ap.parse_args()

    cases = build_all_cases()
    stage = Path("/tmp/v41_w_local")
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True)

    metas = []
    ir_by_cid = {}
    for c in cases:
        cdir = stage / "cases" / c["full_id"]
        cdir.mkdir(parents=True)
        (cdir / "base.ll").write_text(c["base_ir"])
        (cdir / "targ.ll").write_text(c["targ_ir"])
        if c["ctx"] == "straight":
            ir_by_cid[c["cid"]] = (c["targ_ir"], c["target_pat"])
        metas.append({k: v for k, v in c.items() if k not in ("base_ir", "targ_ir")})

    (stage / "manifest.json").write_text(json.dumps(metas, indent=2))
    (stage / "run_z390.py").write_text(REMOTE_RUNNER)

    subprocess.run(["ssh", "z390", "rm -rf /tmp/v41_w_bench && mkdir -p /tmp/v41_w_bench"], check=True)
    env_tar = os.environ.copy()
    env_tar["COPYFILE_DISABLE"] = "1"
    tp = subprocess.Popen(["tar", "--no-xattrs", "-cf", "-", "-C", str(stage), "."], stdout=subprocess.PIPE, env=env_tar)
    sp = subprocess.Popen(["ssh", "z390", "tar xf - -C /tmp/v41_w_bench"], stdin=tp.stdout)
    tp.stdout.close()
    assert tp.wait() == 0 and sp.wait() == 0

    subprocess.run(["ssh", "z390", "python3 /tmp/v41_w_bench/run_z390.py"], check=True)
    subprocess.run(["scp", "z390:/tmp/v41_w_bench/results.json", args.out_json], check=True)

    res = json.loads(Path(args.out_json).read_text())
    # Attach local LLVM 11 TTI to straight rows
    for r in res:
        if r["ctx"] == "straight":
            ir_txt, pat = ir_by_cid[r["cid"]]
            r["llvm11_tti"] = query_local_llvm11_tti(ir_txt, pat)
    Path(args.out_json).write_text(json.dumps(res, indent=2))

    # Print summary table
    by_cid = {}
    for r in res:
        by_cid.setdefault(r["cid"], {})[r["ctx"]] = r

    print(f"\n{'Case':26s} {'Grp':9s} | {'Str(all/nw)':11s} {'Div(all/nw)':11s} | {'v4.0':5s} {'L11_TP':6s} {'R18_CS':6s} {'R18_TP':6s} | Opcode Diff (straight)")
    print("-" * 130)
    for cid, d in by_cid.items():
        rs, rd = d["straight"], d["in_div_br"]
        if not rs.get("ok") or not rd.get("ok"):
            print(f"{cid:26s} {rs['group']:9s} | FAIL: str={rs.get('error','ok')[:40]} div={rd.get('error','ok')[:40]}")
            continue
        s_str = f"{rs['delta_isa']:+3d}/{rs['delta_no_wait']:+3d}"
        s_div = f"{rd['delta_isa']:+3d}/{rd['delta_no_wait']:+3d}"
        l11_tp = str(rs.get("llvm11_tti", {}).get("throughput", "N/A"))
        r18_cs = str(rs.get("rocm18_tti", {}).get("code-size", "N/A"))
        r18_tp = str(rs.get("rocm18_tti", {}).get("throughput", "N/A"))
        od = ", ".join(f"{k}:{v:+d}" for k, v in list(rs["op_diff"].items())[:6])
        if len(rs["op_diff"]) > 6:
            od += f" ...(+{len(rs['op_diff'])-6})"
        flag = " [CTX-DIFF]" if rs["delta_no_wait"] != rd["delta_no_wait"] else ""
        print(f"{cid:26s} {rs['group']:9s} | {s_str:11s} {s_div:11s} | {rs['v4_w']:5.1f} {l11_tp:>6s} {r18_cs:>6s} {r18_tp:>6s} | {od}{flag}")


if __name__ == "__main__":
    main()
