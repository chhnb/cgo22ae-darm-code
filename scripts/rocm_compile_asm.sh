#!/usr/bin/env bash
# Shared ROCm 6.3.4 production AMDGPU lowering pipeline used by both
# BaselineOccupancy.cpp and test_b2b/eval_kernel.py:
#   ROCm llvm-link (device-libs, -only-needed) -> ROCm opt -O3 -> ROCm llc -O3 [-mattr=-xnack]
#
# Usage:
#   rocm_compile_asm.sh <in.ll> <out.s> [--mcpu gfx906] [--o3-out <o3.ll>] [--obj-out <out.o>] [--hsaco-out <out.hsaco>]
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

# Detect local ROCm LLVM toolchain.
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

if [ -n "$ROCM_LLVM_BIN" ] && [ -x "$ROCM_LLVM_BIN/llc" ]; then
  BC_DIR="${ROCM_BITCODE_DIR:-$ROCM_ROOT/amdgcn/bitcode}"
  if [ ! -d "$BC_DIR" ]; then
    BC_DIR="/opt/rocm/amdgcn/bitcode"
  fi
  if [ ! -d "$BC_DIR" ]; then
    echo "rocm_compile_asm.sh: ROCm bitcode dir not found at $BC_DIR" >&2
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
  exit 0
fi

# Fallback when running on a host without local ROCm (e.g. macOS dev machine):
# execute the exact same ROCm 6.3.4 pipeline on DARM_ROCM_SSH_HOST (default: z390).
SSH_HOST="${DARM_ROCM_SSH_HOST:-z390}"
if [ -n "$O3_OUT" ] || [ -n "$OBJ_OUT" ] || [ -n "$HSACO_OUT" ]; then
  echo "rocm_compile_asm.sh: remote SSH mode only supports .ll -> .s" >&2
  exit 1
fi
SSH_CTL="/tmp/darm_rocm_ssh_%r@%h:%p"
# Run the exact same script remotely on SSH_HOST (reads IR from stdin, writes .s to stdout).
REMOTE_CMD="set -euo pipefail; TMPD=\$(mktemp -d \"\${TMPDIR:-/tmp}/darm_rocm_rem_XXXXXX\"); trap 'rm -rf \"\$TMPD\"' EXIT; cat > \"\$TMPD/in.ll\"; /home/chh/cgo22ae-darm-code/scripts/rocm_compile_asm.sh \"\$TMPD/in.ll\" \"\$TMPD/out.s\" --mcpu '$MCPU'; cat \"\$TMPD/out.s\""
ssh -o BatchMode=yes -o ControlMaster=auto -o "ControlPath=$SSH_CTL" -o ControlPersist=300 "$SSH_HOST" "$REMOTE_CMD" < "$IN_LL" > "$OUT_S"
