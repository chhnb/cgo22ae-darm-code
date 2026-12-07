#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build}"
HIGHS_DIR="${HIGHS_DIR:-/home/chh/v7-results/highs-1.10.0/cmake}"
PROVENANCE_LIB="${PROVENANCE_LIB:-/home/chh/v7-results/2026-12-06-darm-artifact-baseline/provenance}"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu)}"
CC_BIN="${CC_BIN:-$(command -v amdclang || command -v clang)}"
CXX_BIN="${CXX_BIN:-$(command -v amdclang++ || command -v clang++)}"

if command -v ninja >/dev/null 2>&1; then
  GEN="Ninja"
else
  GEN="Unix Makefiles"
fi

echo "=== Configuring LLVM opt + FileCheck (DARM_WITH_HIGHS=ON) ==="
echo "  REPO_ROOT : $REPO_ROOT"
echo "  BUILD_DIR : $BUILD_DIR"
echo "  GENERATOR : $GEN"
echo "  HIGHS_DIR : $HIGHS_DIR"
echo "  CC / CXX  : $CC_BIN / $CXX_BIN"
echo "  JOBS      : $JOBS"

mkdir -p "$BUILD_DIR"
cmake -G "$GEN" -S "$REPO_ROOT/llvm" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$CC_BIN" \
  -DCMAKE_CXX_COMPILER="$CXX_BIN" \
  -DCMAKE_CXX_FLAGS="-include cstdint" \
  -DLLVM_TARGETS_TO_BUILD="AMDGPU;X86" \
  -DDARM_WITH_HIGHS=ON \
  -DHIGHS_DIR="$HIGHS_DIR"

echo "=== Building opt and FileCheck ==="
cmake --build "$BUILD_DIR" -j "$JOBS" --target opt FileCheck

echo "=== Running CFMelder FileCheck regression tests ==="
export LD_LIBRARY_PATH="$PROVENANCE_LIB:${LD_LIBRARY_PATH:-}"
OPT_BIN="$BUILD_DIR/bin/opt"
FC_BIN="$BUILD_DIR/bin/FileCheck"

pass=0
xfail=0
fail=0
TMP_LOG_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_LOG_DIR"' EXIT

for t in "$REPO_ROOT"/test_b2b/*.ll; do
  [ -f "$t" ] || continue
  name="$(basename "$t")"
  extra_flags=()
  if [ "$name" = "non_gfx906_cycles_guard.ll" ]; then
    extra_flags+=(-darm-cost-mode=insts)
  fi
  out_ll="$TMP_LOG_DIR/$name.out.ll"
  err_log="$TMP_LOG_DIR/$name.err.log"
  if ! "$OPT_BIN" -cfmelder -verify -S -darm-audit-gain -darm-greedy-verify-cache "${extra_flags[@]}" "$t" >"$out_ll" 2>"$err_log"; then
    echo "  ERROR (opt failed): $name"
    fail=$((fail + 1))
    continue
  fi
  is_xfail=0
  grep -q '^; XFAIL: \*' "$t" && is_xfail=1
  if "$FC_BIN" "$t" <"$out_ll" >/dev/null 2>&1; then
    if grep -q '^; CHECK-AUDIT:' "$t"; then
      if "$FC_BIN" --check-prefix=CHECK-AUDIT "$t" <"$err_log" >/dev/null 2>&1; then
        pass=$((pass + 1))
      elif [ "$is_xfail" -eq 1 ]; then
        xfail=$((xfail + 1))
      else
        echo "  FAIL (CHECK-AUDIT): $name"
        fail=$((fail + 1))
      fi
    else
      pass=$((pass + 1))
    fi
  elif [ "$is_xfail" -eq 1 ]; then
    xfail=$((xfail + 1))
  else
    echo "  FAIL: $name"
    fail=$((fail + 1))
  fi
done

echo "=== FileCheck summary: $pass passed, $xfail xfail, $fail failed ==="
[ "$fail" -eq 0 ]
echo "=== Build ready: $OPT_BIN ==="
