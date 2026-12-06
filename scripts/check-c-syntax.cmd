@echo off
REM
REM ORIGIN OS
REM x86-64 Operating System
REM
REM Copyright (c) 2026 ORIGIN OS Contributors
REM
REM Author:     Parav Sharma (PSOrigins)
REM Contact:    psorigins10@gmail.com
REM
REM Licensed under the Apache License, Version 2.0.
REM See the LICENSE file in the project root for details.
REM
REM SPDX-License-Identifier: Apache-2.0
REM

REM Compatibility wrapper for the cross-platform Python C syntax checker.
REM Resolve the script path relative to this batch file and forward arguments.

py -3 "%~dp0check-c-syntax.py" %*