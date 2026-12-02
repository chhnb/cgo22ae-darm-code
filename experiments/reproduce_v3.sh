#!/usr/bin/env bash
# One-click build, unit-test, audit, and determinism reproducer for v3.0-unified-pipeline.
#
# Usage:
#   ./experiments/reproduce_v3.sh --unit                     # Build opt + run 26 unit tests (3 modes)
#   ./experiments/reproduce_v3.sh --ir <input.ll>            # Run unified main path on one IR with ILP+B3 audit & 2x determinism check
#   ./experiments/reproduce_v3.sh --bench-dir <ir_dir>       # Run all *.ll in <ir_dir>: opt -verify, B3 audit, Certified %, 5x determinism
#
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build}"
OPT="$BUILD_DIR/bin/opt"
MAIN_FLAGS=(-cfmelder -cfmelder-b2b-mode=ddg -darm-region-tree-dp)

build_opt() {
  if [ ! -x "$OPT" ]; then
    echo "[reproduce_v3] Building opt in $BUILD_DIR (DARM_WITH_HIGHS=ON)..."
    cmake -S "$ROOT/llvm" -B "$BUILD_DIR" -G Ninja -DDARM_WITH_HIGHS=ON
  fi
  ninja -C "$BUILD_DIR" -j"$(sysctl -n hw.ncpu 2>/dev/null || nproc)" opt
}

run_unit_tests() {
  local count=0
  for ll in "$ROOT"/test_b2b/*.ll; do
    count=$((count + 1))
    "$OPT" -cfmelder -cfmelder-b2b-mode=ddg -verify "$ll" -disable-output >/dev/null 2>&1
    "$OPT" -cfmelder -cfmelder-b2b-mode=ddg -darm-region-tree-dp -verify "$ll" -disable-output >/dev/null 2>&1
    "$OPT" -cfmelder -cfmelder-b2b-mode=ddg -darm-use-builtin-ilp=false -verify "$ll" -disable-output >/dev/null 2>&1
  done
  echo "[reproduce_v3] Unit tests: ${count}/${count} PASS (builtin-ILP, builtin-ILP+TreeDP, LagFlow)"
}

run_single_ir() {
  local in_ll="$1"
  local tmp1 tmp2 err1
  tmp1="$(mktemp /tmp/darm_v3_r1.XXXXXX.ll)"
  tmp2="$(mktemp /tmp/darm_v3_r2.XXXXXX.ll)"
  err1="$(mktemp /tmp/darm_v3_r1.XXXXXX.err)"
  trap 'rm -f "$tmp1" "$tmp2" "$err1"' EXIT

  "$OPT" -S "${MAIN_FLAGS[@]}" -darm-audit-ddg -darm-ilp-audit -verify "$in_ll" -o "$tmp1" 2>"$err1"
  "$OPT" -S "${MAIN_FLAGS[@]}" -verify "$in_ll" -o "$tmp2" 2>/dev/null

  if cmp -s "$tmp1" "$tmp2"; then
    echo "[reproduce_v3] Determinism (2x): BYTE-IDENTICAL ($in_ll)"
  else
    echo "[reproduce_v3] ERROR: IR mismatch across 2 runs on $in_ll" >&2
    exit 1
  fi
  grep -E "^(ILP_SOLVE|AUDIT_ILP_PLAN) " "$err1" || true
}

run_bench_dir() {
  local dir="$1"
  python3 - "$OPT" "$dir" <<'PYEOF'
import glob, hashlib, os, re, subprocess, sys, time
opt, bdir = sys.argv[1], sys.argv[2]
lls = sorted(glob.glob(os.path.join(bdir, "*.ll")))
assert lls, f"No .ll files found in {bdir}"
uniq, tot_t, b3_emits, b3_err, det_fails = {}, 0.0, 0, 0, 0
for ll in lls:
    cid = os.path.splitext(os.path.basename(ll))[0]
    ex = ["-run-cfmelding-on-function=mergesort"] if cid.startswith("ms_") else []
    pf = ["-simplifycfg"] if cid.startswith("ms_") else []
    cmd = [opt, "-S", "-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-region-tree-dp",
           "-darm-audit-ddg", "-darm-ilp-audit"] + ex + pf + ["-verify", ll, "-o", f"/tmp/v3_{cid}_1.ll"]
    t0 = time.perf_counter()
    p = subprocess.run(cmd, capture_output=True, text=True, check=True)
    dt = time.perf_counter() - t0
    tot_t += dt
    ref = hashlib.sha256(open(f"/tmp/v3_{cid}_1.ll", "rb").read()).hexdigest()
    for r in range(2, 6):
        out = f"/tmp/v3_{cid}_{r}.ll"
        subprocess.run([opt, "-S", "-cfmelder", "-cfmelder-b2b-mode=ddg", "-darm-region-tree-dp"] + ex + pf + [ll, "-o", out],
                       capture_output=True, text=True, check=True)
        if hashlib.sha256(open(out, "rb").read()).hexdigest() != ref:
            det_fails += 1
        os.remove(out)
    os.remove(f"/tmp/v3_{cid}_1.ll")
    for ln in p.stderr.splitlines():
        if ln.startswith("ILP_SOLVE "):
            kv = dict(re.findall(r"(\w+)=([^\s]*)", ln))
            uniq.setdefault(kv["hash"], kv)
        elif ln.startswith("AUDIT_ILP_PLAN "):
            b3_emits += 1
            kv = dict(re.findall(r"(\w+)=([^\s]*)", ln))
            resid = abs((float(kv["net_nospec"]) + float(kv["reg"]) + float(kv["exit_const"]) + float(kv["unm_exit_sel"])) - float(kv["obj_full"]))
            if kv["plan_H"] != kv["emitted_H"] or kv["plan_segs"] != kv["emitted_segs"] or resid > 0.01:
                b3_err += 1
n_tot = len(uniq)
n_cert = sum(int(v["certified"]) for v in uniq.values())
n_tl = sum(1 for v in uniq.values() if v["limit"] == "time_limit")
print(f"[reproduce_v3] {len(lls)} configs PASS | time={tot_t:.2f}s | B3={b3_emits} emits, err={b3_err} | "
      f"ILP={n_cert}/{n_tot} Certified ({100.0*n_cert/max(1,n_tot):.2f}%), time_limit={n_tl} | 5x det_fails={det_fails}")
PYEOF
}

case "${1:-}" in
  --unit)
    build_opt
    run_unit_tests
    ;;
  --ir)
    [ $# -ge 2 ] || { echo "Usage: $0 --ir <input.ll>" >&2; exit 2; }
    build_opt
    run_single_ir "$2"
    ;;
  --bench-dir)
    [ $# -ge 2 ] || { echo "Usage: $0 --bench-dir <ir_dir>" >&2; exit 2; }
    build_opt
    run_unit_tests
    run_bench_dir "$2"
    ;;
  *)
    echo "Usage: $0 [--unit | --ir <input.ll> | --bench-dir <ir_dir>]" >&2
    exit 2
    ;;
esac
