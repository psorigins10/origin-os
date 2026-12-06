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

# Optional toolchain configuration for native Windows kernel builds.
#
# The UEFI application is built separately using ORIGIN_BOOT_CC
# and the MinGW toolchain.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

# Keep program discovery on the host system.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)

# Locate the Clang compiler.
find_program(
    ORIGIN_CLANG_EXECUTABLE
    NAMES clang
    REQUIRED
)

# Configure Clang as the kernel C compiler.
set(
    CMAKE_C_COMPILER
    "${ORIGIN_CLANG_EXECUTABLE}"
    CACHE FILEPATH "Kernel C compiler"
)

# Target the x86-64 freestanding ELF environment.
set(
    CMAKE_C_COMPILER_TARGET
    "x86_64-unknown-elf"
    CACHE STRING "Kernel compiler target"
)

# Avoid executable linking during CMake compiler checks.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)