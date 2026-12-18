/*
 * ORIXIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIXIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrixins)
 * Contact:    psorixins@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ORIXIN_KERNEL_PANIC_PANIC_H
#define ORIXIN_KERNEL_PANIC_PANIC_H

#if defined(__cplusplus)
#define ORIXIN_NORETURN [[noreturn]]
#else
#include <stdnoreturn.h>
#define ORIXIN_NORETURN _Noreturn
#endif

/*
 * Reports a fatal kernel error and halts execution.
 *
 * @param message Null-terminated description of the fatal error.
 */
ORIXIN_NORETURN void panic(const char *message);

#endif