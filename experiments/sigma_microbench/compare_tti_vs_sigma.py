#!/usr/bin/env python3
"""
Query AMDGPU TTI `getCmpSelInstrCost` (TCK_CodeSize & TCK_RecipThroughput) for
all 54 select microbenchmark cases in `measure_gfx906_sigma.py` and compare
side-by-side against the empirically measured `gfx906` direct sigma table.

Queries BOTH:
  - Local LLVM 11 `build/bin/opt -analyze -cost-model` (exact TTI available to CFMelder)
  - Remote ROCm 6.3.4 `/opt/rocm/llvm/bin/opt -passes="print<cost-model>"` on z390
"""

import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(SCRIPT_DIR))
import measure_gfx906_sigma as ms

LOCAL_OPT = "/Users/chh/.gemini/antigravity/scratch/cgo22ae-darm-code/build/bin/opt"


def sanitize_for_llvm11(ir_text):
    # LLVM 11 doesn't recognize -G1 in ROCm 6.3.4 datalayout
    return ir_text.replace("-S32-A5-G1-ni:7", "-S32-A5-ni:7")


def parse_select_cost(stdout_text):
    # Find the target `%res = select ...` (or `%res_i1 = select ...`) line in cost-model output
    # Note: anchor select is `%c_anc = select ...`; skip it!
    for line in stdout_text.splitlines():
        if "Cost Model: Found an estimated cost of" in line and "select " in line:
            if "%c_anc " in line or "%anc" in line:
                continue
            m = re.search(r"estimated cost of\s+(\S+)\s+for instruction:\s+(.*)", line)
            if m:
                val = m.group(1)
                return (int(val) if val.isdigit() else val), m.group(2).strip()
    return "N/A", ""


def query_local_llvm11(ir_text, cost_kind):
    ir11 = sanitize_for_llvm11(ir_text)
    cmd = [
        LOCAL_OPT, "-analyze", "-cost-model",
        "-mtriple=amdgcn-amd-amdhsa", "-mcpu=gfx906",
        f"-cost-kind={cost_kind}",
    ]
    r = subprocess.run(cmd, input=ir11, capture_output=True, text=True)
    if r.returncode != 0:
        return f"ERR:{r.stderr.strip()[:60]}", ""
    # LLVM 11 -analyze prints to stdout (or stderr)
    return parse_select_cost(r.stdout + "\n" + r.stderr)


def query_z390_rocm18(cases_ir, host="z390"):
    work = Path("/tmp/u1a_tti_query")
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    for cid, ir in cases_ir.items():
        (work / f"{cid}.ll").write_text(ir)

    env = os.environ.copy()
    env["COPYFILE_DISABLE"] = "1"
    tar_in = subprocess.run(
        ["tar", "--no-xattrs", "-C", str(work), "-cf", "-", "."],
        capture_output=True, check=True, env=env
    )
    remote = r"""
set -e
rm -rf /tmp/u1a_tti_query
mkdir -p /tmp/u1a_tti_query
cd /tmp/u1a_tti_query
tar -xf -
for kind in code-size throughput; do
  for f in *.ll; do
    b="${f%.ll}"
    echo "===CASE ${kind} ${b}==="
    /opt/rocm/llvm/bin/opt -passes="print<cost-model>" -disable-output \
      -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906 -cost-kind="${kind}" "$f" 2>&1 || true
  done
done
"""
    res = subprocess.run(["ssh", host, remote], input=tar_in.stdout, capture_output=True, check=True)
    txt = res.stdout.decode("utf-8", errors="replace")
    out = {"code-size": {}, "throughput": {}}
    cur_kind, cur_cid, buf = None, None, []
    for ln in txt.splitlines():
        m = re.match(r"^===CASE (\S+) (\S+)===$", ln)
        if m:
            if cur_kind and cur_cid:
                out[cur_kind][cur_cid] = parse_select_cost("\n".join(buf))[0]
            cur_kind, cur_cid, buf = m.group(1), m.group(2), []
        else:
            buf.append(ln)
    if cur_kind and cur_cid:
        out[cur_kind][cur_cid] = parse_select_cost("\n".join(buf))[0]
    return out


def main():
    raw_results = json.load(open(SCRIPT_DIR / "gfx906_sigma_results.json"))
    direct_map = {}
    for row in raw_results:
        if row["ctx"] == "straight":
            direct_map[row["cid"]] = row

    all_cases = ms.build_all_cases()
    # Keep straight-line (54 unique select cases)
    cases_54 = []
    cases_ir = {}
    for full_id, cid, group, ctx, desc, base_ir, targ_ir in all_cases:
        if ctx == "straight":
            cases_54.append({"cid": cid, "group": group, "desc": desc, "targ_ir": targ_ir})
            cases_ir[cid] = targ_ir

    print(f"Total unique select cases: {len(cases_54)}")
    rocm18 = query_z390_rocm18(cases_ir)

    rows = []
    mism_11_cs = mism_11_tp = mism_18_cs = mism_18_tp = 0
    print(f"\n{'#':>2} {'Case ID':<34} {'Direct':>6} | {'L11_CS':>6} {'L11_TP':>6} | {'R18_CS':>6} {'R18_TP':>6} | Status")
    print("-" * 102)
    for idx, c in enumerate(cases_54, 1):
        cid = c["cid"]
        direct = direct_map[cid]["delta_isa"]
        l11_cs, inst_s = query_local_llvm11(c["targ_ir"], "code-size")
        l11_tp, _ = query_local_llvm11(c["targ_ir"], "throughput")
        r18_cs = rocm18["code-size"].get(cid, "N/A")
        r18_tp = rocm18["throughput"].get(cid, "N/A")

        eq_11_cs = (l11_cs == direct)
        eq_11_tp = (l11_tp == direct)
        eq_18_cs = (r18_cs == direct)
        eq_18_tp = (r18_tp == direct)
        if not eq_11_cs: mism_11_cs += 1
        if not eq_11_tp: mism_11_tp += 1
        if not eq_18_cs: mism_18_cs += 1
        if not eq_18_tp: mism_18_tp += 1

        flags = []
        if not eq_11_cs: flags.append(f"L11_CS({l11_cs}!= {direct})")
        if not eq_11_tp: flags.append(f"L11_TP({l11_tp}!={direct})")
        status = "MATCH" if (eq_11_cs and eq_11_tp) else ("DIFF: " + ", ".join(flags))
        print(f"{idx:2d} {cid:<34} {direct:>6} | {str(l11_cs):>6} {str(l11_tp):>6} | {str(r18_cs):>6} {str(r18_tp):>6} | {status}")
        rows.append({
            "cid": cid, "group": c["group"], "desc": c["desc"],
            "direct": direct,
            "llvm11_code_size": l11_cs, "llvm11_throughput": l11_tp,
            "rocm18_code_size": r18_cs, "rocm18_throughput": r18_tp,
            "select_ir": inst_s,
        })

    print("-" * 102)
    print(f"Mismatches vs Direct (out of {len(cases_54)}):")
    print(f"  LLVM 11 (in-tree CFMelder TTI): TCK_CodeSize = {mism_11_cs}/{len(cases_54)}, TCK_RecipThroughput = {mism_11_tp}/{len(cases_54)}")
    print(f"  ROCm 6.3.4 (LLVM 18 TTI)      : TCK_CodeSize = {mism_18_cs}/{len(cases_54)}, TCK_RecipThroughput = {mism_18_tp}/{len(cases_54)}")

    (SCRIPT_DIR / "tti_vs_direct_sigma.json").write_text(json.dumps({
        "summary": {
            "n_cases": len(cases_54),
            "llvm11_cs_mismatches": mism_11_cs,
            "llvm11_tp_mismatches": mism_11_tp,
            "rocm18_cs_mismatches": mism_18_cs,
            "rocm18_tp_mismatches": mism_18_tp,
        },
        "rows": rows,
    }, indent=2))


if __name__ == "__main__":
    main()
