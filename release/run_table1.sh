#!/usr/bin/env bash
# Table 1: Pure-Bash reproduction of all 26 CGO'22 DARM Artifact benchmarks (Base vs DARM vs Ours).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
# shellcheck source=lib_common.sh
source "$SCRIPT_DIR/lib_common.sh"

OURS_OPT="$REPO_ROOT/build/bin/opt"
ROCM63="${ROCM63:-/opt/rocm-6.3.4}"
ROCM42="${ROCM42:-/home/chh/darm-toolchains/rocm-4.2.0}"
DARM_OPT="${DARM_OPT:-}"
OUT_DIR="$REPO_ROOT/release_out/table1"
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

INPUT_DIR="$SCRIPT_DIR/inputs"
BENCH_REPO="$SCRIPT_DIR/benchmarks/cgo22"
ROCM42_BIN="$ROCM42/llvm/bin"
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
D2H_DIFF="$OUT_DIR/d2h_diff"
gcc -O2 "$SCRIPT_DIR/d2h_diff.c" -lm -o "$D2H_DIFF"
VERIFY_SO="$OUT_DIR/libverify_d2h.so"
gcc -O2 -shared -fPIC "$SCRIPT_DIR/verify_d2h.c" -ldl -o "$VERIFY_SO"

# 26 CGO'22 benchmark configurations: NAME|BS|SRC|LEVEL|ARGS|EXTRA_HOST_FLAGS|EXTRA_LINK_LIBS
CASES=(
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

matches_filter() {
  local name="$1" bs="$2"
  [ -z "$FILTER" ] && return 0
  local IFS=','
  for tok in $FILTER; do
    [ "$tok" = "${name}-bs${bs}" ] || [ "$tok" = "$name" ] && return 0
  done
  return 1
}

source_dir_for() {
  local name="$1"
  if [ "$name" = "GPU_EX" ]; then
    echo "$BENCH_REPO/customization/gpu_example"
  else
    echo "$BENCH_REPO/benchmarks/$name"
  fi
}

build_case_role() {
  local name="$1" bs="$2" src="$3" lvl="$4" xhost="$5" xlibs="$6" role="$7"
  local cfg="${name,,}_bs${bs}"
  local canonical="$INPUT_DIR/${cfg}.ll"
  local sdir
  sdir="$(source_dir_for "$name")"
  local tdir="$OUT_DIR/${name}-bs${bs}/$role"
  mkdir -p "$tdir"
  [ -f "$tdir/build.ok" ] && return 0

  local after_ll="$tdir/after.ll"
  local lower_ll="$tdir/lower.ll"
  local dev_o="$tdir/device.o"
  local co="$tdir/device.hsaco"

  # 1. Run opt pass
  local opt_flags=()
  if [[ "$cfg" == ms_* ]]; then
    opt_flags+=(-gvn -mem2reg)
  fi
  if [ "$role" = "DARM" ]; then
    opt_flags+=(-cfmelder -stats)
    [ "$cfg" != "gpu_ex_bs32" ] && opt_flags+=(--cf-merging-similarity-threshold=0.2)
  elif [ "$role" = "Ours" ]; then
    opt_flags+=(-cfmelder -darm-pre-canonicalize=false)
  fi
  if [[ "$cfg" == ms_* ]]; then
    [ "$role" != "Base" ] && opt_flags+=(-run-cfmelding-on-function=mergesort)
    opt_flags+=(-simplifycfg)
  fi

  local opt_bin="$DARM_OPT"
  [ "$role" = "Ours" ] && opt_bin="$OURS_OPT"
  if [ "$role" = "Base" ] && [ "${#opt_flags[@]}" -eq 0 ]; then
    cp "$canonical" "$after_ll"
  else
    timeout 900 "$opt_bin" "${opt_flags[@]}" -verify -S "$canonical" -o "$after_ll" >"$tdir/opt.log" 2>&1
  fi

  # 2. Lower via ROCm 4.2 direct llc + ld.lld
  restore_g1_for_rocm63 "$after_ll" "$lower_ll"
  local llc_extra=()
  [[ "$cfg" == ms_* ]] && llc_extra+=(-amdgpu-function-calls=0)
  "$ROCM42_BIN/llc" "$lvl" -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906 "${llc_extra[@]}" \
    -filetype=obj "$lower_ll" -o "$dev_o" >"$tdir/llc.log" 2>&1
  "$ROCM42_BIN/ld.lld" -flavor gnu --no-undefined -shared \
    -o "$co" "$dev_o" >"$tdir/lld.log" 2>&1

  # 3. Bundle & link host binary via ROCm 6.3.4
  local block_flag=""
  [ "$name" != "GPU_EX" ] && block_flag="-DBLOCK_SIZE=$bs"
  local extra_objs=""
  if [ "$name" = "LUD" ]; then
    gcc -O2 -I"$sdir/common" -c "$sdir/common/common.c" -o "$tdir/common.o"
    "$ROCM63/llvm/bin/clang++" -I"$ROCM63/include" -I"$sdir" -I"$sdir/common" -D__HIP_PLATFORM_AMD__ \
      "$lvl" "$block_flag" -c "$sdir/lud.hip.cpp" -o "$tdir/lud_host.o" >"$tdir/lud_host.log" 2>&1
    extra_objs="$tdir/common.o $tdir/lud_host.o"
  fi

  (
    cd "$sdir"
    bundle_and_link_hip "$ROCM63" "$co" "$sdir/$src" "$sdir" "$tdir" "run" \
      "$lvl" "$block_flag $xhost" "$extra_objs" "$xlibs"
  )
  sha256sum "$canonical" | awk '{print $1}' > "$tdir/input.sha256"
  touch "$tdir/build.ok"
  echo "[T1 BUILD] ${name}-bs${bs} $role PASS"
}

compare_d2h_pair() {
  local name="$1" ref_dir="$2" cand_dir="$3"
  local refs=("$ref_dir"/oracle.d2h_*.bin)
  local cands=("$cand_dir"/oracle.d2h_*.bin)
  [ -f "${refs[0]}" ] || return 1
  [ "${#refs[@]}" -eq "${#cands[@]}" ] || return 1
  local i
  for ((i = 0; i < ${#refs[@]}; i++)); do
    if cmp -s "${refs[$i]}" "${cands[$i]}"; then
      continue
    fi
    if [ "$name" = "DCT" ] || [ "$name" = "LUD" ] || [ "$name" = "SRAD" ]; then
      "$D2H_DIFF" "${refs[$i]}" "${cands[$i]}" || return 1
    else
      return 1
    fi
  done
  return 0
}

run_one_sample() {
  local name="$1" bs="$2" args_str="$3" role="$4" label="$5" verify="$6"
  local sdir
  sdir="$(source_dir_for "$name")"
  local tdir="$OUT_DIR/${name}-bs${bs}/$role"
  local log="$tdir/${label}.log"

  local preload_env=()
  if [ "$verify" = "1" ] && [ "$name" != "NQU" ] && [ -f "$VERIFY_SO" ]; then
    rm -f "$tdir"/oracle.d2h_*.bin
    preload_env=(LD_PRELOAD="$VERIFY_SO" DARM_VERIFY_PREFIX="$tdir/oracle")
  fi

  # shellcheck disable=SC2086
  if ! (cd "$sdir" && env "${preload_env[@]}" timeout 240 "$tdir/exe_run" $args_str >"$log" 2>&1); then
    echo "ERR"
    return 0
  fi
  if grep -qiE '\b(FAIL|FAILED|MISMATCH|INCORRECT)\b|HIP error|illegal memory access' "$log"; then
    echo "ERR"
    return 0
  fi
  if [ "$name" = "NQU" ] && ! grep -qE 'GPU:\s*15 queen\s*=\s*2279184\b' "$log"; then
    echo "ERR"
    return 0
  fi
  awk '/execution time[[:space:]]*=[[:space:]]*[0-9.]+/ {
         sub(/.*execution time[[:space:]]*=[[:space:]]*/, "");
         match($0, /^[0-9.]+/);
         if (RLENGTH > 0) val = substr($0, RSTART, RLENGTH);
       }
       END { if (val != "" && val + 0 > 0) print val; else print "ERR"; }' "$log"
}

SELECTED=()
for entry in "${CASES[@]}"; do
  IFS='|' read -r name bs src lvl args_str xhost xlibs <<< "$entry"
  matches_filter "$name" "$bs" && SELECTED+=("$entry")
done
[ "${#SELECTED[@]}" -gt 0 ] || { echo "No Table 1 cases matched filter: $FILTER" >&2; exit 1; }

echo "=== Table 1: Building ${#SELECTED[@]} configs x 3 roles ==="
for entry in "${SELECTED[@]}"; do
  IFS='|' read -r name bs src lvl args_str xhost xlibs <<< "$entry"
  for role in Base DARM Ours; do
    build_case_role "$name" "$bs" "$src" "$lvl" "$xhost" "$xlibs" "$role"
  done
done

[ "$BUILD_ONLY" -eq 1 ] && exit 0

CSV="$OUT_DIR/table1_cgo22.csv"
echo "benchmark,block_size,shared_ir_sha256,Base_ms,DARM_ms,Ours_ms,DARM_vs_Base,Ours_vs_Base,Ours_vs_DARM,status" > "$CSV"

echo "=== Table 1: Measuring ${#SELECTED[@]} configs ($ROUNDS interleaved rounds) under $LOCK_FILE ==="
exec 9>"$LOCK_FILE"
flock -x 9

for entry in "${SELECTED[@]}"; do
  IFS='|' read -r name bs src lvl args_str xhost xlibs <<< "$entry"
  pdir="$OUT_DIR/${name}-bs${bs}"

  # Verify shared input IR SHA-256 identity
  sha_b="$(cat "$pdir/Base/input.sha256")"
  sha_d="$(cat "$pdir/DARM/input.sha256")"
  sha_o="$(cat "$pdir/Ours/input.sha256")"
  if [ "$sha_b" != "$sha_d" ] || [ "$sha_b" != "$sha_o" ]; then
    echo "ERROR: Shared IR SHA mismatch on ${name}-bs${bs}" >&2
    exit 1
  fi

  # Oracle correctness check
  status="PASS"
  for role in Base DARM Ours; do
    v="$(run_one_sample "$name" "$bs" "$args_str" "$role" "oracle" 1)"
    [ "$v" != "ERR" ] || status="ORACLE_FAIL"
  done
  if [ "$status" = "PASS" ] && [ "$name" != "NQU" ] && [ -f "$VERIFY_SO" ]; then
    compare_d2h_pair "$name" "$pdir/Base" "$pdir/DARM" || status="D2H_MISMATCH_DARM"
    compare_d2h_pair "$name" "$pdir/Base" "$pdir/Ours" || status="D2H_MISMATCH_OURS"
  fi

  # Interleaved timing rounds
  roles=(Base DARM Ours)
  : > "$pdir/Base.times"
  : > "$pdir/DARM.times"
  : > "$pdir/Ours.times"
  for ((rd = 0; rd < ROUNDS; rd++)); do
    for ((k = 0; k < 3; k++)); do
      r="${roles[$(( (rd + k) % 3 ))]}"
      t="$(run_one_sample "$name" "$bs" "$args_str" "$r" "r${rd}" 0)"
      [ "$t" != "ERR" ] && echo "$t" >> "$pdir/$r.times" || status="RUN_ERR"
    done
  done

  mb="$(median_stream < "$pdir/Base.times")"
  md="$(median_stream < "$pdir/DARM.times")"
  mo="$(median_stream < "$pdir/Ours.times")"
  db="$(ratio_val "$mb" "$md")"
  ob="$(ratio_val "$mb" "$mo")"
  od="$(ratio_val "$md" "$mo")"
  echo "$name,$bs,$sha_b,$mb,$md,$mo,$db,$ob,$od,$status" >> "$CSV"
  printf "[T1 GPU] %-9s Base=%9.4fms DARM=%9.4fms (%sx) Ours=%9.4fms (%sx Base, %sx DARM) [%s]\n" \
    "${name}-bs${bs}" "$mb" "$md" "$db" "$mo" "$ob" "$od" "$status"
done

flock -u 9

all_db="$(awk -F, 'NR>1 && $7!="" {print $7}' "$CSV" | geomean_stream)"
all_ob="$(awk -F, 'NR>1 && $8!="" {print $8}' "$CSV" | geomean_stream)"
all_od="$(awk -F, 'NR>1 && $9!="" {print $9}' "$CSV" | geomean_stream)"
f7_db="$(awk -F, 'NR>1 && $1!="SRAD" && $1!="GPU_EX" && $7!="" {print $7}' "$CSV" | geomean_stream)"
f7_ob="$(awk -F, 'NR>1 && $1!="SRAD" && $1!="GPU_EX" && $8!="" {print $8}' "$CSV" | geomean_stream)"
f7_od="$(awk -F, 'NR>1 && $1!="SRAD" && $1!="GPU_EX" && $9!="" {print $9}' "$CSV" | geomean_stream)"

echo "=== Table 1 Geomean (All)   : DARM/Base=${all_db}x  Ours/Base=${all_ob}x  Ours/DARM=${all_od}x ==="
echo "=== Table 1 Geomean (Fig.7) : DARM/Base=${f7_db}x  Ours/Base=${f7_ob}x  Ours/DARM=${f7_od}x ==="
echo "CSV: $CSV"
