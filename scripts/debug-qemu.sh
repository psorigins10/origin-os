#!/usr/bin/env sh
#
# ORIXIN OS
# x86-64 Operating System
#
# Copyright (c) 2026 ORIXIN OS Contributors
#
# Author:     Parav Sharma (PSOrixins)
# Contact:    psorixins@gmail.com
#
# Licensed under the Apache License, Version 2.0.
# See the LICENSE file in the project root for details.
#
# SPDX-License-Identifier: Apache-2.0
#

# Compatibility wrapper for the ORIXIN OS debug helper.
#
# Build the project with CMake before invoking this command.
# The equivalent direct build command is:
#     cmake --build build --target debug

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

exec python3 "$SCRIPT_DIR/orixin.py" debug "$@"