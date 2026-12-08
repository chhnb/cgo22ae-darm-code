#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build}"
HIGHS_VERSION="${HIGHS_VERSION:-1.10.0}"
HIGHS_URL="${HIGHS_URL:-https://github.com/ERGO-Code/HiGHS/archive/refs/tags/v${HIGHS_VERSION}.tar.gz}"
HIGHS_TARBALL="${HIGHS_TARBALL:-}"
HIGHS_DIR="${HIGHS_DIR:-}"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu)}"
CC_BIN="${CC_BIN:-$(command -v amdclang || command -v clang || command -v gcc)}"
CXX_BIN="${CXX_BIN:-$(command -v amdclang++ || command -v clang++ || command -v g++)}"

if command -v ninja >/dev/null 2>&1; then
  GEN="Ninja"
else
  GEN="Unix Makefiles"
fi

mkdir -p "$BUILD_DIR"
BUILD_DIR="$(cd "$BUILD_DIR" && pwd)"

download_file() {
  local url="$1" dst="$2"
  if command -v curl >/dev/null 2>&1; then
    curl -fL --connect-timeout 10 --max-time 120 "$url" -o "$dst"
  elif command -v wget >/dev/null 2>&1; then
    wget -q --tries=2 --timeout=10 -O "$dst" "$url"
  else
    local tmp_cm="$BUILD_DIR/third_party/dl.cmake"
    cat > "$tmp_cm" <<EOF
file(DOWNLOAD "$url" "$dst" STATUS st TIMEOUT 180)
list(GET st 0 rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "Download failed: \${st}")
endif()
EOF
    cmake -P "$tmp_cm"
    rm -f "$tmp_cm"
  fi
}

find_highs_cmake_dir() {
  local prefix="$1"
  if [ -f "$prefix/cmake/HIGHSConfig.cmake" ]; then
    echo "$prefix/cmake"
    return 0
  fi
  if [ -f "$prefix/lib/libhighs.a" ] || [ -f "$prefix/lib64/libhighs.a" ]; then
    write_static_highs_config "$prefix" "$HIGHS_VERSION"
    echo "$prefix/cmake"
    return 0
  fi
  return 1
}

write_static_highs_config() {
  local prefix="$1" ver="$2"
  local lib_file=""
  for cand in "$prefix/lib/libhighs.a" "$prefix/lib64/libhighs.a"; do
    if [ -f "$cand" ]; then
      lib_file="$cand"
      break
    fi
  done
  [ -n "$lib_file" ] || { echo "ERROR: libhighs.a not found under $prefix" >&2; return 1; }
  mkdir -p "$prefix/cmake"
  cat > "$prefix/cmake/HIGHSConfig.cmake" <<EOF
set(HIGHS_VERSION "${ver}")
find_package(Threads REQUIRED)
if(NOT TARGET highs::highs)
  add_library(highs::highs STATIC IMPORTED)
  set_target_properties(highs::highs PROPERTIES
    IMPORTED_LOCATION "${lib_file}"
    INTERFACE_INCLUDE_DIRECTORIES "${prefix}/include/highs;${prefix}/include"
    INTERFACE_LINK_LIBRARIES "Threads::Threads")
endif()
EOF
}

# Resolve HiGHS 1.10.0:
# 1. Explicit HIGHS_DIR (if provided)
# 2. Already-built static HiGHS in $BUILD_DIR/third_party/highs-install
# 3. Build static HiGHS v1.10.0 from HIGHS_TARBALL or auto-downloaded official GitHub release
HIGHS_PREFIX="$BUILD_DIR/third_party/highs-install"
if [ -z "$HIGHS_DIR" ]; then
  if found="$(find_highs_cmake_dir "$HIGHS_PREFIX")"; then
    HIGHS_DIR="$found"
  else
    mkdir -p "$BUILD_DIR/third_party"
    tb="$HIGHS_TARBALL"
    if [ -z "$tb" ] && [ -f "/home/chh/darm-toolchains/highs-v${HIGHS_VERSION}.tar.gz" ]; then
      tb="/home/chh/darm-toolchains/highs-v${HIGHS_VERSION}.tar.gz"
    fi
    if [ -z "$tb" ] || [ ! -f "$tb" ]; then
      tb="$BUILD_DIR/third_party/highs-v${HIGHS_VERSION}.tar.gz"
      if [ ! -s "$tb" ]; then
        echo "=== Downloading HiGHS v${HIGHS_VERSION} from $HIGHS_URL ==="
        if ! download_file "$HIGHS_URL" "$tb"; then
          rm -f "$tb"
          if [ -d "/home/chh/darm-toolchains/highs-${HIGHS_VERSION}/cmake" ]; then
            echo "  Download unavailable; falling back to local /home/chh/darm-toolchains/highs-${HIGHS_VERSION}/cmake"
            HIGHS_DIR="/home/chh/darm-toolchains/highs-${HIGHS_VERSION}/cmake"
          else
            echo "ERROR: Failed to download HiGHS v${HIGHS_VERSION}. Set HIGHS_TARBALL=<path> or HIGHS_DIR=<cmake_dir>." >&2
            exit 1
          fi
        fi
      fi
    fi

    if [ -z "$HIGHS_DIR" ]; then
      echo "=== Building static HiGHS v${HIGHS_VERSION} in $BUILD_DIR/third_party/highs-build ==="
      rm -rf "$BUILD_DIR/third_party/highs-src" "$BUILD_DIR/third_party/highs-build"
      mkdir -p "$BUILD_DIR/third_party/highs-src"
      tar -xzf "$tb" -C "$BUILD_DIR/third_party/highs-src" --strip-components=1
      cmake -G "$GEN" \
        -S "$BUILD_DIR/third_party/highs-src" \
        -B "$BUILD_DIR/third_party/highs-build" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER="$CC_BIN" \
        -DCMAKE_CXX_COMPILER="$CXX_BIN" \
        -DCMAKE_INSTALL_PREFIX="$HIGHS_PREFIX" \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DBUILD_SHARED_LIBS=OFF \
        -DBUILD_TESTING=OFF \
        -DFORTRAN=OFF \
        -DCSHARP=OFF \
        -DPYTHON_BUILD_SETUP=OFF \
        -DZLIB=OFF
      cmake --build "$BUILD_DIR/third_party/highs-build" -j "$JOBS"
      cmake --install "$BUILD_DIR/third_party/highs-build"
      write_static_highs_config "$HIGHS_PREFIX" "$HIGHS_VERSION"
      HIGHS_DIR="$HIGHS_PREFIX/cmake"
    fi
  fi
fi

echo "=== Configuring LLVM opt + FileCheck (DARM_WITH_HIGHS=ON) ==="
echo "  REPO_ROOT : $REPO_ROOT"
echo "  BUILD_DIR : $BUILD_DIR"
echo "  GENERATOR : $GEN"
echo "  HIGHS_DIR : $HIGHS_DIR"
echo "  CC / CXX  : $CC_BIN / $CXX_BIN"
echo "  JOBS      : $JOBS"

cmake -G "$GEN" -S "$REPO_ROOT/llvm" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$CC_BIN" \
  -DCMAKE_CXX_COMPILER="$CXX_BIN" \
  -DCMAKE_CXX_FLAGS="-include cstdint" \
  -DLLVM_TARGETS_TO_BUILD="AMDGPU;X86" \
  -DDARM_WITH_HIGHS=ON \
  -DHIGHS_DIR="$HIGHS_DIR" \
  -Dhighs_DIR="$HIGHS_DIR"

echo "=== Building opt and FileCheck ==="
cmake --build "$BUILD_DIR" -j "$JOBS" --target opt FileCheck

echo "=== Running CFMelder FileCheck regression tests ==="
if [ -d "/home/chh/darm-toolchains/highs-${HIGHS_VERSION}/usr/lib/x86_64-linux-gnu" ]; then
  export LD_LIBRARY_PATH="/home/chh/darm-toolchains/highs-${HIGHS_VERSION}/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
fi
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
