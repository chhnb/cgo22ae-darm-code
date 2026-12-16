#!/usr/bin/env bash
# Native ROCm 7.2.4 (LLVM 22) 4-Way GPU Evaluation on AMD Radeon PRO W7900D (gfx1100)
# Base vs DARM (LLVM 22 port) vs Ours_insts vs Ours_cycles (gfx1100 calibrated)
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OLD_BUNDLE="$SCRIPT_DIR"
source "$OLD_BUNDLE/lib_common.sh"

ROCM_PATH="${ROCM_PATH:-/opt/rocm}"
LLVM_BIN="$ROCM_PATH/lib/llvm/bin"
[ -x "$LLVM_BIN/llc" ] || LLVM_BIN="$ROCM_PATH/llvm/bin"
LLVM_LIB="$(cd "$LLVM_BIN/../lib" 2>/dev/null && pwd || echo "$ROCM_PATH/lib")"
CLANGXX="$LLVM_BIN/clang++"
LLC="$LLVM_BIN/llc"
LLD="$LLVM_BIN/ld.lld"
BUNDLER="$LLVM_BIN/clang-offload-bundler"
HIPCC="$ROCM_PATH/bin/hipcc"
CC_BIN="$(command -v gcc || echo "$LLVM_BIN/clang")"

OUT_DIR="${OUT_DIR:-$SCRIPT_DIR/out_native}"
EXPORT_DIR="${EXPORT_DIR:-/workspace}"
ROUNDS=5
ONLY=""
FILTER=""

while [ $# -gt 0 ]; do
  case "$1" in
    --rounds) ROUNDS="$2"; shift 2 ;;
    --only)   ONLY="$2"; shift 2 ;;   # t2_w32, t2_w64, t1_w64, t1_w32
    --filter) FILTER="$2"; shift 2 ;;
    *) echo "Unknown arg: $1" >&2; exit 2 ;;
  esac
done

export HIP_VISIBLE_DEVICES=0
export ROCR_VISIBLE_DEVICES=0

mkdir -p "$OUT_DIR" "$OUT_DIR/logs"
LOG_FILE="$OUT_DIR/w7900d_rocm724_run.log"
CSV_ALL="$OUT_DIR/w7900d_rocm724_all.csv"

sync_exports() {
  if [ -d "$EXPORT_DIR" ] && [ -w "$EXPORT_DIR" ]; then
    cp -f "$CSV_ALL" "$EXPORT_DIR/w7900d_rocm724_all.csv" 2>/dev/null || true
    cp -f "$LOG_FILE" "$EXPORT_DIR/w7900d_rocm724_run.log" 2>/dev/null || true
    for f in "$OUT_DIR"/w7900d_rocm724_*.csv; do
      [ -f "$f" ] && cp -f "$f" "$EXPORT_DIR/$(basename "$f")" 2>/dev/null || true
    done
  fi
}

exec > >(tee "$LOG_FILE") 2>&1

echo "========================================================================"
echo "  NATIVE ROCm 7.2.4 (LLVM 22) 4-Way GPU Eval on W7900D (gfx1100)"
echo "  Base vs DARM(LLVM22) vs Ours_insts vs Ours_cycles(gfx1100)"
echo "  LLC     : $LLC"
echo "  ROUNDS  : $ROUNDS"
echo "========================================================================"
"$LLC" --version | head -n 3

OMP_FLAG=""
if echo 'int main(){return 0;}' | "$CLANGXX" -x c++ -fopenmp -L"$LLVM_LIB" -Wl,-rpath,"$LLVM_LIB" - -o "$OUT_DIR/.omp_probe" >/dev/null 2>&1; then
  OMP_FLAG="-fopenmp"; rm -f "$OUT_DIR/.omp_probe"
fi
BUNDLE_TARGETS="host-x86_64-unknown-linux-gnu,hipv4-amdgcn-amd-amdhsa--gfx1100"

NATIVE_RUNNER="$OUT_DIR/native_gpu_runner"
TIGRE_RUNNER="$OUT_DIR/run_tigre_ab"
D2H_DIFF="$OUT_DIR/d2h_diff"
VERIFY_SO="$OUT_DIR/libverify_d2h.so"
[ -x "$NATIVE_RUNNER" ] || "$HIPCC" -O3 -std=c++17 "$OLD_BUNDLE/native_gpu_runner.cpp" -o "$NATIVE_RUNNER"
[ -x "$TIGRE_RUNNER" ]  || "$HIPCC" -O3 -std=c++17 -I"$OLD_BUNDLE/benchmarks/tigre_siddon" "$OLD_BUNDLE/benchmarks/tigre_siddon/run_tigre_ab.hip" -o "$TIGRE_RUNNER"
[ -x "$D2H_DIFF" ]      || "$CC_BIN" -O2 "$OLD_BUNDLE/d2h_diff.c" -lm -o "$D2H_DIFF"
[ -f "$VERIFY_SO" ]     || "$CC_BIN" -O2 -shared -fPIC "$OLD_BUNDLE/verify_d2h.c" -ldl -o "$VERIFY_SO"

matches_filter() {
  local name="$1"
  [ -z "$FILTER" ] && return 0
  local IFS=','
  for tok in $FILTER; do [ "$tok" = "$name" ] && return 0; done
  return 1
}

should_run_group() {
  local g="$1"
  [ -z "$ONLY" ] && { [ "$g" != "t1_w32" ]; return; }
  local IFS=','
  for tok in $ONLY; do [ "$tok" = "$g" ] && return 0; done
  return 1
}

lower_native_gfx1100() {
  local in_ll="$1" out_hsaco="$2" opt_lvl="$3" wave_mode="$4" extra_llc="$5" log_pfx="$6"
  local obj="${out_hsaco%.hsaco}.o"
  local mattr="+wavefrontsize64"
  [ "$wave_mode" = "wave32" ] && mattr="-wavefrontsize64,+wavefrontsize32"
  # shellcheck disable=SC2086
  "$LLC" "$opt_lvl" -mtriple=amdgcn-amd-amdhsa -mcpu=gfx1100 \
    -mattr="$mattr" --amdhsa-code-object-version=5 $extra_llc \
    -filetype=obj "$in_ll" -o "$obj" >"${log_pfx}.llc.log" 2>&1 || return 1
  "$LLD" -flavor gnu --no-undefined -shared -o "$out_hsaco" "$obj" >"${log_pfx}.lld.log" 2>&1 || return 1
  rm -f "$obj"
}

bundle_and_link_gfx1100() {
  local co="$1" main_cu="$2" inc_dir="$3" out_dir="$4" tag="$5"
  local opt_lvl="$6" extra_host_flags="$7" extra_link_objs="$8" extra_link_libs="$9"
  local hipfb="$out_dir/$tag.hipfb"
  local host_o="$out_dir/$tag.host.o"
  local exe="$out_dir/exe_$tag"
  "$BUNDLER" -type=o -bundle-align=4096 -targets="$BUNDLE_TARGETS" \
    -input=/dev/null -input="$co" -output="$hipfb" >"$out_dir/$tag.bundle.log" 2>&1 || return 1
  # shellcheck disable=SC2086
  "$CLANGXX" -x hip --cuda-host-only --offload-arch=gfx1100 \
    --rocm-path="$ROCM_PATH" -I"$ROCM_PATH/include" -I"$inc_dir" -D__HIP_PLATFORM_AMD__ \
    "$opt_lvl" -std=c++17 $extra_host_flags \
    -Xclang -fcuda-include-gpubinary -Xclang "$hipfb" \
    -c "$main_cu" -o "$host_o" >"$out_dir/$tag.host.log" 2>&1 || return 1
  # shellcheck disable=SC2086
  "$CLANGXX" "$opt_lvl" $extra_host_flags "$host_o" $extra_link_objs \
    -L"$ROCM_PATH/lib" -Wl,-rpath,"$ROCM_PATH/lib" \
    -L"$LLVM_LIB" -Wl,-rpath,"$LLVM_LIB" \
    -lamdhip64 -lm $extra_link_libs -o "$exe" >"$out_dir/$tag.link.log" 2>&1 || return 1
}

HEADER="group,wave,benchmark,unit,Base,DARM,Ours_insts,Ours_cycles,DARM_vs_Base,Ours_insts_vs_Base,Ours_cycles_vs_Base,Ours_cycles_vs_DARM,status,note"
echo "$HEADER" > "$CSV_ALL"
sync_exports

record_row() {
  local grp="$1" wave="$2" disp="$3" unit="$4" mb="$5" md="$6" mi="$7" mc="$8" status="$9" note="${10}"
  local db ib cb cd
  db="$(ratio_val "$mb" "$md")"
  ib="$(ratio_val "$mb" "$mi")"
  cb="$(ratio_val "$mb" "$mc")"
  cd="$(ratio_val "$md" "$mc")"
  local row="$grp,$wave,$disp,$unit,$mb,$md,$mi,$mc,$db,$ib,$cb,$cd,$status,$note"
  echo "$row" >> "$CSV_ALL"
  echo "$row" >> "$OUT_DIR/w7900d_rocm724_${grp}.csv"
  printf "[%-6s] %-22s Base=%10s%s DARM=%10s(%sx) Insts=%10s(%sx) Cycles=%10s(%sx Base, %sx DARM) [%s:%s]\n" \
    "$grp" "$disp" "${mb:-N/A}" "$unit" "${md:-N/A}" "${db:-N/A}" "${mi:-N/A}" "${ib:-N/A}" "${mc:-N/A}" "${cb:-N/A}" "${cd:-N/A}" "$status" "$note"
  sync_exports
}

T2_CASES=(
  "TPACF|native|20"
  "vLLM_quant|native|20"
  "cholla_exact|native|50"
  "rsbench_faddeeva|native|50"
  "HLLD|native|20"
  "CED-NMS|native|50"
  "TIGRE_Siddon|tigre|20"
  "clink|clink|5"
  "XSBench|xsbench|5"
  "Quicksort|quicksort|5"
  "HiPIMS_NSWEs2nd|native|20"
  "BGFlood_ButtingerY|native|50"
  "BGFlood_ButtingerX_f64|native|50"
)

run_t2_group() {
  local grp="$1" wave="$2"
  echo "$HEADER" > "$OUT_DIR/w7900d_rocm724_${grp}.csv"
  echo ""
  echo "=== Running Table 2 Native ROCm 7.2.4 4-Way ($wave) ==="
  for entry in "${T2_CASES[@]}"; do
    IFS='|' read -r name rkind n_rounds <<< "$entry"
    matches_filter "$name" || continue
    lldir="$SCRIPT_DIR/t2/$wave/$name"
    bdir="$OUT_DIR/$grp/$name"
    mkdir -p "$bdir"

    mb="" md="" mi="" mc="" unit="ms" status="PASS" note="OK"
    [ "$name" = "vLLM_quant" ] || [ "$name" = "HLLD" ] && note="DARM_NOREP"

    roles=(Base)
    [ -f "$lldir/DARM.ll" ] && roles+=(DARM) || note="DARM_OPT_FAIL"
    roles+=(Ours_insts Ours_cycles)

    lower_ok=1
    darm_ok=0
    for r in "${roles[@]}"; do
      if lower_native_gfx1100 "$lldir/$r.ll" "$bdir/$r.hsaco" "-O3" "$wave" "" "$bdir/$r"; then
        [ "$r" = "DARM" ] && darm_ok=1
      else
        if [ "$r" = "DARM" ]; then
          rm -f "$bdir/DARM.hsaco"; note="DARM_LLC_FAIL"
        else
          lower_ok=0; break
        fi
      fi
    done
    if [ "$lower_ok" -eq 0 ]; then
      record_row "$grp" "$wave" "$name" "$unit" "" "" "" "" "LOWER_FAIL" "LLC_ERR"
      continue
    fi

    active_roles=(Base)
    [ "$darm_ok" -eq 1 ] && active_roles+=(DARM)
    active_roles+=(Ours_insts Ours_cycles)

    if [ "$rkind" = "native" ]; then
      unit="us"
      r_args=("$name" "$n_rounds")
      for r in "${active_roles[@]}"; do r_args+=("${r}:$bdir/$r.hsaco"); done
      if ! "$NATIVE_RUNNER" "${r_args[@]}" >"$bdir/gpu.log" 2>&1; then
        # If DARM caused runtime crash/verify failure, retry without DARM so Ours still runs!
        if [ "$darm_ok" -eq 1 ]; then
          note="DARM_RUN_FAIL"
          if "$NATIVE_RUNNER" "$name" "$n_rounds" "Base:$bdir/Base.hsaco" "Ours_insts:$bdir/Ours_insts.hsaco" "Ours_cycles:$bdir/Ours_cycles.hsaco" >"$bdir/gpu.log" 2>&1; then
            mb="$(awk '$1=="RESULT" && $2=="Base" && $4==1 {print $3}' "$bdir/gpu.log")"
            mi="$(awk '$1=="RESULT" && $2=="Ours_insts" && $4==1 {print $3}' "$bdir/gpu.log")"
            mc="$(awk '$1=="RESULT" && $2=="Ours_cycles" && $4==1 {print $3}' "$bdir/gpu.log")"
          else
            status="FAIL"; note="RUNNER_ERR"
          fi
        else
          status="FAIL"; note="RUNNER_ERR"
        fi
      else
        mb="$(awk '$1=="RESULT" && $2=="Base" && $4==1 {print $3}' "$bdir/gpu.log")"
        md="$(awk '$1=="RESULT" && $2=="DARM" && $4==1 {print $3}' "$bdir/gpu.log")"
        mi="$(awk '$1=="RESULT" && $2=="Ours_insts" && $4==1 {print $3}' "$bdir/gpu.log")"
        mc="$(awk '$1=="RESULT" && $2=="Ours_cycles" && $4==1 {print $3}' "$bdir/gpu.log")"
        [ "$darm_ok" -eq 1 ] && [ -z "$md" ] && note="DARM_VERIFY_FAIL"
        [ -n "$mb" ] && [ -n "$mc" ] || { status="FAIL"; note="VERIFY_FAIL"; }
      fi

    elif [ "$rkind" = "tigre" ]; then
      unit="ms"
      if ! "$TIGRE_RUNNER" "$bdir/Base.hsaco" "$bdir/DARM.hsaco" "$bdir/Ours_cycles.hsaco" >"$bdir/gpu_main.log" 2>&1; then
        status="FAIL"; note="RUNNER_ERR"
      else
        grep -q 'VERIFY DARM.*bit_diffs=0' "$bdir/gpu_main.log" || note="DARM_VERIFY_FAIL"
        grep -q 'VERIFY fix12.*bit_diffs=0' "$bdir/gpu_main.log" || status="VERIFY_FAIL_CYCLES"
        mb="$(awk '/^TIMING Base /{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu_main.log")"
        md="$(awk '/^TIMING DARM /{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu_main.log")"
        mc="$(awk '/^TIMING fix12/{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu_main.log")"
        if "$TIGRE_RUNNER" "$bdir/Base.hsaco" "$bdir/Ours_insts.hsaco" "$bdir/Ours_cycles.hsaco" >"$bdir/gpu_insts.log" 2>&1; then
          grep -q 'VERIFY DARM.*bit_diffs=0' "$bdir/gpu_insts.log" || status="VERIFY_FAIL_INSTS"
          mi="$(awk '/^TIMING DARM /{for(i=1;i<=NF;i++) if($i~/^median=/){sub(/^median=/,"",$i); print $i}}' "$bdir/gpu_insts.log")"
        fi
      fi

    elif [ "$rkind" = "clink" ] || [ "$rkind" = "xsbench" ] || [ "$rkind" = "quicksort" ]; then
      sdir="$OLD_BUNDLE/benchmarks/$rkind"
      host_objs=""
      build_ok=1
      if [ "$rkind" = "xsbench" ]; then
        unit="s"
        for src in Main.cpp io.cpp GridInit.cpp XSutils.cpp Materials.cpp; do
          "$CLANGXX" -O3 -std=c++17 -include cstring -I"$ROCM_PATH/include" -I"$sdir" -D__HIP_PLATFORM_AMD__ \
            -c "$sdir/$src" -o "$bdir/host_${src}.o" >"$bdir/host_${src}.log" 2>&1 || { build_ok=0; break; }
          host_objs="$host_objs $bdir/host_${src}.o"
        done
      fi
      if [ "$build_ok" -eq 1 ]; then
        for r in "${active_roles[@]}"; do
          if [ "$rkind" = "clink" ]; then
            bundle_and_link_gfx1100 "$bdir/$r.hsaco" "$sdir/main.cu" "$sdir" "$bdir" "$r" "-O3" "$OMP_FLAG" "" "" || build_ok=0
          elif [ "$rkind" = "quicksort" ]; then
            bundle_and_link_gfx1100 "$bdir/$r.hsaco" "$sdir/quicksort.cu" "$sdir" "$bdir" "$r" "-O3" "" "" "" || build_ok=0
          elif [ "$rkind" = "xsbench" ]; then
            bundle_and_link_gfx1100 "$bdir/$r.hsaco" "$sdir/Simulation.cpp" "$sdir" "$bdir" "$r" "-O3" "-include cstring" "$host_objs" "" || build_ok=0
          fi
          [ "$build_ok" -eq 1 ] || break
        done
      fi
      if [ "$build_ok" -eq 0 ]; then
        status="BUILD_FAIL"; note="HOST_ERR"
      else
        nr="${#active_roles[@]}"
        for r in "${active_roles[@]}"; do : > "$bdir/$r.t"; done
        echo -n "  [$grp $name] running ${ROUNDS}x${nr} rounds: "
        for ((rd = 0; rd < ROUNDS; rd++)); do
          for ((k = 0; k < nr; k++)); do
            r="${active_roles[$(( (rd + k) % nr ))]}"
            log="$bdir/gpu_r${rd}_${r}.log"
            echo -n "."
            if [ "$rkind" = "clink" ]; then
              (cd "$sdir" && "$bdir/exe_$r" 5) >"$log" 2>&1 || status="RUN_ERR"
              np="$(grep -c '^PASS$' "$log" || true)"
              [ "$np" -ge 2 ] || { [ "$r" = "DARM" ] && note="DARM_VERIFY_FAIL" || status="VERIFY_FAIL"; }
              awk '/Average kernel time:/ {print $(NF-1)}' "$log" >> "$bdir/$r.t"
            elif [ "$rkind" = "xsbench" ]; then
              "$bdir/exe_$r" -m event -s large >"$log" 2>&1 || status="RUN_ERR"
              grep -q '(Valid)' "$log" || { [ "$r" = "DARM" ] && note="DARM_VERIFY_FAIL" || status="VERIFY_FAIL"; }
              awk '/^Runtime:/ {print $2}' "$log" >> "$bdir/$r.t"
            elif [ "$rkind" = "quicksort" ]; then
              "$bdir/exe_$r" 5 2048 2048 >"$log" 2>&1 || status="RUN_ERR"
              n_ok="$(grep -c 'Number of failures: 0 out of' "$log" || true)"
              [ "$n_ok" -eq 3 ] || { [ "$r" = "DARM" ] && note="DARM_VERIFY_FAIL" || status="VERIFY_FAIL"; }
              awk '/\(data type: double\)/ { in_d = 1 } in_d && /^Average Time:/ { printf "%.6f\n", $3; exit }' "$log" >> "$bdir/$r.t"
            fi
          done
        done
        echo " done"
        mb="$(median_stream < "$bdir/Base.t" || true)"
        [ "$darm_ok" -eq 1 ] && md="$(median_stream < "$bdir/DARM.t" || true)"
        mi="$(median_stream < "$bdir/Ours_insts.t" || true)"
        mc="$(median_stream < "$bdir/Ours_cycles.t" || true)"
      fi
    fi

    record_row "$grp" "$wave" "$name" "$unit" "$mb" "$md" "$mi" "$mc" "$status" "$note"
  done
}

BENCH_CGO22="$OLD_BUNDLE/benchmarks/cgo22"
T1_CASES=(
  "BIT|32|bitonic_sort.cpp|-O3|||"
  "BIT|64|bitonic_sort.cpp|-O3|||"
  "BIT|128|bitonic_sort.cpp|-O3|||"
  "BIT|256|bitonic_sort.cpp|-O3|||"
  "PCM|32|pcm.hip.cpp|-O3|||"
  "PCM|64|pcm.hip.cpp|-O3|||"
  "PCM|128|pcm.hip.cpp|-O3|||"
  "PCM|256|pcm.hip.cpp|-O3|||"
  "DCT|4|dctq.cpp|-O3|||"
  "DCT|8|dctq.cpp|-O3|||"
  "DCT|16|dctq.cpp|-O3|||"
  "MS|32|mergesort.cpp|-O3|||"
  "MS|64|mergesort.cpp|-O3|||"
  "MS|128|mergesort.cpp|-O3|||"
  "MS|256|mergesort.cpp|-O3|||"
  "LUD|8|lud_kernel.hip.cpp|-O2|-s 16384||"
  "LUD|16|lud_kernel.hip.cpp|-O2|-s 16384||"
  "LUD|32|lud_kernel.hip.cpp|-O2|-s 16384||"
  "LUD|64|lud_kernel.hip.cpp|-O2|-s 16384||"
  "SRAD|16|srad.hip.cpp|-O3|4096 4096 0 127 0 127 0.5 2||"
  "SRAD|32|srad.hip.cpp|-O3|4096 4096 0 127 0 127 0.5 2||"
  "NQU|64|nqueen.hip.cpp|-O3|-g 15 128|-I./common/inc/|-L./common/lib/ -lcutil_x86_64"
  "NQU|96|nqueen.hip.cpp|-O3|-g 15 192|-I./common/inc/|-L./common/lib/ -lcutil_x86_64"
  "NQU|128|nqueen.hip.cpp|-O3|-g 15 256|-I./common/inc/|-L./common/lib/ -lcutil_x86_64"
  "NQU|256|nqueen.hip.cpp|-O3|-g 15 512|-I./common/inc/|-L./common/lib/ -lcutil_x86_64"
  "GPU_EX|32|gpu_example.cpp|-O3||-fno-unroll-loops|"
)

compare_d2h_pair() {
  local name="$1" ref_dir="$2" cand_dir="$3"
  local refs=("$ref_dir"/oracle.d2h_*.bin)
  local cands=("$cand_dir"/oracle.d2h_*.bin)
  [ -f "${refs[0]}" ] || return 1
  [ "${#refs[@]}" -eq "${#cands[@]}" ] || return 1
  local i
  for ((i = 0; i < ${#refs[@]}; i++)); do
    cmp -s "${refs[$i]}" "${cands[$i]}" && continue
    if [ "$name" = "DCT" ] || [ "$name" = "LUD" ] || [ "$name" = "SRAD" ]; then
      "$D2H_DIFF" "${refs[$i]}" "${cands[$i]}" || return 1
    else
      return 1
    fi
  done
  return 0
}

run_t1_sample() {
  local name="$1" sdir="$2" args_str="$3" rdir="$4" label="$5" verify="$6"
  local log="$rdir/${label}.log"
  local preload_env=()
  if [ "$verify" = "1" ] && [ "$name" != "NQU" ] && [ -f "$VERIFY_SO" ]; then
    rm -f "$rdir"/oracle.d2h_*.bin
    preload_env=(LD_PRELOAD="$VERIFY_SO" DARM_VERIFY_PREFIX="$rdir/oracle")
  fi
  # shellcheck disable=SC2086
  if ! (cd "$sdir" && env "${preload_env[@]}" timeout 240 "$rdir/exe_run" $args_str >"$log" 2>&1); then
    echo "ERR"; return 0
  fi
  if grep -qiE '\b(FAIL|FAILED|MISMATCH|INCORRECT)\b|HIP error|illegal memory access' "$log"; then
    echo "ERR"; return 0
  fi
  if [ "$name" = "NQU" ] && ! grep -qE 'GPU:\s*15 queen\s*=\s*2279184\b' "$log"; then
    echo "ERR"; return 0
  fi
  awk '/execution time[[:space:]]*=[[:space:]]*[0-9.]+/ {
         sub(/.*execution time[[:space:]]*=[[:space:]]*/, "");
         match($0, /^[0-9.]+/);
         if (RLENGTH > 0) val = substr($0, RSTART, RLENGTH);
       }
       END { if (val != "" && val + 0 > 0) print val; else print "ERR"; }' "$log"
}

run_t1_group() {
  local grp="$1" wave="$2"
  echo "$HEADER" > "$OUT_DIR/w7900d_rocm724_${grp}.csv"
  echo ""
  echo "=== Running Table 1 (26 CGO'22) Native ROCm 7.2.4 4-Way ($wave) ==="
  for entry in "${T1_CASES[@]}"; do
    IFS='|' read -r name bs src lvl args_str xhost xlibs <<< "$entry"
    disp="${name}-bs${bs}"
    matches_filter "$disp" || matches_filter "$name" || continue
    lldir="$SCRIPT_DIR/t1/$wave/$disp"
    pdir="$OUT_DIR/$grp/$disp"
    mkdir -p "$pdir"
    if [ "$name" = "GPU_EX" ]; then
      sdir="$BENCH_CGO22/customization/gpu_example"
      block_flag=""
    else
      sdir="$BENCH_CGO22/benchmarks/$name"
      block_flag="-DBLOCK_SIZE=$bs"
    fi
    extra_llc=""
    [ "$name" = "MS" ] && extra_llc="-amdgpu-function-calls=0"

    roles=(Base)
    note="OK"
    [ -f "$lldir/DARM.ll" ] && roles+=(DARM) || note="DARM_OPT_FAIL"
    roles+=(Ours_insts Ours_cycles)

    build_ok=1
    darm_ok=0
    for role in "${roles[@]}"; do
      rdir="$pdir/$role"
      mkdir -p "$rdir"
      if ! lower_native_gfx1100 "$lldir/$role.ll" "$rdir/$role.hsaco" "$lvl" "$wave" "$extra_llc" "$rdir/$role"; then
        [ "$role" = "DARM" ] && { note="DARM_LLC_FAIL"; continue; }
        build_ok=0; break
      fi
      extra_objs=""
      if [ "$name" = "LUD" ]; then
        "$CC_BIN" -O2 -I"$sdir/common" -c "$sdir/common/common.c" -o "$rdir/common.o" >"$rdir/common.log" 2>&1 || build_ok=0
        "$CLANGXX" -I"$ROCM_PATH/include" -I"$sdir" -I"$sdir/common" -D__HIP_PLATFORM_AMD__ \
          "$lvl" "$block_flag" -c "$sdir/lud.hip.cpp" -o "$rdir/lud_host.o" >"$rdir/lud_host.log" 2>&1 || build_ok=0
        extra_objs="$rdir/common.o $rdir/lud_host.o"
      fi
      if [ "$build_ok" -eq 1 ]; then
        (cd "$sdir" && bundle_and_link_gfx1100 "$rdir/$role.hsaco" "$sdir/$src" "$sdir" "$rdir" "run" \
          "$lvl" "$block_flag $xhost" "$extra_objs" "$xlibs") || {
            [ "$role" = "DARM" ] && { note="DARM_HOST_FAIL"; continue; }
            build_ok=0; break
          }
        [ "$role" = "DARM" ] && darm_ok=1
      fi
    done
    if [ "$build_ok" -eq 0 ]; then
      record_row "$grp" "$wave" "$disp" "ms" "" "" "" "" "BUILD_FAIL" "LOWER_OR_HOST_ERR"
      continue
    fi

    active_roles=(Base)
    [ "$darm_ok" -eq 1 ] && active_roles+=(DARM)
    active_roles+=(Ours_insts Ours_cycles)

    status="PASS"
    for role in "${active_roles[@]}"; do
      v="$(run_t1_sample "$name" "$sdir" "$args_str" "$pdir/$role" "oracle" 1)"
      if [ "$v" = "ERR" ]; then
        if [ "$role" = "DARM" ]; then
          darm_ok=0; note="DARM_RUN_FAIL"
        else
          status="ORACLE_FAIL"; note="$role"
        fi
      fi
    done
    if [ "$status" = "PASS" ] && [ "$name" != "NQU" ] && [ -f "$VERIFY_SO" ]; then
      if [ "$darm_ok" -eq 1 ]; then
        compare_d2h_pair "$name" "$pdir/Base" "$pdir/DARM" || { darm_ok=0; note="DARM_D2H_MISMATCH"; }
      fi
      compare_d2h_pair "$name" "$pdir/Base" "$pdir/Ours_insts"  || status="D2H_MISMATCH_INSTS"
      compare_d2h_pair "$name" "$pdir/Base" "$pdir/Ours_cycles" || status="D2H_MISMATCH_CYCLES"
    fi
    rm -f "$pdir"/*/oracle.d2h_*.bin

    active_roles=(Base)
    [ "$darm_ok" -eq 1 ] && active_roles+=(DARM)
    active_roles+=(Ours_insts Ours_cycles)
    nr="${#active_roles[@]}"

    for r in "${active_roles[@]}"; do : > "$pdir/$r.times"; done
    echo -n "  [$grp $disp] running ${ROUNDS}x${nr} rounds: "
    for ((rd = 0; rd < ROUNDS; rd++)); do
      for ((k = 0; k < nr; k++)); do
        r="${active_roles[$(( (rd + k) % nr ))]}"
        echo -n "."
        t="$(run_t1_sample "$name" "$sdir" "$args_str" "$pdir/$r" "r${rd}" 0)"
        [ "$t" != "ERR" ] && echo "$t" >> "$pdir/$r.times" || status="RUN_ERR"
      done
    done
    echo " done"

    mb="$(median_stream < "$pdir/Base.times" || true)"
    md=""
    [ "$darm_ok" -eq 1 ] && md="$(median_stream < "$pdir/DARM.times" || true)"
    mi="$(median_stream < "$pdir/Ours_insts.times" || true)"
    mc="$(median_stream < "$pdir/Ours_cycles.times" || true)"
    record_row "$grp" "$wave" "$disp" "ms" "$mb" "$md" "$mi" "$mc" "$status" "$note"
  done
}

should_run_group "t2_w32" && run_t2_group "t2_w32" "wave32"
should_run_group "t2_w64" && run_t2_group "t2_w64" "wave64"
should_run_group "t1_w64" && run_t1_group "t1_w64" "wave64"
should_run_group "t1_w32" && run_t1_group "t1_w32" "wave32"

echo ""
echo "========================================================================"
echo "  NATIVE ROCm 7.2.4 (LLVM 22) 4-WAY SUMMARY ON W7900D (gfx1100)"
echo "========================================================================"
for grp in t2_w32 t2_w64 t1_w64 t1_w32; do
  f="$OUT_DIR/w7900d_rocm724_${grp}.csv"
  [ -f "$f" ] || continue
  n="$(awk -F, 'NR>1 && $11!="" {c++} END{print c+0}' "$f")"
  [ "$n" -eq 0 ] && continue
  g_db="$(awk -F, 'NR>1 && $9!="" {print $9}' "$f" | geomean_stream)"
  g_ib="$(awk -F, 'NR>1 && $10!="" {print $10}' "$f" | geomean_stream)"
  g_cb="$(awk -F, 'NR>1 && $11!="" {print $11}' "$f" | geomean_stream)"
  g_cd="$(awk -F, 'NR>1 && $12!="" {print $12}' "$f" | geomean_stream)"
  n_pass="$(awk -F, 'NR>1 && $13=="PASS" {c++} END{print c+0}' "$f")"
  printf "  %-6s (%2d/%2d PASS): DARM=%sx | Insts=%sx | Cycles(1100)=%sx | Cycles/DARM=%sx\n" \
    "$grp" "$n_pass" "$n" "$g_db" "$g_ib" "$g_cb" "$g_cd"
done
if [ -f "$OUT_DIR/w7900d_rocm724_t1_w64.csv" ] && [ -f "$OUT_DIR/w7900d_rocm724_t2_w64.csv" ]; then
  all_db="$(awk -F, 'FNR>1 && $9!="" {print $9}' "$OUT_DIR/w7900d_rocm724_t1_w64.csv" "$OUT_DIR/w7900d_rocm724_t2_w64.csv" | geomean_stream)"
  all_ib="$(awk -F, 'FNR>1 && $10!="" {print $10}' "$OUT_DIR/w7900d_rocm724_t1_w64.csv" "$OUT_DIR/w7900d_rocm724_t2_w64.csv" | geomean_stream)"
  all_cb="$(awk -F, 'FNR>1 && $11!="" {print $11}' "$OUT_DIR/w7900d_rocm724_t1_w64.csv" "$OUT_DIR/w7900d_rocm724_t2_w64.csv" | geomean_stream)"
  all_cd="$(awk -F, 'FNR>1 && $12!="" {print $12}' "$OUT_DIR/w7900d_rocm724_t1_w64.csv" "$OUT_DIR/w7900d_rocm724_t2_w64.csv" | geomean_stream)"
  printf "  ALL39_W64          : DARM=%sx | Insts=%sx | Cycles(1100)=%sx | Cycles/DARM=%sx\n" \
    "$all_db" "$all_ib" "$all_cb" "$all_cd"
fi
echo "  CSVs saved to: $EXPORT_DIR/w7900d_rocm724_*.csv"
echo "========================================================================"
sync_exports
