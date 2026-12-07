#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build}"
HIGHS_DIR="${HIGHS_DIR:-/home/chh/cgo22ae-darm-v7/tools/cmake}"
PROVENANCE_LIB="${PROVENANCE_LIB:-/home/chh/v7-results/2026-12-06-darm-artifact-baseline/provenance}"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu)}"
CC_BIN="${CC_BIN:-$(command -v amdclang || command -v clang)}"
CXX_BIN="${CXX_BIN:-$(command -v amdclang++ || command -v clang++)}"

echo "=== Configuring LLVM opt + FileCheck (DARM_WITH_HIGHS=ON) ==="
echo "  REPO_ROOT : $REPO_ROOT"
echo "  BUILD_DIR : $BUILD_DIR"
echo "  HIGHS_DIR : $HIGHS_DIR"
echo "  CC / CXX  : $CC_BIN / $CXX_BIN"
echo "  JOBS      : $JOBS"

mkdir -p "$BUILD_DIR"
cmake -G Ninja -S "$REPO_ROOT/llvm" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$CC_BIN" \
  -DCMAKE_CXX_COMPILER="$CXX_BIN" \
  -DLLVM_TARGETS_TO_BUILD="AMDGPU;X86" \
  -DDARM_WITH_HIGHS=ON \
  -DHIGHS_DIR="$HIGHS_DIR"

echo "=== Building opt and FileCheck ==="
ninja -C "$BUILD_DIR" -j "$JOBS" opt FileCheck

echo "=== Running CFMelder FileCheck regression tests ==="
export LD_LIBRARY_PATH="$PROVENANCE_LIB:${LD_LIBRARY_PATH:-}"
OPT_BIN="$BUILD_DIR/bin/opt"
FC_BIN="$BUILD_DIR/bin/FileCheck"

pass=0
fail=0
for t in "$REPO_ROOT"/test_b2b/*.ll; do
  [ -f "$t" ] || continue
  run_line=$(grep -m1 '^; RUN:' "$t" || true)
  [ -n "$run_line" ] || continue
  cmd="${run_line#; RUN: }"
  cmd="${cmd//%s/$t}"
  cmd="${cmd//opt/$OPT_BIN}"
  cmd="${cmd//FileCheck/$FC_BIN}"
  if bash -o pipefail -c "$cmd" >/dev/null 2>&1; then
    pass=$((pass + 1))
  else
    echo "  FAIL: $(basename "$t")"
    fail=$((fail + 1))
  fi
done

echo "=== FileCheck summary: $pass passed, $fail failed ==="
[ "$fail" -eq 0 ]
echo "=== Build ready: $OPT_BIN ==="
