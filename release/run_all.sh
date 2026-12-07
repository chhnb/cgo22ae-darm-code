#!/usr/bin/env bash
# Unified pure-Bash 1-command entrypoint to reproduce Table 1 (26 CGO'22) + Table 2 (10 Native GPU).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
# shellcheck source=lib_common.sh
source "$SCRIPT_DIR/lib_common.sh"

SUITE="all"
OURS_OPT="$REPO_ROOT/build/bin/opt"
DARM_OPT="/home/chh/v7-results/2026-12-06-darm-artifact-baseline/provenance/darm-opt"
RESULTS_ROOT="/home/chh/v7-results"
ROCM63="/opt/rocm-6.3.4"
OUT_DIR="$REPO_ROOT/release_out"
ROUNDS=5
FILTER_T1=""
FILTER_T2=""
BUILD_ONLY=0

while [ $# -gt 0 ]; do
  case "$1" in
    --suite)        SUITE="$2"; shift 2 ;;
    --ours-opt)     OURS_OPT="$2"; shift 2 ;;
    --darm-opt)     DARM_OPT="$2"; shift 2 ;;
    --results-root) RESULTS_ROOT="$2"; shift 2 ;;
    --rocm63)       ROCM63="$2"; shift 2 ;;
    --out-dir)      OUT_DIR="$2"; shift 2 ;;
    --rounds)       ROUNDS="$2"; shift 2 ;;
    --filter-t1)    FILTER_T1="$2"; shift 2 ;;
    --filter-t2)    FILTER_T2="$2"; shift 2 ;;
    --build-only)   BUILD_ONLY=1; shift ;;
    *) echo "Unknown arg: $1" >&2; exit 2 ;;
  esac
done

mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
COMMON=(
  --ours-opt "$OURS_OPT"
  --darm-opt "$DARM_OPT"
  --results-root "$RESULTS_ROOT"
  --rocm63 "$ROCM63"
  --rounds "$ROUNDS"
)
[ "$BUILD_ONLY" -eq 1 ] && COMMON+=(--build-only)

if [ "$SUITE" = "table1" ] || [ "$SUITE" = "all" ]; then
  T1_ARGS=("${COMMON[@]}" --out-dir "$OUT_DIR/table1")
  [ -n "$FILTER_T1" ] && T1_ARGS+=(--filter "$FILTER_T1")
  bash "$SCRIPT_DIR/run_table1.sh" "${T1_ARGS[@]}"
fi

if [ "$SUITE" = "table2" ] || [ "$SUITE" = "all" ]; then
  T2_ARGS=("${COMMON[@]}" --out-dir "$OUT_DIR/table2")
  [ -n "$FILTER_T2" ] && T2_ARGS+=(--filter "$FILTER_T2")
  bash "$SCRIPT_DIR/run_table2.sh" "${T2_ARGS[@]}"
fi

[ "$BUILD_ONLY" -eq 1 ] && exit 0

T1_CSV="$OUT_DIR/table1/table1_cgo22.csv"
T2_CSV="$OUT_DIR/table2/table2_native_gpu.csv"
if [ -f "$T1_CSV" ] && [ -f "$T2_CSV" ]; then
  MERGED="$OUT_DIR/all_36_results.csv"
  echo "table,benchmark,unit,Base,DARM,Ours,DARM_vs_Base,Ours_vs_Base,Ours_vs_DARM,status" > "$MERGED"
  awk -F, 'NR>1 {printf "Table1_CGO22,%s-bs%s,ms,%s,%s,%s,%s,%s,%s,%s\n", $1,$2,$4,$5,$6,$7,$8,$9,$10}' "$T1_CSV" >> "$MERGED"
  awk -F, 'NR>1 {printf "Table2_NativeGPU,%s,%s,%s,%s,%s,%s,%s,%s,%s\n", $1,$3,$5,$6,$7,$8,$9,$10,$11}' "$T2_CSV" >> "$MERGED"

  c_all_ob="$(awk -F, 'NR>1 && $8!="" {print $8}' "$MERGED" | geomean_stream)"
  c_p_db="$(awk -F, 'NR>1 && $7!="" {print $7}' "$MERGED" | geomean_stream)"
  c_p_ob="$(awk -F, 'NR>1 && $7!="" && $8!="" {print $8}' "$MERGED" | geomean_stream)"
  c_p_od="$(awk -F, 'NR>1 && $9!="" {print $9}' "$MERGED" | geomean_stream)"
  echo "=== Combined Geomean (All)    : Ours/Base=${c_all_ob}x ==="
  echo "=== Combined Geomean (Paired) : DARM/Base=${c_p_db}x  Ours/Base=${c_p_ob}x  Ours/DARM=${c_p_od}x ==="
  echo "Consolidated CSV: $MERGED"
fi
