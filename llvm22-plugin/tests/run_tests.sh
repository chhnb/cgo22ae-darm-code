#!/usr/bin/env bash
set -euo pipefail
OPT="${1:?usage: $0 <opt> <FileCheck> <libCFMelder.so>}"
FC="${2:?usage: $0 <opt> <FileCheck> <libCFMelder.so>}"
PLUGIN="${3:?usage: $0 <opt> <FileCheck> <libCFMelder.so>}"
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

pass=0
fail=0
for t in "$DIR"/*.ll; do
  name="$(basename "$t")"
  if "$OPT" -load-pass-plugin="$PLUGIN" -passes='cfmelder,verify' \
       -darm-pre-canonicalize=false -darm-cost-mode=cycles -S "$t" 2>"/tmp/test_${name}.err" \
       | "$FC" "$t"; then
    echo "  PASS  $name"
    pass=$((pass + 1))
  else
    echo "  FAIL  $name"
    cat "/tmp/test_${name}.err"
    fail=$((fail + 1))
  fi
done
echo "=== LLVM 22 CFMelder Plugin Tests: $pass passed, $fail failed ==="
[ "$fail" -eq 0 ]
