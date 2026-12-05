#!/usr/bin/env python3
# Replays historical ILP plans with alternate select formulas.
# Validates SelectSigmaTable sensitivity without calibrating a new constant.
"""
U1a Step 3: Offline validation of the empirically derived gfx906 sigma table
(BEFORE modifying the compiler main path).

Re-solves all 438 Certified emitted blocks (+ rsbench_faddeeva if.then11),
explicitly tracking:
  - pcm_bs32 for.body25
  - All 65 U0 multi-solution blocks
  - All 21 historical diff blocks (task3_cost_fidelity.json)
  - All 438 Certified blocks across 33 configs

For every block whose optimal matching changes vs v3.0, emits its IR via
`opt -darm-ilp-plan` (all other blocks keep v3.0 plans) and compiles to
gfx906 on z390 (ROCm 6.3.4 opt -O3 + llc -O3) to measure exact real ISA,
VGPR, SGPR, spill, and waves deltas.
"""

import argparse
import concurrent.futures
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

def sigma_gfx906_direct(sel):
    """
    Empirical gfx906 sigma table (strict select expansion / select i32(var,var)):
      Source: experiments/sigma_microbench/measure_gfx906_sigma.py (ROCm 6.3.4 opt -O3 + llc -O3)
      - i1 (var, var)    : 5.0  (2x v_cndmask(0,1) + v_cndmask + v_and + v_cmp_eq)
      - i1 (var, const)  : 1.0  (s_or_b64 / s_and_b64)
      - i1 (const, const): 0.0  (folds into cond / predicate flip)
      - Non-i1 (Slots = ceil(bits/32)):
          diff_halves (v_cndmask_b32 per differing 32-bit word)
        + non_inl_halves (v_mov_b32 per non-inline 32-bit constant word)
        Note: for non-const (var, var), diff_halves == Slots and non_inl_halves == 0,
              giving exact 1.0 (<=32b), 2.0 (64b), 4.0 (128b).
              For 32-bit constants (i32/f32): (var,inl)=1.0, (inl,inl)=1.0,
              (var,lit)=2.0, (inl,lit)=2.0, (lit,lit)=3.0.
              For 64-bit constants (i64/f64): exact 32-bit half v_cndmask + v_mov count.
    """
    ty = sel["ty"]
    ok = sel["op_kind"]
    if ty == "i1":
        if ok == "const_const":
            return 0.0
        if ok == "var_const":
            return 1.0
        return 5.0
    # Non-i1: diff_halves + non_inl_halves (guaranteed >= 1 if diff_halves > 0)
    dh = int(sel["diff_halves"])
    nh = int(sel["non_inl_halves"])
    # For pointer ConstantExpr (e.g. LDS static GEP), extractWords returned false -> nh=0, dh=slots:
    # Our microbenchmark measured ptr_lds_const_const (load) = 1.0 and ptr_lds_var_const = 2.0 (offset>64).
    if ty.startswith("ptr_") and ok == "var_lit":
        return float(dh + 1)
    return float(dh + nh)


def sigma_gfx906_marginal(sel):
    """
    Variant B (marginal over 2-branch unmerged ops):
      Same as direct for i1 and all 32-bit types, PLUS accounts for the fact that
      64-bit ALU ops (v_add_f64 / v_add_co_u32) already materialize non-inline 64-bit
      literals via s_mov on both unmerged branches (so only inline 64-bit FP literals
      that unmerged ops could fold inline — like double 1.0 — pay extra v_mov!).
    """
    ty = sel["ty"]
    ok = sel["op_kind"]
    if ty == "i1":
        if ok == "const_const":
            return 0.0
        if ok == "var_const":
            return 1.0
        return 5.0
    slots = int(sel["slots"])
    dh = int(sel["diff_halves"])
    nh = int(sel["non_inl_halves"])
    if slots <= 1:
        if ty.startswith("ptr_") and ok == "var_lit":
            return float(dh + 1)
        return float(dh + nh)
    # 64-bit+: unmerged 64-bit ops cannot inline non-inline literals, only 64-bit inline FP
    # (like double 1.0) breaks inline folding when lowered to 32-bit v_cndmask_b32!
    if ok in ("var_inl", "inl_inl"):
        return float(dh + nh)
    if ok == "inl_lit":
        # Only the inline operand's non-32b-inline half (at most 1) loses inline folding
        return float(dh + min(1, nh))
    # var_var, var_lit, lit_lit on 64-bit: unmerged already pays s_mov for 64-bit lit
    return float(dh)


def _solve_one_block(task):
    h_hex, json_path, bench, old_plan_path, mode_name = task
    data = json.loads(Path(json_path).read_text())
    fn_sigma = sigma_gfx906_direct if mode_name == "direct" else sigma_gfx906_marginal

    # Build modified copy of Stage-1 data with new sigmas
    data_new = json.loads(json.dumps(data))
    n_changed_sel = 0
    for s in data_new["selects"]:
        old_s = float(s["sigma"])
        new_s = fn_sigma(s)
        if abs(new_s - old_s) > 1e-9:
            n_changed_sel += 1
        s["sigma"] = new_s

    hmax = int(data.get("maxBranchSplits", 16))
    kappa1 = float(data.get("costSplit1Way", 4.0))
    kappa2 = float(data.get("costSplit2Way", 7.0))
    kappa0 = kappa2 if bool(data.get("isCanonicalDiamond", True)) else 0.0

    # Load old v3.0 plan (from U0 sol_0 or b1_plans_full)
    old_sp = json.loads(Path(old_plan_path).read_text())
    old_cands = old_sp.get("chosen_cands", [])
    if not old_cands and old_sp.get("pairs"):
        cmap = {(c["u"], c["v"], c["o"]): i for i, c in enumerate(data["cands"])}
        old_cands = [cmap[(p["u"], p["v"], p["o"])] for p in old_sp["pairs"] if (p["u"], p["v"], p["o"]) in cmap]
    old_key = u0p.canonical_matching_key(data["cands"], old_cands)

    # Evaluate old matching under BOTH old sigma and new sigma
    d_old_on_old = oracle.derive_full_solution(data, old_cands, kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=0.0)
    d_old_on_new = oracle.derive_full_solution(data_new, old_cands, kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=0.0)

    if n_changed_sel == 0:
        return {
            "hash": h_hex, "bench": bench, "fn": data["fn"], "L": data["L"], "R": data["R"],
            "NL": data["NL"], "NR": data["NR"], "n_changed_sel": 0, "changed": False,
            "old_obj_old_sig": round(d_old_on_old["obj_full_2way"], 6),
            "old_obj_new_sig": round(d_old_on_new["obj_full_2way"], 6),
            "new_obj_new_sig": round(d_old_on_new["obj_full_2way"], 6),
            "status_new": "Unchanged(no_sel_diff)", "sec": 0.0,
        }

    t0 = time.perf_counter()
    # Solve Stage-1 + exact 2-way with new sigmas
    tl = 30.0 if len(data["cands"]) >= 2000 else 10.0
    _, st_s1 = oracle.solve_instance(data_new, time_limit=min(tl, 12.0))
    old_ref = {"status": st_s1["status"], "chosen_cands": st_s1.get("chosen_cands", [])}
    plan_new, st_new = oracle.solve_instance_with_guard_2way(
        data_new, time_limit=tl, warm_start_cands=old_cands,
        kappa1=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=0.0,
        old_ref=old_ref, use_accel=True,
    )
    dt = time.perf_counter() - t0
    new_cands = plan_new["chosen_cands"]
    new_key = u0p.canonical_matching_key(data["cands"], new_cands)

    # Check if strictly better under new_sigma (ignore exact 0-diff tie swaps unless obj strictly improves!)
    obj_old_under_new = d_old_on_new["obj_full_2way"]
    obj_new_under_new = plan_new["obj_full_2way"]
    strictly_better = (obj_new_under_new > obj_old_under_new + 1e-4)
    # If exact tie with old_cands, keep old_cands as no-change unless different non-tie
    changed = (new_key != old_key) and (strictly_better or (obj_new_under_new > obj_old_under_new + 1e-6))

    d_new_on_new = oracle.derive_full_solution(data_new, new_cands, kappa=kappa1, kappa2=kappa2, kappa0=kappa0, hmax=hmax, eps_g=0.0)
    plan_json = u0p.make_plan_dict(data_new, d_new_on_new, h_hex, st_new["status"]) if changed else None

    return {
        "hash": h_hex, "bench": bench, "fn": data["fn"], "L": data["L"], "R": data["R"],
        "NL": data["NL"], "NR": data["NR"], "n_changed_sel": n_changed_sel,
        "changed": changed, "strictly_better": strictly_better,
        "old_obj_old_sig": round(d_old_on_old["obj_full_2way"], 6),
        "old_obj_new_sig": round(obj_old_under_new, 6),
        "new_obj_new_sig": round(obj_new_under_new, 6),
        "delta_obj_new_sig": round(obj_new_under_new - obj_old_under_new, 6),
        "old_H": d_old_on_old["H"], "new_H": d_new_on_new["H"],
        "old_pairs": len(old_cands), "new_pairs": len(new_cands),
        "status_new": st_new["status"], "sec": round(dt, 3),
        "plan_json": plan_json,
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--mode", default="direct", choices=["direct", "marginal"])
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--work-dir", default="/tmp/u1a_offline_val")
    ap.add_argument("--historical-tools", type=Path, required=True,
                    help="Directory with ilp_stage1_oracle.py and u0_solution_pool.py")
    ap.add_argument("--historical-opt", type=Path, required=True,
                    help="Historical opt with -darm-ilp-plan")
    ap.add_argument("--inventory", type=Path, required=True)
    ap.add_argument("--solution-report", type=Path, required=True)
    ap.add_argument("--cost-fidelity", type=Path, required=True)
    ap.add_argument("--bench-dir", type=Path, required=True, action="append")
    ap.add_argument("--metadata-dir", type=Path, required=True)
    ap.add_argument("--plan-dir", type=Path, required=True)
    args = ap.parse_args()
    global oracle, u0p
    sys.path.insert(0, str(args.historical_tools.resolve()))
    try:
        import ilp_stage1_oracle as oracle
        import u0_solution_pool as u0p
    except ModuleNotFoundError as error:
        ap.error(f"missing historical dependency: {error.name}")
    u0p.OPT_BIN = args.historical_opt.resolve()


    work_dir = Path(args.work_dir) / args.mode
    work_dir.mkdir(parents=True, exist_ok=True)

    inv = json.loads(args.inventory.read_text())
    u0_rep = json.loads(args.solution_report.read_text())
    t3 = json.loads(args.cost_fidelity.read_text())

    multi65 = {b["hash"] for b in u0_rep["blocks"] if b["n_sol"] >= 2}
    diff21 = {r["hash"] for r in t3["rows"]}

    # Map hash -> meta JSON in /tmp/u1a_s1_meta/
    hash_to_meta = {}
    for p in sorted(args.metadata_dir.glob("*/*.json")):
        d = json.loads(Path(p).read_text())
        h = u0p.fnv1a_stage1_hash(d)
        if h not in hash_to_meta:
            hash_to_meta[h] = p

    tasks = []
    for b in u0_rep["blocks"]:
        h = b["hash"]
        old_p = args.plan_dir / h / "sol_0.json"
        if h in hash_to_meta and old_p.exists():
            tasks.append((h, hash_to_meta[h], b["bench"], str(old_p), args.mode))

    print(f"[U1a-offline:{args.mode}] Re-solving {len(tasks)} blocks (65 multi-sol, 21 diff21, 438 Certified + rsbench)...", flush=True)
    t0 = time.perf_counter()
    results = []
    with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as ex:
        futs = [ex.submit(_solve_one_block, t) for t in tasks]
        done = 0
        for f in concurrent.futures.as_completed(futs):
            r = f.result()
            results.append(r)
            done += 1
            if r["changed"] or r["hash"] in ("21121cfe636258fb", "9df9311f4fc4ac31"):
                print(f"  [{done:3d}/{len(tasks)}] {'CHANGED' if r['changed'] else 'SAME   '} {r['bench']:18s} {r['hash']} {r['L']:20s} ({r['NL']}x{r['NR']}) old_on_new={r['old_obj_new_sig']:.2f} -> new={r['new_obj_new_sig']:.2f} (Δ={r.get('delta_obj_new_sig',0):+.2f}) H:{r.get('old_H',0)}->{r.get('new_H',0)} [{r['status_new']}]", flush=True)

    results.sort(key=lambda r: (r["bench"], r["hash"]))
    changed = [r for r in results if r["changed"]]
    ch_multi = [r for r in changed if r["hash"] in multi65]
    ch_diff21 = [r for r in changed if r["hash"] in diff21]
    n_touched = sum(1 for r in results if r["n_changed_sel"] > 0)

    print(f"\n[U1a-offline:{args.mode}] DONE in {time.perf_counter()-t0:.1f}s:")
    print(f"  Blocks with >=1 changed select sigma: {n_touched} / {len(results)}")
    print(f"  Blocks with CHANGED optimal matching: {len(changed)} / {len(results)}")
    print(f"    in U0 65 multi-solution blocks    : {len(ch_multi)} / {len(multi65)}")
    print(f"    in 21 historical diff blocks      : {len(ch_diff21)} / {len(diff21)}")

    # Save plans for changed blocks and emit IR + compile on z390!
    plans_dir = work_dir / "plans"
    ir_dir = work_dir / "ir"
    plans_dir.mkdir(exist_ok=True)
    ir_dir.mkdir(exist_ok=True)

    bench_dirs = args.bench_dir
    emit_tasks = []
    # Also emit baseline for each bench that has >=1 changed block
    affected_benches = sorted(set(r["bench"] for r in changed))
    for cid in affected_benches:
        in_ll = u0p._find_bench_ir(bench_dirs, cid)
        emit_tasks.append((f"BASE::{cid}", cid, in_ll, {}, ir_dir / f"BASE__{cid}.ll"))
    for r in changed:
        h = r["hash"]
        pfile = plans_dir / f"{h}.json"
        pfile.write_text(json.dumps(r["plan_json"]))
        in_ll = u0p._find_bench_ir(bench_dirs, r["bench"])
        emit_tasks.append((f"NEW::{r['bench']}::{h}", r["bench"], in_ll, {h: str(pfile)}, ir_dir / f"NEW__{r['bench']}__{h}.ll"))

    # Also emit combined per-bench (all changed blocks in that bench applied together!)
    by_bench_plans = {}
    for r in changed:
        by_bench_plans.setdefault(r["bench"], {})[r["hash"]] = str(plans_dir / f"{r['hash']}.json")
    for cid, pmap in by_bench_plans.items():
        if len(pmap) > 1:
            in_ll = u0p._find_bench_ir(bench_dirs, cid)
            emit_tasks.append((f"ALL::{cid}", cid, in_ll, pmap, ir_dir / f"ALL__{cid}.ll"))

    print(f"\n[U1a-offline:{args.mode}] Emitting {len(emit_tasks)} IRs ({len(affected_benches)} affected benches)...", flush=True)
    uniq_irs = {}
    tag_to_sha = {}
    with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as ex:
        for tag, sha, audits, err in ex.map(u0p._emit_one, emit_tasks):
            if err:
                print(f"  [EMIT ERR] {tag}: {err}")
                continue
            parts = tag.split("::")
            cid = parts[1]
            fname = f"BASE__{cid}.ll" if parts[0] == "BASE" else (f"ALL__{cid}.ll" if parts[0] == "ALL" else f"NEW__{cid}__{parts[2]}.ll")
            tag_to_sha[tag] = (cid, sha, fname, audits)
            uniq_irs.setdefault((cid, sha), fname)

    # Compile all unique IRs on z390 using exact U0 opt -O3 + llc -O3 -mcpu=gfx906
    stage_tmp = Path(tempfile.mkdtemp(prefix="isa-", dir=work_dir)).resolve()
    (stage_tmp / "ir").mkdir()
    uniq_list = [{"cid": cid, "sha": sha, "file": fn} for (cid, sha), fn in sorted(uniq_irs.items())]
    for it in uniq_list:
        shutil.copyfile(ir_dir / it["file"], stage_tmp / "ir" / it["file"])
    (stage_tmp / "unique_ir_files.json").write_text(json.dumps(uniq_list, indent=2))
    driver = stage_tmp / "compile.py"
    driver.write_text(u0p.REMOTE_COMPILE_SCRIPT.replace(
        'WORK = Path("/tmp/u0_pool_eval")', "WORK = Path(sys.argv[2])"))
    subprocess.run([sys.executable, str(driver), str(args.jobs), str(stage_tmp)], check=True)
    z390 = json.loads((stage_tmp / "z390_isa_results.json").read_text())

    def get_m(cid, sha, fn):
        rec = z390.get(f"{cid}::{sha}", {})
        if not rec or "error" in rec:
            return None
        return rec.get("funcs", {}).get(fn, rec.get("module"))

    print(f"\n=== [U1a-offline:{args.mode}] Real gfx906 ISA/VGPR/Waves for ALL {len(changed)} CHANGED Blocks ===")
    print(f"{'Bench':18s} {'Hash':16s} {'L vs R':26s} {'M65':3s} {'D21':3s} {'ISA (v3->new, Δ)':22s} {'VGPR':11s} {'Waves':7s} {'Spill':7s}")
    n_less = n_more = n_eq = 0
    for r in changed:
        cid, h, fn = r["bench"], r["hash"], r["fn"]
        b_sha = tag_to_sha[f"BASE::{cid}"][1]
        n_sha = tag_to_sha[f"NEW::{cid}::{h}"][1]
        mb = get_m(cid, b_sha, fn)
        mn = get_m(cid, n_sha, fn)
        r["gfx906_base"] = mb
        r["gfx906_new"] = mn
        if mb and mn:
            di = mn["isa"] - mb["isa"]
            dv = mn["vgpr"] - mb["vgpr"]
            if di < 0: n_less += 1
            elif di > 0: n_more += 1
            else: n_eq += 1
            lr = f"{r['L']} vs {r['R']}"[:26]
            print(f"{cid:18s} {h:16s} {lr:26s} {'Y' if h in multi65 else '.':3s} {'Y' if h in diff21 else '.':3s} {mb['isa']:4d}->{mn['isa']:4d} ({di:+4d})     {mb['vgpr']:3d}->{mn['vgpr']:3d} ({dv:+2d}) {mb['waves']}->{mn['waves']}   {mb['spill']}->{mn['spill']}")

    print(f"\nSummary of changed blocks on gfx906: ISA fewer={n_less}, ISA more={n_more}, ISA equal={n_eq}")

    # Combined per-bench summary
    print(f"\n=== [U1a-offline:{args.mode}] Combined Per-Bench gfx906 Delta (all changed blocks in bench applied) ===")
    for cid in affected_benches:
        b_sha = tag_to_sha[f"BASE::{cid}"][1]
        if f"ALL::{cid}" in tag_to_sha:
            n_sha = tag_to_sha[f"ALL::{cid}"][1]
        else:
            h_only = next(iter(by_bench_plans[cid]))
            n_sha = tag_to_sha[f"NEW::{cid}::{h_only}"][1]
        mb = z390[f"{cid}::{b_sha}"]["module"]
        mn = z390[f"{cid}::{n_sha}"]["module"]
        print(f"  {cid:18s} ({len(by_bench_plans[cid]):2d} blks): ISA {mb['isa']:4d}->{mn['isa']:4d} ({mn['isa']-mb['isa']:+4d}) | VGPR {mb['vgpr']:3d}->{mn['vgpr']:3d} ({mn['vgpr']-mb['vgpr']:+3d}) | Waves {mb['waves']}->{mn['waves']} | Spill {mb['spill']}->{mn['spill']}")

    # Strip plan_json before saving compact report
    for r in results:
        r.pop("plan_json", None)
    (work_dir / "offline_val_report.json").write_text(json.dumps({
        "mode": args.mode, "n_total": len(results), "n_touched": n_touched,
        "n_changed": len(changed), "n_changed_multi65": len(ch_multi), "n_changed_diff21": len(ch_diff21),
        "n_isa_fewer": n_less, "n_isa_more": n_more, "n_isa_equal": n_eq,
        "blocks": results,
    }, indent=2))


if __name__ == "__main__":
    main()
