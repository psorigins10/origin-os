#!/usr/bin/env sh
# Compatibility wrapper. The implementation is platform-independent Python.
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$SCRIPT_DIR/origin.py" esp "$@"
