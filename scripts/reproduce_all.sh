#!/usr/bin/env bash
# One-click reproduction wrapper (modeled after CGO'22 DARM AE scripts).
# Examples:
#   ./scripts/reproduce_all.sh                 # Run unit + oss + detected external suites
#   ./scripts/reproduce_all.sh --suite oss     # Run 7 self-contained open-source scientific GPU kernels
#   ./scripts/reproduce_all.sh --suite hydro_cal
#   ./scripts/reproduce_all.sh --suite fig7
#   ./scripts/reproduce_all.sh --suite unit
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec python3 "${SCRIPT_DIR}/reproduce_all.py" "$@"
