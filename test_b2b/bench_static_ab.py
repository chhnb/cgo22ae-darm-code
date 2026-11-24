#!/usr/bin/env python3
"""Static A/B benchmark script comparing Baseline vs DARM-SW vs DDG-B2B
at both LLVM IR level and AMDGPU (ROCm) ISA level (vgpr/sgpr/spills/EXEC/cndmask)."""

import glob
import os
import re
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD_BIN = os.path.join(REPO_ROOT, "build", "bin")
OPT = os.path.join(BUILD_BIN, "opt")
LLC = os.path.join(BUILD_BIN, "llc")
MCPU = os.environ.get("AMDGPU_MCPU", "gfx908")


def run_cmd(cmd, stdin_text=None):
    proc = subprocess.run(
        cmd,
        input=stdin_text,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    return proc.returncode, proc.stdout, proc.stderr


def parse_ir_metrics(ir_text):
    lines = ir_text.splitlines()
    in_fn = False
    bbs = 0
    insts = 0
    cond_brs = 0
    selects = 0
    phis = 0
    memops = 0

    for line in lines:
        s = line.strip()
        if s.startswith("define "):
            in_fn = True
            bbs = 0
            continue
        if in_fn and s == "}":
            in_fn = False
            continue
        if not in_fn or not s or s.startswith(";"):
            continue
        if re.match(r"^[A-Za-z0-9_.-]+:\s*(;.*)?$", s):
            bbs += 1
            continue
        insts += 1
        if re.search(r"\bbr i1\b", s):
            cond_brs += 1
        if " = select " in s or s.startswith("select "):
            selects += 1
        if " = phi " in s:
            phis += 1
        if " = load " in s or s.startswith("store "):
            memops += 1

    return {
        "ir_bb": bbs,
        "ir_inst": insts,
        "ir_cbr": cond_brs,
        "ir_sel": selects,
        "ir_phi": phis,
        "ir_mem": memops,
    }


def parse_isa_metrics(isa_text):
    vgpr = 0
    sgpr = 0
    scratch = 0
    exec_ops = 0
    cbranch = 0
    cndmask = 0
    vmem = 0
    total_isa = 0

    m = re.search(r"\.amdhsa_next_free_vgpr\s+(\d+)", isa_text)
    if m:
        vgpr = int(m.group(1))
    else:
        m = re.search(r"; NumVgprs:\s*(\d+)", isa_text)
        if m:
            vgpr = int(m.group(1))

    m = re.search(r"\.amdhsa_next_free_sgpr\s+(\d+)", isa_text)
    if m:
        sgpr = int(m.group(1))
    else:
        m = re.search(r"; NumSgprs:\s*(\d+)", isa_text)
        if m:
            sgpr = int(m.group(1))

    m = re.search(r"\.amdhsa_private_segment_fixed_size\s+(\d+)", isa_text)
    if m:
        scratch = int(m.group(1))

    in_code = False
    for line in isa_text.splitlines():
        s = line.strip()
        if s.startswith(".type") and "@function" in s:
            in_code = True
            continue
        if s.startswith(".Lfunc_end"):
            in_code = False
            continue
        if not in_code or not s or s.startswith(";") or s.startswith(".") or s.endswith(":"):
            continue
        # Strip inline comment
        instr = s.split(";")[0].strip()
        if not instr:
            continue
        op = instr.split()[0]
        total_isa += 1
        if "exec" in instr and (
            op.startswith("s_and_saveexec")
            or op.startswith("s_or_b64")
            or op.startswith("s_or_b32")
            or op.startswith("s_xor_b64")
            or op.startswith("s_xor_b32")
            or op.startswith("s_andn2_b64")
            or op.startswith("s_andn2_b32")
        ):
            exec_ops += 1
        if op.startswith("s_cbranch"):
            cbranch += 1
        if op.startswith("v_cndmask"):
            cndmask += 1
        if op.startswith(("global_load", "global_store", "flat_load", "flat_store", "buffer_load", "buffer_store")):
            vmem += 1

    return {
        "vgpr": vgpr,
        "sgpr": sgpr,
        "spill": scratch,
        "exec_ops": exec_ops,
        "s_cbr": cbranch,
        "cndmask": cndmask,
        "vmem": vmem,
        "isa_inst": total_isa,
    }


def evaluate_case(ll_file, mode_name, opt_flags):
    rc, opt_ir, opt_err = run_cmd([OPT, "-S"] + opt_flags + ["-verify", ll_file])
    if rc != 0:
        return None, f"opt failed ({mode_name}): {opt_err}"

    ir_m = parse_ir_metrics(opt_ir)

    rc, isa_out, llc_err = run_cmd(
        [LLC, "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={MCPU}", "-O3", "-o", "-"],
        stdin_text=opt_ir,
    )
    if rc != 0:
        return None, f"llc failed ({mode_name}): {llc_err}"

    isa_m = parse_isa_metrics(isa_out)
    return {**ir_m, **isa_m}, opt_err


def main():
    test_dir = os.path.dirname(os.path.abspath(__file__))
    files = sorted(glob.glob(os.path.join(test_dir, "*.ll")))
    if len(sys.argv) > 1:
        files = sys.argv[1:]

    modes = [
        ("Baseline", []),
        ("DARM-SW ", ["-cfmelder", "-cfmelder-b2b-mode=sw"]),
        ("DDG-B2B ", ["-cfmelder", "-cfmelder-b2b-mode=ddg"]),
    ]

    print(f"=== Static IR & AMDGPU ISA Comparison (Target: {MCPU}) ===\n")
    header = (
        f"{'Case':<26} {'Mode':<9} | "
        f"{'BB':>2} {'cBr':>3} {'Sel':>3} {'PHI':>3} {'Mem':>3} | "
        f"{'VGPR':>4} {'SGPR':>4} {'Spill':>5} {'EXEC':>4} {'sBr':>3} {'Mask':>4} {'VMEM':>4} {'ISA':>4}"
    )
    print(header)
    print("-" * len(header))

    for f in files:
        name = os.path.basename(f).replace(".ll", "")
        for mode_name, flags in modes:
            res, err = evaluate_case(f, mode_name, flags)
            if res is None:
                print(f"{name:<26} {mode_name:<9} | ERROR: {err.strip().splitlines()[-1]}")
                continue
            print(
                f"{name:<26} {mode_name:<9} | "
                f"{res['ir_bb']:>2} {res['ir_cbr']:>3} {res['ir_sel']:>3} {res['ir_phi']:>3} {res['ir_mem']:>3} | "
                f"{res['vgpr']:>4} {res['sgpr']:>4} {res['spill']:>5} {res['exec_ops']:>4} "
                f"{res['s_cbr']:>3} {res['cndmask']:>4} {res['vmem']:>4} {res['isa_inst']:>4}"
            )
        print("-" * len(header))


if __name__ == "__main__":
    main()
