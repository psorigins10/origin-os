/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIGIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrigins)
 * Contact:    psorigins10@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ORIGIN_BOOT_DEBUG_H
#define ORIGIN_BOOT_DEBUG_H

/*
 * Enable bootloader console diagnostics when defined as 1
 * through the build configuration (BOOT_CFLAGS).
 *
 * Defaults to disabled when no build-time override is provided.
 */
#ifndef ORIGIN_BOOT_DEBUG
#define ORIGIN_BOOT_DEBUG 0
#endif

#endif