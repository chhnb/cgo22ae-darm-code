#!/usr/bin/env bash
# Table 2: Pure-Bash reproduction of all 13 Source-Built Native Open-Source GPU Benchmarks
# (Base vs DARM vs Ours, 100% compiled from source in release/benchmarks/).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BENCH_DIR="$SCRIPT_DIR/benchmarks"
GCC14_FIX="$SCRIPT_DIR/gcc14_fix.h"
# shellcheck source=lib_common.sh
source "$SCRIPT_DIR/lib_common.sh"

OURS_OPT="$REPO_ROOT/build/bin/opt"
ROCM63="${ROCM63:-/opt/rocm-6.3.4}"
ROCM42="${ROCM42:-/home/chh/darm-toolchains/rocm-4.2.0}"
DARM_OPT="${DARM_OPT:-}"
OUT_DIR="$REPO_ROOT/release_out/table2"
ROUNDS=5
FILTER=""
BUILD_ONLY=0

while [ $# -gt 0 ]; do
  case "$1" in
    --ours-opt)   OURS_OPT="$2"; shift 2 ;;
    --darm-opt)   DARM_OPT="$2"; shift 2 ;;
    --rocm63)     ROCM63="$2"; shift 2 ;;
    --rocm42)     ROCM42="$2"; shift 2 ;;
    --out-dir)    OUT_DIR="$2"; shift 2 ;;
    --rounds)     ROUNDS="$2"; shift 2 ;;
    --filter)     FILTER="$2"; shift 2 ;;
    --build-only) BUILD_ONLY=1; shift ;;
    *) echo "Unknown arg: $1" >&2; exit 2 ;;
  esac
done

LOCK_FILE="${GPU_LOCK_FILE:-/tmp/darm_gfx906.lock}"
if [ -z "$DARM_OPT" ]; then
  if [ -x "$REPO_ROOT/build/bin/darm-opt" ]; then
    DARM_OPT="$REPO_ROOT/build/bin/darm-opt"
  else
    DARM_OPT="/home/chh/darm-toolchains/darm-opt"
  fi
fi

export HIP_VISIBLE_DEVICES=0
export ROCR_VISIBLE_DEVICES=0
COMPAT_LIBS=""
for d in "$(dirname "$ROCM42")/lib/x86_64-linux-gnu" "/home/chh/darm-toolchains/lib/x86_64-linux-gnu" "/home/chh/darm-toolchains/highs-1.10.0/usr/lib/x86_64-linux-gnu"; do
  [ -d "$d" ] && COMPAT_LIBS="${COMPAT_LIBS:+$COMPAT_LIBS:}$d"
done
export LD_LIBRARY_PATH="${COMPAT_LIBS:+$COMPAT_LIBS:}${LD_LIBRARY_PATH:-}"

mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"

NATIVE_RUNNER="$OUT_DIR/native_gpu_runner"
"$ROCM63/bin/hipcc" -O3 -std=c++17 "$SCRIPT_DIR/native_gpu_runner.cpp" -o "$NATIVE_RUNNER"

# All 13 Table 2 benchmarks — 100% Source-Built (Group B) from release/benchmarks/:
# NAME|RUNNER_KIND|NATIVE_ROUNDS|DARM_NOREP|SOURCE
SOURCE_CASES=(
  "TPACF|native|20|0|HeCBench tpacf-hip"
  "vLLM_quant|native|20|1|vllm-project/vllm (KV-Cache FP4 64K)"
  "cholla_exact|native|50|0|cholla-hydro/cholla exact"
  "rsbench_faddeeva|native|50|0|HeCBench rsbench-hip"
  "HLLD|native|20|0|cholla-hydro/cholla hlld_cuda.cu"
  "CED-NMS|native|50|0|HeCBench ced-hip"
  "TIGRE_Siddon|tigre|20|0|CERN/TIGRE Siddon_projection.cu"
  "clink|clink|5|0|HeCBench / CGO'24 clink-hip (LSTM)"
  "XSBench|xsbench|5|0|ANL XSBench / CGO'24"
  "Quicksort|quicksort|5|0|HeCBench / CGO'24 quicksort-hip"
  "HiPIMS_NSWEs2nd|native|20|0|HEMLab/HiPIMS-CUDA NSWEs2nd (GPL-3.0)"
  "BGFlood_ButtingerY|native|50|0|CyprienBosserelle/BG_Flood FP32 (GPL-3.0)"
  "BGFlood_ButtingerX_f64|native|50|0|CyprienBosserelle/BG_Flood FP64 (GPL-3.0)"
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

# Compile device LLVM 12 IR for a benchmark from source into $bdir/clean.ll
compile_source_ir() {
  local name="$1" bdir="$2"
  case "$name" in
    TPACF)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/tpacf/tpacf.hip" "$BENCH_DIR/tpacf" \
        "$bdir/clean.ll" "$bdir/fe.log" -fno-unroll-loops
      ;;
    vLLM_quant)
      # Compile with minimal AMDGPU device shim + upstream LLVM 12 opt -O3 so
      # ROCm 4.2 SimplifyCFG does not speculatively if-convert ldexpf diamonds.
      "$ROCM42/llvm/bin/clang++" -x hip --cuda-device-only --offload-arch=gfx906 \
        -nogpulib -nogpuinc -D__HIP_SHIM__ -include "$BENCH_DIR/common/hip_dev_shim.h" \
        -O3 -Xclang -disable-llvm-passes -ffp-contract=off -S -emit-llvm \
        "$BENCH_DIR/vllm_quant/vllm_quant.hip" -o "$bdir/unopt.raw.ll" >"$bdir/fe.log" 2>&1
      strip_for_llvm12 "$bdir/unopt.raw.ll" "$bdir/unopt.ll"
      "$OURS_OPT" -O3 -S "$bdir/unopt.ll" -o "$bdir/clean.ll" >>"$bdir/fe.log" 2>&1
      ;;
    cholla_exact)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/cholla_exact/cholla_exact.hip" "$BENCH_DIR/cholla_exact" \
        "$bdir/clean.ll" "$bdir/fe.log"
      ;;
    rsbench_faddeeva)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/rsbench_faddeeva/rsbench_faddeeva.hip" "$BENCH_DIR/rsbench_faddeeva" \
        "$bdir/clean.ll" "$bdir/fe.log" -fno-unroll-loops
      ;;
    HLLD)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/hlld/riemann_solvers/hlld_cuda.cu" "$BENCH_DIR/hlld" \
        "$bdir/clean.ll" "$bdir/fe.log" -DMHD
      ;;
    CED-NMS)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/ced_nms/ced_nms.hip" "$BENCH_DIR/ced_nms" \
        "$bdir/clean.ll" "$bdir/fe.log"
      ;;
    TIGRE_Siddon)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/tigre_siddon/device.hip" "$BENCH_DIR/tigre_siddon" \
        "$bdir/clean.ll" "$bdir/fe.log"
      ;;
    clink)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/clink/main.cu" "$BENCH_DIR/clink" \
        "$bdir/clean.ll" "$bdir/fe.log"
      ;;
    Quicksort)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/quicksort/quicksort.cu" "$BENCH_DIR/quicksort" \
        "$bdir/clean.ll" "$bdir/fe.log"
      ;;
    XSBench)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/xsbench/Simulation.cpp" "$BENCH_DIR/xsbench" \
        "$bdir/clean.ll" "$bdir/fe.log"
      ;;
    HiPIMS_NSWEs2nd)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/hipims_nswes2nd/hipims_nswes2nd.hip" "$BENCH_DIR/hipims_nswes2nd" \
        "$bdir/clean.ll" "$bdir/fe.log"
      ;;
    BGFlood_ButtingerY|BGFlood_ButtingerX_f64)
      compile_rocm42_ir "$ROCM42" "$GCC14_FIX" \
        "$BENCH_DIR/bgflood_buttinger/bgflood_buttinger.hip" "$BENCH_DIR/bgflood_buttinger" \
        "$bdir/clean.ll" "$bdir/fe.log"
      ;;
    *)
      echo "Unknown Table 2 benchmark: $name" >&2
      exit 2
      ;;
  esac
}

# Build Base / DARM / Ours from fresh source-compiled LLVM 12 IR
build_source() {
  local name="$1" rkind="$2" darm_norep="$3"
  local bdir="$OUT_DIR/src_build/$name"
  mkdir -p "$bdir"
  [ -f "$bdir/build.ok" ] && return 0

  compile_source_ir "$name" "$bdir"
  sha256sum "$bdir/clean.ll" | awk '{print $1}' > "$bdir/input.sha256"

  local host_objs=""
  if [ "$rkind" = "xsbench" ]; then
    local sdir="$BENCH_DIR/xsbench"
    for src in Main.cpp io.cpp GridInit.cpp XSutils.cpp Materials.cpp; do
      "$ROCM63/llvm/bin/clang++" -O3 -std=c++17 -I"$ROCM63/include" -I"$sdir" -D__HIP_PLATFORM_AMD__ \
        -c "$sdir/$src" -o "$bdir/host_${src}.o" >"$bdir/host_${src}.log" 2>&1
      host_objs="$host_objs $bdir/host_${src}.o"
    done
  fi

  for role in Base DARM Ours; do
    if [ "$role" = "Base" ]; then
      cp "$bdir/clean.ll" "$bdir/$role.ll"
    elif [ "$role" = "DARM" ]; then
      local dflags=(-cfmelder -stats --cf-merging-similarity-threshold=0.2)
      [ "$darm_norep" = "1" ] && dflags+=(-disable-region-replication)
      local tlim=900
      [ "$name" = "CED-NMS" ] && tlim=120
      [ "$name" = "vLLM_quant" ] && tlim=120
      if ! timeout "$tlim" "$DARM_OPT" "${dflags[@]}" -verify -S "$bdir/clean.ll" -o "$bdir/$role.ll" >"$bdir/$role.opt.log" 2>&1; then
        echo "BUILD_FAIL" > "$bdir/$role.status"
        echo "[T2 BUILD] $name DARM BUILD_FAIL"
        continue
      fi
    else
      if ! timeout 900 "$OURS_OPT" -cfmelder -darm-pre-canonicalize=false -verify -S "$bdir/clean.ll" -o "$bdir/$role.ll" >"$bdir/$role.opt.log" 2>&1; then
        echo "BUILD_FAIL" > "$bdir/$role.status"
        echo "[T2 BUILD] $name Ours BUILD_FAIL"
        continue
      fi
    fi

    if ! lower_rocm63_hsaco "$ROCM63" "$bdir/$role.ll" "$bdir" "$role" "-O3" "1"; then
      echo "BUILD_FAIL" > "$bdir/$role.status"
      echo "[T2 BUILD] $name $role BUILD_FAIL (backend)"
      continue
    fi

    if [ "$rkind" = "clink" ]; then
      bundle_and_link_hip "$ROCM63" "$bdir/$role.hsaco" "$BENCH_DIR/clink/main.cu" "$BENCH_DIR/clink" "$bdir" "$role" "-O3" "-fopenmp" "" ""
    elif [ "$rkind" = "quicksort" ]; then
      bundle_and_link_hip "$ROCM63" "$bdir/$role.hsaco" "$BENCH_DIR/quicksort/quicksort.cu" "$BENCH_DIR/quicksort" "$bdir" "$role" "-O3" "" "" ""
    elif [ "$rkind" = "xsbench" ]; then
      bundle_and_link_hip "$ROCM63" "$bdir/$role.hsaco" "$BENCH_DIR/xsbench/Simulation.cpp" "$BENCH_DIR/xsbench" "$bdir" "$role" "-O3" "" "$host_objs" ""
    fi

    echo "PASS" > "$bdir/$role.status"
  done

  if [ "$rkind" = "tigre" ]; then
    local sdir="$BENCH_DIR/tigre_siddon"
    "$ROCM63/bin/hipcc" -O3 -std=c++17 -I"$sdir" "$sdir/run_tigre_ab.hip" -o "$bdir/run_tigre_ab" >"$bdir/runner.log" 2>&1
  fi

  touch "$bdir/build.ok"
  echo "[T2 BUILD] $name Base=$(cat "$bdir/Base.status") DARM=$(cat "$bdir/DARM.status") Ours=$(cat "$bdir/Ours.status")"
}

# Measure & verify a source-built benchmark
measure_source() {
  local name="$1" rkind="$2" n_rounds="$3" darm_norep="$4" src_lbl="$5"
  local bdir="$OUT_DIR/src_build/$name"
  local sha
  sha="$(cat "$bdir/input.sha256")"
  local mb="" md="" mo="" unit="ms" status="PASS" note="PASS" disp="$name"

  if [ "$rkind" = "native" ]; then
    unit="us"
    local roles=()
    for r in Base DARM Ours; do
      [ "$(cat "$bdir/$r.status")" = "PASS" ] && roles+=("$r")
    done
    [ "$darm_norep" = "1" ] && note="DARM -disable-region-replication"
    [ "$(cat "$bdir/DARM.status")" != "PASS" ] && note="DARM BUILD_FAIL"

    local r_args=("$name" "$n_rounds")
    for r in "${roles[@]}"; do r_args+=("${r}:$bdir/$r.hsaco"); done
    if ! "$NATIVE_RUNNER" "${r_args[@]}" >"$bdir/gpu.log" 2>&1; then
      status="FAIL"
    fi
    mb="$(awk '$1=="RESULT" && $2=="Base" && $4==1 {print $3}' "$bdir/gpu.log")"
    md="$(awk '$1=="RESULT" && $2=="DARM" && $4==1 {print $3}' "$bdir/gpu.log")"
    mo="$(awk '$1=="RESULT" && $2=="Ours" && $4==1 {print $3}' "$bdir/gpu.log")"
    if [ -z "$mb" ] || [ -z "$mo" ]; then
      status="FAIL"; note="RUN_OR_VERIFY_FAIL"
    fi

  elif [ "$rkind" = "tigre" ]; then
    "$bdir/run_tigre_ab" "$bdir/Base.hsaco" "$bdir/DARM.hsaco" "$bdir/Ours.hsaco" >"$bdir/gpu.log" 2>&1
    if grep -q 'VERIFY DARM.*bit_diffs=0' "$bdir/gpu.log" && grep -q 'VERIFY fix12.*bit_diffs=0' "$bdir/gpu.log"; then
      note="PASS 0 bit diff"
    else
      status="FAIL"; note="VERIFY_FAIL"
    fi
    mb="$(awk '/^TIMING Base /{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu.log")"
    md="$(awk '/^TIMING DARM /{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu.log")"
    mo="$(awk '/^TIMING fix12/{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu.log")"

  elif [ "$rkind" = "clink" ]; then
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

  elif [ "$rkind" = "xsbench" ]; then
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

  elif [ "$rkind" = "quicksort" ]; then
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
  printf "[T2 GPU] %-22s Base=%10s%s DARM=%10s%s (%sx) Ours=%10s%s (%sx Base, %sx DARM) [%s]\n" \
    "$disp" "$mb" "$unit" "${md:-N/A}" "$unit" "${db:-N/A}" "$mo" "$unit" "${ob:-N/A}" "${od:-N/A}" "$note"
}

SEL_SOURCE=()
for entry in "${SOURCE_CASES[@]}"; do
  IFS='|' read -r name rkind n_rounds norep src_lbl <<< "$entry"
  matches_filter "$name" && SEL_SOURCE+=("$entry")
done
[ ${#SEL_SOURCE[@]} -gt 0 ] || { echo "No Table 2 cases matched filter: $FILTER" >&2; exit 1; }

echo "=== Table 2: Building ${#SEL_SOURCE[@]} source-built native GPU benchmarks ==="
for entry in "${SEL_SOURCE[@]}"; do
  IFS='|' read -r name rkind n_rounds norep src_lbl <<< "$entry"
  build_source "$name" "$rkind" "$norep"
done

[ "$BUILD_ONLY" -eq 1 ] && exit 0

CSV="$OUT_DIR/table2_native_gpu.csv"
echo "benchmark,source,unit,shared_ir_sha256,Base,DARM,Ours,DARM_vs_Base,Ours_vs_Base,Ours_vs_DARM,status,note" > "$CSV"

echo "=== Table 2: Measuring under $LOCK_FILE ==="
exec 9>"$LOCK_FILE"
flock -x 9
for entry in "${SEL_SOURCE[@]}"; do
  IFS='|' read -r name rkind n_rounds norep src_lbl <<< "$entry"
  measure_source "$name" "$rkind" "$n_rounds" "$norep" "$src_lbl"
done
flock -u 9

all_ob="$(awk -F, 'NR>1 && $9!="" {print $9}' "$CSV" | geomean_stream)"
p_db="$(awk -F, 'NR>1 && $8!="" {print $8}' "$CSV" | geomean_stream)"
p_ob="$(awk -F, 'NR>1 && $8!="" && $9!="" {print $9}' "$CSV" | geomean_stream)"
p_od="$(awk -F, 'NR>1 && $10!="" {print $10}' "$CSV" | geomean_stream)"

echo "=== Table 2 Geomean (All)    : Ours/Base=${all_ob}x ==="
echo "=== Table 2 Geomean (Paired) : DARM/Base=${p_db}x  Ours/Base=${p_ob}x  Ours/DARM=${p_od}x ==="
echo "CSV: $CSV"
