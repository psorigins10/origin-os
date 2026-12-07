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

#include <stddef.h>

void *memset(void *dest, int value, size_t count)
{
    unsigned char *ptr = dest;

    for (size_t i = 0; i < count; i++)
    {
        ptr[i] = (unsigned char)value;
    }

    return dest;
}

void *memcpy(void *dest, const void *src, size_t count)
{
    unsigned char *d = dest;
    const unsigned char *s = src;

    for (size_t i = 0; i < count; i++)
    {
        d[i] = s[i];
    }

    return dest;
}