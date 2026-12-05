#!/usr/bin/env sh
# Compatibility wrapper. Prefer `make debug` for the complete build workflow.
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$SCRIPT_DIR/origin.py" debug "$@"
