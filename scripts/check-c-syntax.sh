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

# Compatibility wrapper for the cross-platform Python C syntax checker.
#
# Resolve the script directory independently of the caller's working
# directory, then forward all arguments to the Python implementation.

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

exec python3 "$SCRIPT_DIR/check-c-syntax.py" "$@"