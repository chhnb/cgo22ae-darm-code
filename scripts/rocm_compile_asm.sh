#!/usr/bin/env bash
# Shared ROCm 6.3.4 production AMDGPU lowering pipeline used by both
# BaselineOccupancy.cpp and test_b2b/eval_kernel.py:
#   ROCm llvm-link (device-libs, -only-needed) -> ROCm opt -O3 -> ROCm llc -O3 [-mattr=-xnack]
#
# Usage:
#   rocm_compile_asm.sh <in.ll> <out.s> [--mcpu gfx906] [--o3-out <o3.ll>] [--obj-out <out.o>] [--hsaco-out <out.hsaco>]
#
# Environment overrides:
#   ROCM_PATH                      ROCm installation root (default: /opt/rocm)
#   ROCM_LLVM_BIN                  Directory containing ROCm llvm-link, opt, llc, ld.lld
#   ROCM_BITCODE_DIR               Directory containing AMDGPU device-libs (*.bc)
#   DARM_ROCM_EXPECTED_LLVM_VERSION
#                                  Expected substring in `llc --version` (default: "AMD LLVM version 18.0.0git";
#                                  set to "*" to accept any version)
set -euo pipefail

if [ $# -lt 2 ]; then
  echo "Usage: $0 <in.ll> <out.s> [--mcpu <cpu>] [--o3-out <o3.ll>] [--obj-out <out.o>] [--hsaco-out <out.hsaco>]" >&2
  exit 2
fi

IN_LL="$1"
OUT_S="$2"
shift 2

MCPU="gfx906"
O3_OUT=""
OBJ_OUT=""
HSACO_OUT=""

while [ $# -gt 0 ]; do
  case "$1" in
    --mcpu) MCPU="$2"; shift 2 ;;
    --o3-out) O3_OUT="$2"; shift 2 ;;
    --obj-out) OBJ_OUT="$2"; shift 2 ;;
    --hsaco-out) HSACO_OUT="$2"; shift 2 ;;
    *) echo "Unknown arg: $1" >&2; exit 2 ;;
  esac
done

# Detect local ROCm LLVM toolchain (no remote/SSH fallback).
ROCM_ROOT="${ROCM_PATH:-/opt/rocm}"
ROCM_LLVM_BIN="${ROCM_LLVM_BIN:-}"
if [ -z "$ROCM_LLVM_BIN" ]; then
  for cand in "$ROCM_ROOT/llvm/bin" "$ROCM_ROOT/lib/llvm/bin" "/opt/rocm/llvm/bin" "/opt/rocm/lib/llvm/bin"; do
    if [ -x "$cand/llc" ] && [ -x "$cand/opt" ] && [ -x "$cand/llvm-link" ]; then
      ROCM_LLVM_BIN="$cand"
      break
    fi
  done
fi

if [ -z "$ROCM_LLVM_BIN" ] || [ ! -x "$ROCM_LLVM_BIN/llc" ] || [ ! -x "$ROCM_LLVM_BIN/opt" ] || [ ! -x "$ROCM_LLVM_BIN/llvm-link" ]; then
  echo "rocm_compile_asm.sh: ROCm LLVM toolchain (llvm-link, opt, llc) not found. Set ROCM_PATH or ROCM_LLVM_BIN." >&2
  exit 1
fi

# Verify ROCm llc version matches expected ROCm 6.3.4 LLVM unless overridden.
EXPECTED_VER="${DARM_ROCM_EXPECTED_LLVM_VERSION:-AMD LLVM version 18.0.0git}"
LLC_VER_LINE=$("$ROCM_LLVM_BIN/llc" --version | awk 'NF { gsub(/^[ \t]+|[ \t]+$/, ""); print; exit }')
if [ "$EXPECTED_VER" != "*" ] && [[ "$LLC_VER_LINE" != *"$EXPECTED_VER"* ]]; then
  echo "rocm_compile_asm.sh: unexpected llc version '$LLC_VER_LINE' (expected '$EXPECTED_VER'; override with DARM_ROCM_EXPECTED_LLVM_VERSION)" >&2
  exit 1
fi
echo "ROCM_LLC_VERSION=$LLC_VER_LINE" >&2

BC_DIR="${ROCM_BITCODE_DIR:-$ROCM_ROOT/amdgcn/bitcode}"
if [ ! -d "$BC_DIR" ]; then
  BC_DIR="/opt/rocm/amdgcn/bitcode"
fi
if [ ! -d "$BC_DIR" ]; then
  echo "rocm_compile_asm.sh: ROCm device-libs bitcode directory not found (checked '$ROCM_ROOT/amdgcn/bitcode'). Set ROCM_PATH or ROCM_BITCODE_DIR." >&2
  exit 1
fi

# Strict check: if input IR references __ocml_* or __ockl_*, corresponding .bc MUST exist.
if grep -qE '@__ocml_' "$IN_LL" && [ ! -f "$BC_DIR/ocml.bc" ]; then
  echo "rocm_compile_asm.sh: input IR references @__ocml_* but '$BC_DIR/ocml.bc' is missing" >&2
  exit 1
fi
if grep -qE '@__ockl_' "$IN_LL" && [ ! -f "$BC_DIR/ockl.bc" ]; then
  echo "rocm_compile_asm.sh: input IR references @__ockl_* but '$BC_DIR/ockl.bc' is missing" >&2
  exit 1
fi

TMPD=$(mktemp -d "${TMPDIR:-/tmp}/darm_rocm_XXXXXX")
trap 'rm -rf "$TMPD"' EXIT

LINKED_BC="$TMPD/linked.bc"
O3_LL="${O3_OUT:-$TMPD/o3.ll}"

ISA_VER="${MCPU#gfx}"
LINK_ARGS=("$IN_LL")
for lib in \
  ocml.bc \
  ockl.bc \
  oclc_daz_opt_off.bc \
  oclc_correctly_rounded_sqrt_on.bc \
  oclc_finite_only_off.bc \
  oclc_unsafe_math_off.bc \
  oclc_wavefrontsize64_on.bc \
  "oclc_isa_version_${ISA_VER}.bc"; do
  if [ -f "$BC_DIR/$lib" ]; then
    LINK_ARGS+=("-only-needed" "$BC_DIR/$lib")
  elif grep -qE '@__oc(ml|kl)_' "$IN_LL"; then
    echo "rocm_compile_asm.sh: required ROCm device-lib '$BC_DIR/$lib' is missing for @__ocml_*/@__ockl_* resolution" >&2
    exit 1
  fi
done

"$ROCM_LLVM_BIN/llvm-link" "${LINK_ARGS[@]}" -o "$LINKED_BC"
"$ROCM_LLVM_BIN/opt" -O3 -mtriple=amdgcn-amd-amdhsa "-mcpu=$MCPU" "$LINKED_BC" -S -o "$O3_LL"

LLC_FLAGS=("-O3" "-mtriple=amdgcn-amd-amdhsa" "-mcpu=$MCPU")
case "$MCPU" in
  gfx9*) LLC_FLAGS+=("-mattr=-xnack") ;;
esac

"$ROCM_LLVM_BIN/llc" "${LLC_FLAGS[@]}" "$O3_LL" -filetype=asm -o "$OUT_S"

if [ -n "$OBJ_OUT" ] || [ -n "$HSACO_OUT" ]; then
  OBJ_FILE="${OBJ_OUT:-$TMPD/out.o}"
  "$ROCM_LLVM_BIN/llc" "${LLC_FLAGS[@]}" "$O3_LL" -filetype=obj -o "$OBJ_FILE"
  if [ -n "$HSACO_OUT" ]; then
    "$ROCM_LLVM_BIN/ld.lld" -shared "$OBJ_FILE" -o "$HSACO_OUT"
  fi
fi
