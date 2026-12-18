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

# Compatibility wrapper for the cross-platform Python C syntax checker.
#
# Resolve the script directory independently of the caller's working
# directory, then forward all arguments to the Python implementation.

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

exec python3 "$SCRIPT_DIR/check-c-syntax.py" "$@"