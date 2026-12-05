#!/usr/bin/env sh
# Compatibility wrapper. Build with CMake first, then use `cmake --build build --target debug`.
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$SCRIPT_DIR/origin.py" debug "$@"
