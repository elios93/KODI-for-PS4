#!/usr/bin/env bash
# Thin wrapper for runtime-conformance.py; kept as .sh so the plan and
# collect-diag workflows have a stable entry point.
set -euo pipefail
exec python3 "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/runtime-conformance.py" "$@"
