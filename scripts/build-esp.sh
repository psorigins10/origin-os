#!/usr/bin/env sh
# Compatibility wrapper for the CMake ESP-image helper.
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$SCRIPT_DIR/origin.py" esp "$@"
