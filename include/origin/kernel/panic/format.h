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

#ifndef ORIGIN_KERNEL_PANIC_FORMAT_H
#define ORIGIN_KERNEL_PANIC_FORMAT_H

#include <stdint.h>

/*
 * Writes a labeled 64-bit hexadecimal value to the panic output.
 *
 * @param label Text identifying the value.
 * @param value 64-bit value to format and display.
 */
void panic_write_hex64(const char *label, uint64_t value);

#endif