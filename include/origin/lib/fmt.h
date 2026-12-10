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

#ifndef ORIGIN_LIB_FMT_H
#define ORIGIN_LIB_FMT_H

#include <stdint.h>

/*
 * Minimal integer-to-decimal helpers for early diagnostics.
 *
 * The kernel has no printf yet, so these format numbers into a
 * caller-supplied buffer. Both return a pointer into the buffer.
 */

/* Formats an unsigned value. The buffer must hold at least 21 bytes. */
static inline char *origin_fmt_u64(char buffer[21], uint64_t value)
{
    char *cursor = buffer + 20;

    *cursor = '\0';

    do
    {
        *--cursor = (char)('0' + (value % 10U));
        value /= 10U;
    }
    while (value != 0);

    return cursor;
}

/* Formats a signed value. The buffer must hold at least 22 bytes. */
static inline char *origin_fmt_i64(char buffer[22], int64_t value)
{
    uint64_t magnitude = (value < 0)
        ? (0U - (uint64_t)value)
        : (uint64_t)value;

    char *cursor = origin_fmt_u64(buffer + 1, magnitude);

    if (value < 0)
        *--cursor = '-';

    return cursor;
}

#endif
