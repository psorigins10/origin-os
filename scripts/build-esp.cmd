@echo off
REM
REM ORIXIN OS
REM x86-64 Operating System
REM
REM Copyright (c) 2026 ORIXIN OS Contributors
REM
REM Author:     Parav Sharma (PSOrixins)
REM Contact:    psorixins@gmail.com
REM
REM Licensed under the Apache License, Version 2.0.
REM See the LICENSE file in the project root for details.
REM
REM SPDX-License-Identifier: Apache-2.0
REM

REM Compatibility wrapper for the ORIXIN OS ESP-image helper.
REM Resolve orixin.py relative to this batch file and forward arguments.

py -3 "%~dp0orixin.py" esp %*