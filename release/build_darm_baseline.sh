#!/usr/bin/env bash
# Build the original CGO'22 DARM baseline `opt` directly from this repository's git history
# (commit e9bc05403 / tag archive/darm-cgo22-original) without duplicating source files.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

BASELINE_REF="${BASELINE_REF:-e9bc05403}"
OUT_BIN="${OUT_BIN:-$REPO_ROOT/build/bin/darm-opt}"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu)}"
CC_BIN="${CC_BIN:-$(command -v amdclang || command -v clang || command -v gcc)}"
CXX_BIN="${CXX_BIN:-$(command -v amdclang++ || command -v clang++ || command -v g++)}"

if command -v ninja >/dev/null 2>&1; then
  GEN="Ninja"
else
  GEN="Unix Makefiles"
fi

if ! git -C "$REPO_ROOT" cat-file -e "${BASELINE_REF}^{commit}" 2>/dev/null; then
  echo "ERROR: Baseline commit $BASELINE_REF not found in git history of $REPO_ROOT." >&2
  echo "       Ensure full git history is cloned (not --depth 1), or pass --darm-opt <path>." >&2
  exit 1
fi

TMP_DIR="$(mktemp -d)"
WT_DIR="$TMP_DIR/src"
BLD_DIR="$TMP_DIR/build"
cleanup() {
  git -C "$REPO_ROOT" worktree remove --force "$WT_DIR" >/dev/null 2>&1 || true
  rm -rf "$TMP_DIR"
}
trap cleanup EXIT

echo "=== Checking out original CGO'22 DARM baseline ($BASELINE_REF) ==="
git -C "$REPO_ROOT" worktree add --detach "$WT_DIR" "$BASELINE_REF"

echo "=== Configuring & building original DARM opt ==="
cmake -G "$GEN" -S "$WT_DIR/llvm" -B "$BLD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$CC_BIN" \
  -DCMAKE_CXX_COMPILER="$CXX_BIN" \
  -DCMAKE_CXX_FLAGS="-include cstdint" \
  -DLLVM_TARGETS_TO_BUILD="AMDGPU;X86"

cmake --build "$BLD_DIR" -j "$JOBS" --target opt

mkdir -p "$(dirname "$OUT_BIN")"
cp "$BLD_DIR/bin/opt" "$OUT_BIN"
chmod +x "$OUT_BIN"
echo "=== Original DARM baseline ready: $OUT_BIN ==="
