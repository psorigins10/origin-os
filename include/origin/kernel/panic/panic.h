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

#ifndef ORIGIN_KERNEL_PANIC_PANIC_H
#define ORIGIN_KERNEL_PANIC_PANIC_H

#if defined(__cplusplus)
#define ORIGIN_NORETURN [[noreturn]]
#else
#include <stdnoreturn.h>
#define ORIGIN_NORETURN _Noreturn
#endif

/*
 * Reports a fatal kernel error and halts execution.
 *
 * @param message Null-terminated description of the fatal error.
 */
ORIGIN_NORETURN void panic(const char *message);

#endif