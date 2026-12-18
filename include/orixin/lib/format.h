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

#ifndef ORIXIN_LIB_FORMAT_H
#define ORIXIN_LIB_FORMAT_H

#include <stdarg.h>
#include <stddef.h>

/*
 * Minimal freestanding printf-style formatter.
 *
 * Supported conversions: %c %s %d %i %u %x %X %o %p %%
 * Supported flags:       '-' (left align) and '0' (zero pad)
 * Supported width:       decimal digits or '*'
 * Supported length:      hh h l ll z (j and t are treated as 64-bit)
 *
 * Output is always NUL-terminated when size is non-zero and is truncated
 * rather than overflowed. The return value is the number of characters
 * that would have been written given unlimited space (like snprintf).
 *
 * The formatter never allocates and is safe to call from IRQ context.
 */
size_t orixin_vsnprintf(char *buffer, size_t size,
                        const char *format, va_list args);

size_t orixin_snprintf(char *buffer, size_t size,
                       const char *format, ...)
    __attribute__((format(printf, 3, 4)));

#endif
