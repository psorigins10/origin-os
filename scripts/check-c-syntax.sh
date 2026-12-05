#!/usr/bin/env sh
# Compatibility wrapper. The checker itself is cross-platform Python.
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$SCRIPT_DIR/check-c-syntax.py" "$@"
