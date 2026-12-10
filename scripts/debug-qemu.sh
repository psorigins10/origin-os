#!/usr/bin/env sh
#
# ORIGIN OS
# x86-64 Operating System
#
# Copyright (c) 2026 ORIGIN OS Contributors
#
# Author:     Parav Sharma (PSOrigins)
# Contact:    psorigins10@gmail.com
#
# Licensed under the Apache License, Version 2.0.
# See the LICENSE file in the project root for details.
#
# SPDX-License-Identifier: Apache-2.0
#

# Compatibility wrapper for the ORIGIN OS debug helper.
#
# Build the project with CMake before invoking this command.
# The equivalent direct build command is:
#     cmake --build build --target debug

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

exec python3 "$SCRIPT_DIR/origin.py" debug "$@"