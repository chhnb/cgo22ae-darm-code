#!/usr/bin/env python3
"""Unified CFMelder Kernel Evaluation Harness (LLVM 12 + ROCm 6.3.3 gfx906).

Supports both `.ll` IR files and `.hip`/`.cu` device source files.
For each input kernel, evaluates 3 modes (Base, DARM-SW, DDG-Ours):
  1. Optional HIP/CUDA -> LLVM 12 AMDGPU IR compilation via clang + shim
  2. Runs CFMelder (`-verify -stats`) and verifies zero IR codegen invariant
     violations on DDG-Ours via verify_codegen_invariants.py
  3. Lowers to AMDGPU ISA (`gfx906`) + `.hsaco` using ROCm 6.3.3 backend
     (`opt -O3` + `llc` + `ld.lld`), or falls back to local LLVM 12 `llc`
  4. Reports Meld/B2B/R2R/B2R/MW, VGPR, SGPR, Spill, Waves/SIMD, EXEC,
     Mask, VMEM, ISA counts, and optionally runs a GPU benchmark command.
"""

import argparse
import json
import os
import re
import subprocess
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(SCRIPT_DIR)
sys.path.insert(0, SCRIPT_DIR)
import verify_codegen_invariants as vci

def _detect_rocm_llvm_bin():
    if os.environ.get("ROCM_LLVM_BIN"):
        return os.environ["ROCM_LLVM_BIN"]
    for root in (os.environ.get("ROCM_PATH"), "/opt/rocm-6.3.3", "/opt/rocm"):
        if not root:
            continue
        for sub in ("lib/llvm/bin", "llvm/bin"):
            cand = os.path.join(root, sub)
            if os.path.exists(os.path.join(cand, "llc")):
                return cand
    return "/opt/rocm-6.3.3/llvm/bin"


LLVM12_BIN = os.path.join(REPO_ROOT, "build", "bin")
ROCM_LLVM_BIN = _detect_rocm_llvm_bin()
SHIM_PATH = os.path.join(SCRIPT_DIR, "hip_dev_shim_ext.h")


def run_cmd(cmd, cwd=None, check=True):
    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if check and p.returncode != 0:
        raise RuntimeError(
            f"CMD FAILED (rc={p.returncode}): {' '.join(cmd)}\n"
            f"STDOUT:\n{p.stdout[-1500:]}\nSTDERR:\n{p.stderr[-1500:]}"
        )
    return p


def estimate_waves(vgprs, mcpu="gfx906"):
    if mcpu.startswith(("gfx90a", "gfx94")):
        regs, gran, max_w = 512, 8, 8
    elif mcpu.startswith("gfx908"):
        regs, gran, max_w = 256, 4, 8
    elif mcpu.startswith("gfx11"):
        regs, gran, max_w = 1536, 12, 16
    elif mcpu.startswith("gfx10"):
        regs, gran, max_w = 1024, 8, (20 if mcpu.startswith("gfx101") else 16)
    else:
        regs, gran, max_w = 256, 4, 10
    if vgprs <= 0:
        return max_w
    alloc = ((vgprs + gran - 1) // gran) * gran
    if alloc > 256 or alloc > regs:
        return 1
    return min(max_w, max(1, regs // alloc))


def parse_isa_metrics(isa_text, mcpu="gfx906"):
    # Support both ROCm LLVM 18 (.vgpr_count / .amdhsa_next_free_vgpr) and LLVM 12
    vgprs = [int(x) for x in re.findall(r"(?:\.vgpr_count:|\.amdhsa_next_free_vgpr)\s+(\d+)", isa_text)]
    sgprs = [int(x) for x in re.findall(r"(?:\.sgpr_count:|\.amdhsa_next_free_sgpr)\s+(\d+)", isa_text)]
    spills = [
        int(x)
        for x in re.findall(
            r"(?:\.scratch_segment_size:|\.private_segment_fixed_size:|\.amdhsa_private_segment_fixed_size)\s+(\d+)",
            isa_text,
        )
    ]
    vgpr = max(vgprs) if vgprs else 0
    sgpr = max(sgprs) if sgprs else 0
    spill = max(spills) if spills else 0

    exec_ops = 0
    cndmask = 0
    vmem = 0
    total_isa = 0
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
        instr = s.split(";")[0].strip()
        if not instr:
            continue
        op = instr.split()[0]
        total_isa += 1
        if "exec" in instr and op.startswith(
            ("s_and_saveexec", "s_or_b64", "s_or_b32", "s_xor_b64", "s_xor_b32", "s_andn2_b64", "s_andn2_b32")
        ):
            exec_ops += 1
        if op.startswith("v_cndmask"):
            cndmask += 1
        if op.startswith(
            ("global_load", "global_store", "flat_load", "flat_store", "buffer_load", "buffer_store", "image_")
        ):
            vmem += 1
    return {
        "vgpr": vgpr,
        "sgpr": sgpr,
        "spill": spill,
        "waves": estimate_waves(vgpr, mcpu),
        "exec": exec_ops,
        "mask": cndmask,
        "vmem": vmem,
        "isa": total_isa,
    }


def parse_cfmelder_stats(stderr_text):
    def get_stat(pattern):
        m = re.search(pattern, stderr_text)
        return int(m.group(1)) if m else 0

    mw_merges = sum(int(x) for x in re.findall(r"MultiWayMelder: completed (\d+) merges", stderr_text))
    pure_flat = len(re.findall(r"DDG-B2B pure-diamond flatten", stderr_text))
    return {
        "meld": get_stat(r"(\d+)\s+cfmelder\s+-\s+Number of profitable meldings performed"),
        "b2b": get_stat(r"(\d+)\s+cfmelder\s+-\s+Number of profitable basic block to basic block meldings"),
        "r2r": get_stat(r"(\d+)\s+cfmelder\s+-\s+Number of profitable region to region meldings"),
        "b2r": get_stat(r"(\d+)\s+cfmelder\s+-\s+Number of profitable basic block to region meldings"),
        "mw": mw_merges,
        "flat": pure_flat,
    }


def compile_hip_to_ir(hip_path, out_ll, mcpu="gfx906", extra_flags=None):
    clang = os.path.join(LLVM12_BIN, "clang")
    cmd = [
        clang,
        "-x",
        "hip",
        "--cuda-device-only",
        f"--offload-arch={mcpu}",
        "-nogpulib",
        "-nogpuinc",
        "-fms-extensions",
        "-O3",
        "-include",
        SHIM_PATH,
        "-I",
        os.path.dirname(os.path.abspath(hip_path)),
    ]
    if extra_flags:
        cmd.extend(extra_flags)
    cmd.extend(["-S", "-emit-llvm", hip_path, "-o", out_ll])
    run_cmd(cmd)


def eval_single_kernel(input_path, out_dir, mcpu="gfx906", extra_clang_flags=None, sim_thresh="0.2", modes=None):
    os.makedirs(out_dir, exist_ok=True)
    name = os.path.splitext(os.path.basename(input_path))[0]

    base_input_ll = input_path
    if not input_path.endswith(".ll"):
        base_input_ll = os.path.join(out_dir, f"{name}.input.ll")
        compile_hip_to_ir(input_path, base_input_ll, mcpu=mcpu, extra_flags=extra_clang_flags)

    opt12 = os.path.join(LLVM12_BIN, "opt")
    has_rocm = os.path.exists(os.path.join(ROCM_LLVM_BIN, "llc")) and os.path.exists(
        os.path.join(ROCM_LLVM_BIN, "opt")
    )
    be_opt = os.path.join(ROCM_LLVM_BIN, "opt") if has_rocm else opt12
    be_llc = os.path.join(ROCM_LLVM_BIN, "llc") if has_rocm else os.path.join(LLVM12_BIN, "llc")
    be_lld = os.path.join(ROCM_LLVM_BIN, "ld.lld") if has_rocm else None

    all_modes = [
        ("Base", []),
        (
            "DARM-SW",
            [
                "-cfmelder",
                "-cfmelder-b2b-mode=sw",
                f"--cf-merging-similarity-threshold={sim_thresh}",
                "-stats",
            ],
        ),
        (
            "DDG-Ours",
            [
                "-cfmelder",
                "-cfmelder-b2b-mode=ddg",
                "-cfmelder-multiway-mode=auto",
                f"--cf-merging-similarity-threshold={sim_thresh}",
                "-stats",
            ],
        ),
    ]
    if modes:
        all_modes = [m for m in all_modes if m[0] in modes]

    results = {}
    for mname, flags in all_modes:
        prefix = os.path.join(out_dir, f"{name}_{mname}")
        after_ll = f"{prefix}.ll"
        o3_ll = f"{prefix}_o3.ll"
        asm_s = f"{prefix}.s"
        obj_o = f"{prefix}.o"
        hsaco = f"{prefix}.hsaco"

        stats = {"meld": 0, "b2b": 0, "r2r": 0, "b2r": 0, "mw": 0, "flat": 0}
        inv_errors = []

        if flags:
            p = run_cmd([opt12] + flags + ["-verify", "-S", base_input_ll, "-o", after_ll], check=False)
            if p.returncode != 0:
                results[mname] = {
                    "error": f"opt rc={p.returncode}: {p.stderr[-400:].strip()}",
                    "stats": stats,
                    "isa": {"vgpr": 0, "sgpr": 0, "spill": 0, "waves": 0, "exec": 0, "mask": 0, "vmem": 0, "isa": 0},
                    "inv_errors": [],
                    "hsaco": None,
                }
                continue
            stats = parse_cfmelder_stats(p.stderr)
            if mname == "DDG-Ours":
                ir_text = open(after_ll).read()
                for fn, fn_txt in vci.split_functions(ir_text).items():
                    inv_errors.extend(vci.check_function_invariants(fn, fn_txt))
        else:
            run_cmd([opt12, "-verify", "-S", base_input_ll, "-o", after_ll])

        # Post-melding O3 cleanup + AMDGPU backend lowering
        run_cmd([be_opt, "-O3", "-S", after_ll, "-o", o3_ll])
        llc_common = [be_llc, o3_ll, "-O3", "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={mcpu}"]
        if has_rocm and mcpu.startswith("gfx9"):
            llc_common.append("-mattr=-xnack")
        run_cmd(llc_common + ["-filetype=asm", "-o", asm_s])

        isa = parse_isa_metrics(open(asm_s).read(), mcpu=mcpu)

        if be_lld and os.path.exists(be_lld):
            run_cmd(llc_common + ["-filetype=obj", "-o", obj_o])
            run_cmd([be_lld, "-shared", obj_o, "-o", hsaco])
        else:
            hsaco = None

        results[mname] = {
            "stats": stats,
            "isa": isa,
            "inv_errors": inv_errors,
            "after_ll": after_ll,
            "o3_ll": o3_ll,
            "asm_s": asm_s,
            "hsaco": hsaco,
        }

    return results


def print_table(case_name, results):
    hdr = (
        f"{'Case':<26} {'Mode':<9} | {'Meld':>4} {'B2B':>3} {'R2R':>3} {'B2R':>3} {'MW':>3} {'Flt':>3} | "
        f"{'VGPR':>4} {'SGPR':>4} {'Spill':>5} {'Wv':>2} {'EXEC':>4} {'Mask':>4} {'VMEM':>4} {'ISA':>5} | {'Inv':>3}"
    )
    print(hdr)
    print("-" * len(hdr))
    for mname, r in results.items():
        if "error" in r:
            print(f"{case_name:<26} {mname:<9} | CRASH ({r['error'].splitlines()[0][:70]})")
            continue
        st = r["stats"]
        isa = r["isa"]
        inv = len(r["inv_errors"])
        inv_str = "OK" if inv == 0 else f"E{inv}"
        print(
            f"{case_name:<26} {mname:<9} | {st['meld']:>4} {st['b2b']:>3} {st['r2r']:>3} {st['b2r']:>3} "
            f"{st['mw']:>3} {st['flat']:>3} | {isa['vgpr']:>4} {isa['sgpr']:>4} {isa['spill']:>5} "
            f"{isa['waves']:>2} {isa['exec']:>4} {isa['mask']:>4} {isa['vmem']:>4} {isa['isa']:>5} | {inv_str:>3}"
        )
        for e in r["inv_errors"][:5]:
            print(f"    [INV-ERR] {e}")


def main():
    ap = argparse.ArgumentParser(description="Unified CFMelder kernel evaluator")
    ap.add_argument("inputs", nargs="+", help="Input .ll or .hip/.cu kernel files")
    ap.add_argument("-o", "--out-dir", default="/tmp/cfmelder_eval", help="Working output directory")
    ap.add_argument("--mcpu", default="gfx906", help="AMDGPU target CPU (default: gfx906)")
    ap.add_argument("--clang-flag", action="append", default=[], help="Extra clang flag (repeatable)")
    ap.add_argument("--sim-thresh", default="0.2", help="CFMelder similarity threshold")
    ap.add_argument("--json", default="", help="Optional path to save JSON summary")
    ap.add_argument(
        "--bench-cmd",
        default="",
        help="Optional shell command template using {base}, {sw}, {ours} hsaco paths",
    )
    args = ap.parse_args()

    summary = {}
    for inp in args.inputs:
        case_name = os.path.splitext(os.path.basename(inp))[0]
        cdir = os.path.join(args.out_dir, case_name)
        try:
            res = eval_single_kernel(
                inp, cdir, mcpu=args.mcpu, extra_clang_flags=args.clang_flag, sim_thresh=args.sim_thresh
            )
            print_table(case_name, res)
            print()
            summary[case_name] = res
            if args.bench_cmd and res.get("Base", {}).get("hsaco"):
                cmd = args.bench_cmd.format(
                    base=res["Base"]["hsaco"],
                    sw=res["DARM-SW"]["hsaco"],
                    ours=res["DDG-Ours"]["hsaco"],
                )
                print(f"Running GPU bench: {cmd}")
                p = subprocess.run(cmd, shell=True)
                if p.returncode != 0:
                    print(f"[WARN] bench command exited with rc={p.returncode}")
        except Exception as exc:
            print(f"[ERROR] {case_name}: {exc}\n", file=sys.stderr)
            summary[case_name] = {"error": str(exc)}

    if args.json:
        with open(args.json, "w") as f:
            json.dump(summary, f, indent=2)


if __name__ == "__main__":
    main()
