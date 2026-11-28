#!/usr/bin/env python3
"""Automated IR CodeGen invariant & regression test suite for DDG-CFMelder.

Runs `opt -cfmelder -cfmelder-b2b-mode=ddg -cfmelder-multiway-mode=auto -verify`
(WITHOUT post-pass instcombine/O3) on every test_b2b/*.ll case and verifies:
  1. Zero `select i1 %not, ...` where `%not = xor i1 ..., true`
  2. Zero `br i1 %not, ...` where `%not = xor i1 ..., true`
  3. Zero trivial/degenerate selects (`select c, x, x`, `select c, undef, ...`,
     `select c, ..., undef`, `select i1 true/false, ...`, `select c, true, false`)
  4. Zero dead synthesized CFMelder instructions (`b2b.*`, `mw.*`, `r2r.*`,
     `ddg.flat.*`, `merged.select*`) with 0 uses
  5. Targeted structural assertions for key tests (11..15).
"""

import glob
import os
import re
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OPT = os.path.join(REPO_ROOT, "build", "bin", "opt")
TEST_DIR = os.path.join(REPO_ROOT, "test_b2b")

SYNTH_PREFIXES = ("b2b.", "mw.", "r2r.", "ddg.flat.", "merged.select")


def split_functions(ir_text):
    funcs = {}
    cur_name = None
    cur_lines = []
    for line in ir_text.splitlines():
        m = re.match(r"^define\s+.*@([A-Za-z0-9_.$]+)\(", line)
        if m:
            cur_name = m.group(1)
            cur_lines = [line]
        elif cur_name is not None:
            cur_lines.append(line)
            if line.strip() == "}":
                funcs[cur_name] = "\n".join(cur_lines)
                cur_name = None
                cur_lines = []
    return funcs


def check_function_invariants(fname, fn_text):
    errors = []
    lines = fn_text.splitlines()

    # 1. Collect all `xor i1 X, true` (or `xor i1 true, X`) definitions
    not_defs = set()
    synth_defs = []
    for line in lines:
        s = line.strip()
        m_not = re.match(
            r"^(%[A-Za-z0-9_.$]+)\s*=\s*xor\s+i1\s+(?:([^,]+),\s*true|true,\s*([^,\s]+))",
            s,
        )
        if m_not:
            not_defs.add(m_not.group(1))

        m_def = re.match(r"^(%([A-Za-z0-9_.$]+))\s*=", s)
        if m_def:
            raw_name = m_def.group(2)
            if raw_name.startswith(SYNTH_PREFIXES):
                synth_defs.append((m_def.group(1), s))

    # 2. Check for select(not, ...), br(not, ...), trivial/undef/same-op selects
    for line in lines:
        s = line.strip()
        m_sel = re.match(
            r"^(?:%[A-Za-z0-9_.$]+\s*=\s*)?select\s+i1\s+([^,]+),\s*[^,]+\s+([^,]+),\s*[^,]+\s+([^,\s]+)",
            s,
        )
        if m_sel:
            cond, tv, fv = (
                m_sel.group(1).strip(),
                m_sel.group(2).strip(),
                m_sel.group(3).strip(),
            )
            if cond in not_defs:
                errors.append(f"[{fname}] select uses negated cond {cond}: {s}")
            if cond in ("true", "false"):
                errors.append(f"[{fname}] select has constant cond: {s}")
            if tv == fv:
                errors.append(f"[{fname}] select has identical operands: {s}")
            if tv == "undef" or fv == "undef":
                errors.append(f"[{fname}] select has undef operand: {s}")
            if tv == "true" and fv == "false":
                errors.append(f"[{fname}] trivial select i1 c, true, false: {s}")

        m_br = re.match(r"^br\s+i1\s+([^,]+),\s*label\s+([^,]+),\s*label\s+([^\s,]+)", s)
        if m_br:
            cond = m_br.group(1).strip()
            if cond in not_defs:
                errors.append(f"[{fname}] br uses negated cond {cond}: {s}")

    # 3. Check for dead synthesized instructions (defined once, never referenced)
    body_text = "\n".join(lines)
    for var, def_line in synth_defs:
        # Count occurrences of exact SSA token `var` not followed by identifier char
        pat = re.compile(re.escape(var) + r"(?![A-Za-z0-9_.$])")
        uses = len(pat.findall(body_text)) - 1  # subtract definition itself
        if uses <= 0:
            errors.append(f"[{fname}] dead synthesized instruction: {def_line}")

    return errors


def check_targeted_cases(case_name, funcs):
    errors = []

    if case_name == "11_multiway_monotonic_8way.ll":
        fn = next(iter(funcs.values()))
        cbrs = len(re.findall(r"\bbr i1\b", fn))
        xors = len(re.findall(r"=\s*xor\s+i1\b", fn))
        if cbrs != 0:
            errors.append(f"[{case_name}] expected 0 cond branches, got {cbrs}")
        if xors != 0:
            errors.append(f"[{case_name}] expected 0 xor i1 ops, got {xors}")

    elif case_name == "12_multiway_heterogeneous_switch.ll":
        fn = next(iter(funcs.values()))
        loads = len(re.findall(r"=\s*load\b", fn))
        if loads > 3:
            errors.append(f"[{case_name}] expected <=3 loads after 8->3 clustering, got {loads}")

    elif case_name == "13_occupancy_cliff_guard.ll":
        fn = next(iter(funcs.values()))
        cbrs = len(re.findall(r"\bbr i1\b", fn))
        if cbrs != 1:
            errors.append(f"[{case_name}] expected 128-VGPR cliff merge to be rejected (1 br i1), got {cbrs}")

    elif case_name == "14_clean_codegen_predicates.ll":
        f1 = funcs["diamond_negated_cond"]
        if re.search(r"\bbr i1\b", f1):
            errors.append("[14/diamond_negated_cond] expected canonical diamond to merge (0 br i1)")
        if re.search(r"=\s*xor\s+i1\b", f1):
            errors.append("[14/diamond_negated_cond] expected dead xor i1 to be eliminated")

        f2 = funcs["ladder_4way_prefix_or"]
        ors = len(re.findall(r"=\s*or\s+i1\b", f2))
        xors = len(re.findall(r"=\s*xor\s+i1\b", f2))
        ands = len(re.findall(r"=\s*and\s+i1\b", f2))
        loads = len(re.findall(r"=\s*load\b", f2))
        if loads != 1:
            errors.append(f"[14/ladder_4way_prefix_or] expected 3 prefix loads merged -> 1, got {loads}")
        if ors != 2 or xors != 0 or ands != 0:
            errors.append(
                f"[14/ladder_4way_prefix_or] expected 2 ORs, 0 XORs, 0 ANDs; got {ors} OR, {xors} XOR, {ands} AND"
            )

        f3 = funcs["r2r_flipped_negated_cond"]
        loads3 = len(re.findall(r"=\s*load\b", f3))
        xors3 = len(re.findall(r"=\s*xor\s+i1\b", f3))
        if loads3 != 1:
            errors.append(f"[14/r2r_flipped_negated_cond] expected flipped R2R to merge (1 load), got {loads3}")
        if xors3 != 0:
            errors.append(f"[14/r2r_flipped_negated_cond] expected double-not unwrap (0 xor i1), got {xors3}")

    elif case_name == "15_cold_prologue_hot_loop_guard.ll":
        fn = next(iter(funcs.values()))
        # Cold prologue should remain unmerged (cold.then / cold.else preserved),
        # while the hot loop diamond (loop.then / loop.else) must merge!
        if "cold.then:" not in fn or "cold.else:" not in fn:
            errors.append("[15_cold_prologue_hot_loop_guard] cold prologue was unexpectedly merged")
        if "loop.then:" in fn or "loop.else:" in fn:
            errors.append("[15_cold_prologue_hot_loop_guard] hot loop diamond failed to merge")

    elif case_name == "16_hardening_edge_cases.ll":
        f1 = funcs["switch_multi_direct_join_phi"]
        loads1 = len(re.findall(r"=\s*load\b", f1))
        if loads1 != 1:
            errors.append(f"[16/switch_multi_direct_join_phi] expected 2 arms merged -> 1 load, got {loads1}")

        f2 = funcs["diamond_convergent_and_sdiv"]
        if "b2b.then:" not in f2:
            errors.append("[16/diamond_convergent_and_sdiv] expected convergent+sdiv isolated in b2b.then")
        if not re.search(r"b2b\.then:[\s\S]*readfirstlane[\s\S]*sdiv", f2):
            errors.append("[16/diamond_convergent_and_sdiv] expected readfirstlane followed by sdiv inside b2b.then")

        f3 = funcs["diamond_speculate_drops_nnan_ninf"]
        if re.search(r"\bnnan\b|\bninf\b", f3):
            errors.append("[16/diamond_speculate_drops_nnan_ninf] speculated fadd retained nnan/ninf flags")
        if re.search(r"\bbr i1\b", f3):
            errors.append("[16/diamond_speculate_drops_nnan_ninf] expected canonical diamond to merge (0 br i1)")

        f4 = funcs["r2r_shared_dead_not"]
        if re.search(r"=\s*xor\s+i1\b", f4):
            errors.append("[16/r2r_shared_dead_not] expected shared dead xor i1 to be eliminated")
        loads4 = len(re.findall(r"=\s*load\b", f4))
        if loads4 != 1:
            errors.append(f"[16/r2r_shared_dead_not] expected 2 loads merged -> 1, got {loads4}")

    elif case_name == "21_scheduler_invariance_and_fp64_cost.ll":
        f1 = funcs["test_no_shadowing_and_fp64_div"]
        fdivs = len(re.findall(r"=\s*fdiv\s+double\b", f1))
        if fdivs != 2:
            errors.append(f"[21/test_no_shadowing_and_fp64_div] expected 4 fdiv double merged -> 2, got {fdivs}")
        if re.search(r"\bbr i1\b", f1):
            errors.append("[21/test_no_shadowing_and_fp64_div] expected branchless merge (0 br i1; pure fadd double speculated & no i1 shadowing)")

    elif case_name == "22_multi_arch_occupancy_profiles.ll":
        f_gcn = funcs["cliff_gfx906"]
        f_rdna = funcs["cliff_gfx1100"]
        loads_gcn = len(re.findall(r"=\s*load\b", f_gcn))
        loads_rdna = len(re.findall(r"=\s*load\b", f_rdna))
        if loads_gcn != 5:
            errors.append(f"[22/cliff_gfx906] expected occupancy cliff to reject merge (5 loads kept), got {loads_gcn}")
        if loads_rdna != 3:
            errors.append(f"[22/cliff_gfx1100] expected RDNA3 (1536 VGPRs/SIMD) to accept merge (3 loads), got {loads_rdna}")

    elif case_name == "23_switch_b2b_and_loop_backedge_guards.ll":
        f1 = funcs["b2b_non_diamond_switch_left"]
        f2 = funcs["b2b_non_diamond_branch_left_switch_right"]
        f3 = funcs["opaque_tail_separate_loop_header_guard"]
        if len(re.findall(r"=\s*load\b", f1)) != 1:
            errors.append("[23/b2b_non_diamond_switch_left] expected 2 loads merged -> 1")
        if re.search(r"=\s*xor\s+i1\b", f1):
            errors.append("[23/b2b_non_diamond_switch_left] expected dead negated cond xor i1 eliminated")
        if len(re.findall(r"=\s*load\b", f2)) != 1:
            errors.append("[23/b2b_non_diamond_branch_left_switch_right] expected 2 loads merged -> 1")
        if "mw.elseif.gate:" in f3 or len(re.findall(r"=\s*load\b", f3)) != 2:
            errors.append("[23/opaque_tail_separate_loop_header_guard] hot-loop latch was unexpectedly spliced by opaque-tail else-if")

    return errors


def main():
    ll_files = sorted(glob.glob(os.path.join(TEST_DIR, "*.ll")))
    if not ll_files:
        print("No .ll files found in", TEST_DIR)
        return 1

    total_errors = []
    for path in ll_files:
        name = os.path.basename(path)
        cmd = [
            OPT,
            "-cfmelder",
            "-cfmelder-b2b-mode=ddg",
            "-cfmelder-multiway-mode=auto",
            "-verify",
            "-S",
            path,
            "-o",
            "-",
        ]
        proc = subprocess.run(
            cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True
        )
        if proc.returncode != 0:
            total_errors.append(f"[{name}] opt failed (rc={proc.returncode}): {proc.stderr.strip()}")
            continue

        funcs = split_functions(proc.stdout)
        case_errs = []
        for fname, fn_text in funcs.items():
            case_errs.extend(check_function_invariants(f"{name}:{fname}", fn_text))
        case_errs.extend(check_targeted_cases(name, funcs))

        status = "PASS" if not case_errs else "FAIL"
        print(f"  [{status}] {name:<42} ({len(funcs)} fn)")
        total_errors.extend(case_errs)

    print("-" * 60)
    if total_errors:
        print(f"FAILED with {len(total_errors)} invariant violation(s):")
        for e in total_errors:
            print("  *", e)
        return 1

    print(f"ALL {len(ll_files)} TEST FILES PASSED ALL IR CODEGEN INVARIANTS!")
    return 0


if __name__ == "__main__":
    sys.exit(main())
