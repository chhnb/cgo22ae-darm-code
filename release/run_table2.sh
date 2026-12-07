#!/usr/bin/env bash
# Table 2: Pure-Bash reproduction of all 10 Native Open-Source GPU Benchmarks (Base vs DARM vs Ours).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BENCH_DIR="$SCRIPT_DIR/benchmarks"
GCC14_FIX="$SCRIPT_DIR/gcc14_fix.h"
# shellcheck source=lib_common.sh
source "$SCRIPT_DIR/lib_common.sh"

OURS_OPT="$REPO_ROOT/build/bin/opt"
RESULTS_ROOT="/home/chh/v7-results"
ROCM63="/opt/rocm-6.3.4"
DARM_OPT=""
OUT_DIR="$REPO_ROOT/release_out/table2"
ROUNDS=5
FILTER=""
BUILD_ONLY=0

while [ $# -gt 0 ]; do
  case "$1" in
    --ours-opt)     OURS_OPT="$2"; shift 2 ;;
    --darm-opt)     DARM_OPT="$2"; shift 2 ;;
    --results-root) RESULTS_ROOT="$2"; shift 2 ;;
    --rocm63)       ROCM63="$2"; shift 2 ;;
    --out-dir)      OUT_DIR="$2"; shift 2 ;;
    --rounds)       ROUNDS="$2"; shift 2 ;;
    --filter)       FILTER="$2"; shift 2 ;;
    --build-only)   BUILD_ONLY=1; shift ;;
    *) echo "Unknown arg: $1" >&2; exit 2 ;;
  esac
done

AB_RERUN="$RESULTS_ROOT/2026-12-06-v702-ab-rerun"
RELEASE_DIR="$RESULTS_ROOT/2026-12-05-release"
BASELINE="$RESULTS_ROOT/2026-12-06-darm-artifact-baseline"
LEGACY="$RESULTS_ROOT/2026-12-06-nqu-rocm42"
ROCM42="$LEGACY/toolchain/opt/rocm-4.2.0"
LOCK_FILE="$RESULTS_ROOT/gfx906.lock"
[ -n "$DARM_OPT" ] || DARM_OPT="$BASELINE/provenance/darm-opt"

export HIP_VISIBLE_DEVICES=0
export ROCR_VISIBLE_DEVICES=0
export LD_LIBRARY_PATH="$LEGACY/toolchain/lib/x86_64-linux-gnu:$BASELINE/provenance:$RELEASE_DIR:${LD_LIBRARY_PATH:-}"

mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"

# 6 Frozen-IR / fixture benchmarks: NAME|CFG_ID|RUNNER|DARM_NOREP|SOURCE
FROZEN_CASES=(
  "TPACF|OOD_TPACF|tpacf|0|HeCBench tpacf-hip"
  "vLLM_quant|OOD_vLLM|replay|1|vllm-project/vllm (KV-Cache FP4 64K)"
  "cholla_exact|cholla_exact|oss|0|cholla-hydro/cholla exact"
  "rsbench_faddeeva|rsbench_faddeeva|oss|0|HeCBench rsbench-hip"
  "HLLD|OOD_HLLD|replay|0|cholla-hydro/cholla hlld_cuda.cu"
  "CED-NMS|OOD_CED-NMS|replay|0|HeCBench ced-hip"
)

# 4 Source-built benchmarks bundled in release/benchmarks/: NAME|SOURCE
SOURCE_CASES=(
  "TIGRE_Siddon|CERN/TIGRE Siddon_projection.cu"
  "clink|HeCBench / CGO'24 clink-hip (LSTM)"
  "XSBench|ANL XSBench / CGO'24"
  "Quicksort|HeCBench / CGO'24 quicksort-hip"
)

matches_filter() {
  local name="$1"
  [ -z "$FILTER" ] && return 0
  local IFS=','
  for tok in $FILTER; do
    [ "$tok" = "$name" ] && return 0
  done
  return 1
}

# --- Build Group A (6 frozen-IR cases) ---
build_frozen() {
  local disp="$1" cfg="$2" darm_norep="$3"
  local can="$AB_RERUN/build/$cfg/cfmelder-input.ll"
  local bdir="$OUT_DIR/build/$disp"
  mkdir -p "$bdir"
  local sha
  sha="$(sha256sum "$can" | awk '{print $1}')"
  echo "$sha" > "$bdir/input.sha256"

  for role in Base DARM Ours; do
    local rdir="$bdir/$role"
    mkdir -p "$rdir"
    [ -f "$rdir/build.status" ] && continue
    local aft="$rdir/after.ll"
    if [ "$role" = "Base" ]; then
      cp "$can" "$aft"
    elif [ "$role" = "DARM" ]; then
      local dflags=(-cfmelder -stats --cf-merging-similarity-threshold=0.2)
      [ "$darm_norep" = "1" ] && dflags+=(-disable-region-replication)
      local tlim=900
      [ "$cfg" = "OOD_CED-NMS" ] && tlim=120
      if ! timeout "$tlim" "$DARM_OPT" "${dflags[@]}" -verify -S "$can" -o "$aft" >"$rdir/opt.log" 2>&1; then
        echo "BUILD_FAIL" > "$rdir/build.status"
        echo "[T2 BUILD] $disp DARM BUILD_FAIL"
        continue
      fi
    else
      if ! timeout 900 "$OURS_OPT" -cfmelder -darm-pre-canonicalize=false -verify -S "$can" -o "$aft" >"$rdir/opt.log" 2>&1; then
        echo "BUILD_FAIL" > "$rdir/build.status"
        echo "[T2 BUILD] $disp Ours BUILD_FAIL"
        continue
      fi
    fi
    if lower_rocm63_hsaco "$ROCM63" "$aft" "$rdir" "kernel" "-O3" "0"; then
      echo "PASS" > "$rdir/build.status"
      echo "[T2 BUILD] $disp $role PASS"
    else
      echo "BUILD_FAIL" > "$rdir/build.status"
      echo "[T2 BUILD] $disp $role BUILD_FAIL (backend)"
    fi
  done
}

# --- Build Group B (4 bundled source cases) ---
build_source() {
  local name="$1"
  local bdir="$OUT_DIR/src_build/$name"
  mkdir -p "$bdir"
  [ -f "$bdir/build.ok" ] && return 0

  if [ "$name" = "TIGRE_Siddon" ]; then
    local sdir="$BENCH_DIR/tigre_siddon"
    strip_for_llvm12 "$sdir/input.ll" "$bdir/clean.ll"
    sha256sum "$bdir/clean.ll" | awk '{print $1}' > "$bdir/input.sha256"
    for role in Base DARM Ours; do
      if [ "$role" = "Base" ]; then
        cp "$bdir/clean.ll" "$bdir/$role.ll"
      elif [ "$role" = "DARM" ]; then
        "$DARM_OPT" -cfmelder -stats --cf-merging-similarity-threshold=0.2 \
          -verify -S "$bdir/clean.ll" -o "$bdir/$role.ll" >"$bdir/$role.opt.log" 2>&1
      else
        "$OURS_OPT" -cfmelder -darm-pre-canonicalize=false \
          -verify -S "$bdir/clean.ll" -o "$bdir/$role.ll" >"$bdir/$role.opt.log" 2>&1
      fi
      lower_rocm63_hsaco "$ROCM63" "$bdir/$role.ll" "$bdir" "$role" "-O3" "1"
    done
    "$ROCM63/bin/hipcc" -O3 -I"$sdir" "$sdir/run_tigre_ab.hip" -o "$bdir/run_tigre_ab" >"$bdir/runner.log" 2>&1

  elif [ "$name" = "clink" ] || [ "$name" = "Quicksort" ]; then
    local sdir main_cu omp_flag
    if [ "$name" = "clink" ]; then
      sdir="$BENCH_DIR/clink"; main_cu="$sdir/main.cu"; omp_flag="-fopenmp"
    else
      sdir="$BENCH_DIR/quicksort"; main_cu="$sdir/quicksort.cu"; omp_flag=""
    fi
    compile_rocm42_ir "$ROCM42" "$GCC14_FIX" "$main_cu" "$sdir" "$bdir/clean.ll" "$bdir/fe.log"
    sha256sum "$bdir/clean.ll" | awk '{print $1}' > "$bdir/input.sha256"
    for role in Base DARM Ours; do
      if [ "$role" = "Base" ]; then
        cp "$bdir/clean.ll" "$bdir/$role.ll"
      elif [ "$role" = "DARM" ]; then
        "$DARM_OPT" -cfmelder -stats --cf-merging-similarity-threshold=0.2 \
          -verify -S "$bdir/clean.ll" -o "$bdir/$role.ll" >"$bdir/$role.opt.log" 2>&1
      else
        "$OURS_OPT" -cfmelder -darm-pre-canonicalize=false \
          -verify -S "$bdir/clean.ll" -o "$bdir/$role.ll" >"$bdir/$role.opt.log" 2>&1
      fi
      lower_rocm63_hsaco "$ROCM63" "$bdir/$role.ll" "$bdir" "$role" "-O3" "1"
      bundle_and_link_hip "$ROCM63" "$bdir/$role.hsaco" "$main_cu" "$sdir" "$bdir" "$role" "-O3" "$omp_flag" "" ""
    done

  elif [ "$name" = "XSBench" ]; then
    local sdir="$BENCH_DIR/xsbench"
    compile_rocm42_ir "$ROCM42" "$GCC14_FIX" "$sdir/Simulation.cpp" "$sdir" "$bdir/clean.ll" "$bdir/fe.log"
    sha256sum "$bdir/clean.ll" | awk '{print $1}' > "$bdir/input.sha256"
    local host_objs=""
    for src in Main.cpp io.cpp GridInit.cpp XSutils.cpp Materials.cpp; do
      "$ROCM63/llvm/bin/clang++" -O3 -std=c++17 -I"$ROCM63/include" -I"$sdir" -D__HIP_PLATFORM_AMD__ \
        -c "$sdir/$src" -o "$bdir/host_${src}.o" >"$bdir/host_${src}.log" 2>&1
      host_objs="$host_objs $bdir/host_${src}.o"
    done
    for role in Base DARM Ours; do
      if [ "$role" = "Base" ]; then
        cp "$bdir/clean.ll" "$bdir/$role.ll"
      elif [ "$role" = "DARM" ]; then
        "$DARM_OPT" -cfmelder -stats --cf-merging-similarity-threshold=0.2 \
          -verify -S "$bdir/clean.ll" -o "$bdir/$role.ll" >"$bdir/$role.opt.log" 2>&1
      else
        "$OURS_OPT" -cfmelder -darm-pre-canonicalize=false \
          -verify -S "$bdir/clean.ll" -o "$bdir/$role.ll" >"$bdir/$role.opt.log" 2>&1
      fi
      lower_rocm63_hsaco "$ROCM63" "$bdir/$role.ll" "$bdir" "$role" "-O3" "1"
      bundle_and_link_hip "$ROCM63" "$bdir/$role.hsaco" "$sdir/Simulation.cpp" "$sdir" "$bdir" "$role" "-O3" "" "$host_objs" ""
    done
  fi
  touch "$bdir/build.ok"
  echo "[T2 BUILD] $name Base/DARM/Ours PASS"
}

# --- Measure Group A ---
measure_frozen() {
  local disp="$1" cfg="$2" rkind="$3" darm_norep="$4" src_lbl="$5"
  local bdir="$OUT_DIR/build/$disp"
  local gdir="$OUT_DIR/gpu/$disp"
  mkdir -p "$gdir"
  local sha
  sha="$(cat "$bdir/input.sha256")"

  local roles=()
  for r in Base DARM Ours; do
    [ "$(cat "$bdir/$r/build.status")" = "PASS" ] && roles+=("$r")
  done

  local mb="" md="" mo="" status="PASS" note="PASS"
  [ "$darm_norep" = "1" ] && note="DARM -disable-region-replication"
  [ "$(cat "$bdir/DARM/build.status")" != "PASS" ] && note="DARM BUILD_FAIL"

  if [ "$rkind" = "tpacf" ]; then
    local manifest="$gdir/variants.txt"
    : > "$manifest"
    for r in "${roles[@]}"; do
      echo "$r $bdir/$r/kernel.hsaco" >> "$manifest"
    done
    local sub="$gdir/ACFKernel"
    rm -rf "$sub"
    "$RELEASE_DIR/frozen-runners/tpacf" --kernel "$manifest" \
      --input "$RELEASE_DIR/frozen-fixtures/ACFKernel" --mode benchmark \
      --warmup 2 --repeat 50 --output "$sub" >"$gdir/tpacf.log" 2>&1
    mb="$(awk -F, '$2=="Base" && $3==0 && $6==1 {print $4}' "$sub/samples.csv" | median_stream)"
    md="$(awk -F, '$2=="DARM" && $3==0 && $6==1 {print $4}' "$sub/samples.csv" | median_stream)"
    mo="$(awk -F, '$2=="Ours" && $3==0 && $6==1 {print $4}' "$sub/samples.csv" | median_stream)"

  elif [ "$rkind" = "replay" ]; then
    local fixture="$RELEASE_DIR/frozen-fixtures/$cfg/input.txt"
    local n_iter=2
    [ "$cfg" = "OOD_CED-NMS" ] && n_iter=5
    for r in "${roles[@]}"; do : > "$gdir/$r.us"; done
    local nr="${#roles[@]}"
    for ((it = 0; it < n_iter; it++)); do
      for ((k = 0; k < nr; k++)); do
        local r="${roles[$(( (it + k) % nr ))]}"
        local sub="$gdir/${it}_${r}"
        rm -rf "$sub"
        "$RELEASE_DIR/frozen-runners/replay" --kernel "$bdir/$r/kernel.hsaco" \
          --input "$fixture" --mode benchmark --warmup 1 --repeat 10 \
          --output "$sub" >"$sub.log" 2>&1
        awk -F, 'NR>1 && $2==0 && $5==1 {print $3}' "$sub/samples.csv" >> "$gdir/$r.us"
      done
    done
    [ -s "$gdir/Base.us" ] && mb="$(median_stream < "$gdir/Base.us")"
    [ -s "$gdir/DARM.us" ] && md="$(median_stream < "$gdir/DARM.us")"
    [ -s "$gdir/Ours.us" ] && mo="$(median_stream < "$gdir/Ours.us")"

  elif [ "$rkind" = "oss" ]; then
    local args_oss=("$cfg" 65536 1 50)
    for r in "${roles[@]}"; do args_oss+=("${r}:$bdir/$r/kernel.hsaco"); done
    "$RELEASE_DIR/oss-runner" "${args_oss[@]}" >"$gdir/oss.log" 2>&1
    mb="$(awk '$1=="RELEASE_SAMPLE" && $2=="Base" && ($4+0)<=1e-5 {printf "%.6f\n", $3*1000.0}' "$gdir/oss.log" | median_stream)"
    md="$(awk '$1=="RELEASE_SAMPLE" && $2=="DARM" && ($4+0)<=1e-5 {printf "%.6f\n", $3*1000.0}' "$gdir/oss.log" | median_stream)"
    mo="$(awk '$1=="RELEASE_SAMPLE" && $2=="Ours" && ($4+0)<=1e-5 {printf "%.6f\n", $3*1000.0}' "$gdir/oss.log" | median_stream)"
  fi

  [ -n "$mb" ] && [ -n "$mo" ] || status="FAIL"
  local db ob od d_col
  db="$(ratio_val "$mb" "$md")"
  ob="$(ratio_val "$mb" "$mo")"
  od="$(ratio_val "$md" "$mo")"
  d_col="${md:-BUILD_FAIL}"
  echo "$disp,$src_lbl,us,$sha,$mb,$d_col,$mo,$db,$ob,$od,$status,$note" >> "$CSV"
  printf "[T2 GPU] %-16s Base=%10sus DARM=%10s (%sx) Ours=%10sus (%sx Base, %sx DARM) [%s]\n" \
    "$disp" "$mb" "$d_col" "${db:-N/A}" "$mo" "$ob" "${od:-N/A}" "$note"
}

# --- Measure Group B ---
measure_source() {
  local name="$1" src_lbl="$2"
  local bdir="$OUT_DIR/src_build/$name"
  local sha
  sha="$(cat "$bdir/input.sha256")"
  local mb="" md="" mo="" unit="ms" status="PASS" note="PASS" disp="$name"

  if [ "$name" = "TIGRE_Siddon" ]; then
    "$bdir/run_tigre_ab" "$bdir/Base.hsaco" "$bdir/DARM.hsaco" "$bdir/Ours.hsaco" >"$bdir/gpu.log" 2>&1
    if grep -q 'VERIFY DARM.*bit_diffs=0' "$bdir/gpu.log" && grep -q 'VERIFY fix12.*bit_diffs=0' "$bdir/gpu.log"; then
      note="PASS 0 bit diff"
    else
      status="FAIL"; note="VERIFY_FAIL"
    fi
    mb="$(awk '/^TIMING Base /{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu.log")"
    md="$(awk '/^TIMING DARM /{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu.log")"
    mo="$(awk '/^TIMING fix12/{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu.log")"

  elif [ "$name" = "clink" ]; then
    disp="clink (LSTM)"
    local sdir="$BENCH_DIR/clink"
    : > "$bdir/Base.t"; : > "$bdir/DARM.t"; : > "$bdir/Ours.t"
    for ((rd = 0; rd < ROUNDS; rd++)); do
      for r in Base DARM Ours; do
        (cd "$sdir" && "$bdir/exe_$r" 5) >"$bdir/gpu_r${rd}_${r}.log" 2>&1
        local np
        np="$(grep -c '^PASS$' "$bdir/gpu_r${rd}_${r}.log" || true)"
        [ "$np" -ge 2 ] || status="FAIL"
        awk '/Average kernel time:/ {print $(NF-1)}' "$bdir/gpu_r${rd}_${r}.log" >> "$bdir/$r.t"
      done
    done
    mb="$(median_stream < "$bdir/Base.t")"
    md="$(median_stream < "$bdir/DARM.t")"
    mo="$(median_stream < "$bdir/Ours.t")"

  elif [ "$name" = "XSBench" ]; then
    unit="s"
    : > "$bdir/Base.t"; : > "$bdir/DARM.t"; : > "$bdir/Ours.t"
    for ((rd = 0; rd < ROUNDS; rd++)); do
      for r in Base DARM Ours; do
        "$bdir/exe_$r" -m event -s large >"$bdir/gpu_r${rd}_${r}.log" 2>&1
        grep -q '(Valid)' "$bdir/gpu_r${rd}_${r}.log" || status="FAIL"
        awk '/^Runtime:/ {print $2}' "$bdir/gpu_r${rd}_${r}.log" >> "$bdir/$r.t"
      done
    done
    mb="$(median_stream < "$bdir/Base.t")"
    md="$(median_stream < "$bdir/DARM.t")"
    mo="$(median_stream < "$bdir/Ours.t")"

  elif [ "$name" = "Quicksort" ]; then
    : > "$bdir/Base.t"; : > "$bdir/DARM.t"; : > "$bdir/Ours.t"
    for ((rd = 0; rd < ROUNDS; rd++)); do
      for r in Base DARM Ours; do
        "$bdir/exe_$r" 5 2048 2048 >"$bdir/gpu_r${rd}_${r}.log" 2>&1
        local n_ok
        n_ok="$(grep -c 'Number of failures: 0 out of' "$bdir/gpu_r${rd}_${r}.log" || true)"
        [ "$n_ok" -eq 3 ] || status="FAIL"
        awk '/\(data type: double\)/ { in_d = 1 }
             in_d && /^Average Time:/ { printf "%.6f\n", $3; exit }' \
             "$bdir/gpu_r${rd}_${r}.log" >> "$bdir/$r.t"
      done
    done
    mb="$(median_stream < "$bdir/Base.t")"
    md="$(median_stream < "$bdir/DARM.t")"
    mo="$(median_stream < "$bdir/Ours.t")"
  fi

  local db ob od
  db="$(ratio_val "$mb" "$md")"
  ob="$(ratio_val "$mb" "$mo")"
  od="$(ratio_val "$md" "$mo")"
  echo "$disp,$src_lbl,$unit,$sha,$mb,$md,$mo,$db,$ob,$od,$status,$note" >> "$CSV"
  printf "[T2 GPU] %-16s Base=%9s%s DARM=%9s%s (%sx) Ours=%9s%s (%sx Base, %sx DARM) [%s]\n" \
    "$disp" "$mb" "$unit" "$md" "$unit" "$db" "$mo" "$unit" "$ob" "$od" "$note"
}

SEL_FROZEN=()
for entry in "${FROZEN_CASES[@]}"; do
  IFS='|' read -r disp cfg rkind norep src_lbl <<< "$entry"
  matches_filter "$disp" && SEL_FROZEN+=("$entry")
done
SEL_SOURCE=()
for entry in "${SOURCE_CASES[@]}"; do
  IFS='|' read -r name src_lbl <<< "$entry"
  matches_filter "$name" && SEL_SOURCE+=("$entry")
done
[ $(( ${#SEL_FROZEN[@]} + ${#SEL_SOURCE[@]} )) -gt 0 ] || { echo "No Table 2 cases matched filter: $FILTER" >&2; exit 1; }

echo "=== Table 2: Building ${#SEL_FROZEN[@]} frozen + ${#SEL_SOURCE[@]} source-built native GPU apps ==="
for entry in "${SEL_FROZEN[@]}"; do
  IFS='|' read -r disp cfg rkind norep src_lbl <<< "$entry"
  build_frozen "$disp" "$cfg" "$norep"
done
for entry in "${SEL_SOURCE[@]}"; do
  IFS='|' read -r name src_lbl <<< "$entry"
  build_source "$name"
done

[ "$BUILD_ONLY" -eq 1 ] && exit 0

CSV="$OUT_DIR/table2_native_gpu.csv"
echo "benchmark,source,unit,shared_ir_sha256,Base,DARM,Ours,DARM_vs_Base,Ours_vs_Base,Ours_vs_DARM,status,note" > "$CSV"

echo "=== Table 2: Measuring under $LOCK_FILE ==="
exec 9>"$LOCK_FILE"
flock -x 9
for entry in "${SEL_FROZEN[@]}"; do
  IFS='|' read -r disp cfg rkind norep src_lbl <<< "$entry"
  measure_frozen "$disp" "$cfg" "$rkind" "$norep" "$src_lbl"
done
for entry in "${SEL_SOURCE[@]}"; do
  IFS='|' read -r name src_lbl <<< "$entry"
  measure_source "$name" "$src_lbl"
done
flock -u 9

all_ob="$(awk -F, 'NR>1 && $9!="" {print $9}' "$CSV" | geomean_stream)"
p_db="$(awk -F, 'NR>1 && $8!="" {print $8}' "$CSV" | geomean_stream)"
p_ob="$(awk -F, 'NR>1 && $8!="" && $9!="" {print $9}' "$CSV" | geomean_stream)"
p_od="$(awk -F, 'NR>1 && $10!="" {print $10}' "$CSV" | geomean_stream)"

echo "=== Table 2 Geomean (All)    : Ours/Base=${all_ob}x ==="
echo "=== Table 2 Geomean (Paired) : DARM/Base=${p_db}x  Ours/Base=${p_ob}x  Ours/DARM=${p_od}x ==="
echo "CSV: $CSV"
