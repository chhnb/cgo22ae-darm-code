#!/usr/bin/env bash
# One-command reproduction entry point for the DARM-DDG v4.3 paper.
#
# Examples:
#   ./scripts/reproduce_paper.sh --list-versions
#   ./scripts/reproduce_paper.sh --all --ir-dir /path/to/dev32_base_ir --out-dir /tmp/repro
#   ./scripts/reproduce_paper.sh --unit --check-determinism
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
exec python3 "$ROOT/scripts/reproduce_paper.py" "$@"
