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

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "origin/lib/format.h"

typedef struct
{
    char *buffer;
    size_t size;
    size_t length;
} sink_t;

static void put(sink_t *sink, char character)
{
    if (sink->size != 0 && sink->length + 1U < sink->size)
        sink->buffer[sink->length] = character;

    ++sink->length;
}

static void pad(sink_t *sink, char character, int count)
{
    while (count-- > 0)
        put(sink, character);
}

static void put_number(sink_t *sink, uint64_t value, unsigned base,
                       bool upper, bool negative, int width,
                       bool left, bool zero)
{
    char digits[24];
    int count = 0;
    const char *alphabet = upper ? "0123456789ABCDEF"
                                 : "0123456789abcdef";

    do
    {
        digits[count++] = alphabet[value % base];
        value /= base;
    }
    while (value != 0);

    int total = count + (negative ? 1 : 0);
    int fill = width > total ? width - total : 0;

    if (!left && !zero)
        pad(sink, ' ', fill);

    if (negative)
        put(sink, '-');

    if (!left && zero)
        pad(sink, '0', fill);

    while (count > 0)
        put(sink, digits[--count]);

    if (left)
        pad(sink, ' ', fill);
}

size_t origin_vsnprintf(char *buffer, size_t size,
                        const char *format, va_list args)
{
    sink_t sink = { buffer, size, 0 };

    if (format == NULL)
        format = "(null format)";

    for (; *format != '\0'; ++format)
    {
        if (*format != '%')
        {
            put(&sink, *format);
            continue;
        }

        ++format;

        bool left = false;
        bool zero = false;
        int width = 0;
        int length = 0;       /* 0 int, 1 long, 2 long long/size_t */

        for (;; ++format)
        {
            if (*format == '-')
                left = true;
            else if (*format == '0')
                zero = true;
            else
                break;
        }

        if (*format == '*')
        {
            width = va_arg(args, int);
            if (width < 0)
            {
                left = true;
                width = -width;
            }
            ++format;
        }
        else
        {
            while (*format >= '0' && *format <= '9')
                width = width * 10 + (*format++ - '0');
        }

        for (;; ++format)
        {
            if (*format == 'l')
                length = (length == 0) ? 1 : 2;
            else if (*format == 'z' || *format == 'j' || *format == 't')
                length = 2;
            else if (*format == 'h')
                length = 0;
            else
                break;
        }

        switch (*format)
        {
        case '\0':
            --format;               /* let the outer loop terminate */
            break;

        case '%':
            put(&sink, '%');
            break;

        case 'c':
            put(&sink, (char)va_arg(args, int));
            break;

        case 's':
        {
            const char *text = va_arg(args, const char *);
            int count = 0;

            if (text == NULL)
                text = "(null)";

            while (text[count] != '\0')
                ++count;

            if (!left)
                pad(&sink, ' ', width - count);

            for (int i = 0; i < count; ++i)
                put(&sink, text[i]);

            if (left)
                pad(&sink, ' ', width - count);
            break;
        }

        case 'd':
        case 'i':
        {
            int64_t value = (length == 0) ? (int64_t)va_arg(args, int)
                                          : va_arg(args, int64_t);
            bool negative = value < 0;
            uint64_t magnitude = negative ? (0U - (uint64_t)value)
                                          : (uint64_t)value;

            put_number(&sink, magnitude, 10, false, negative,
                       width, left, zero);
            break;
        }

        case 'u':
        case 'x':
        case 'X':
        case 'o':
        {
            uint64_t value = (length == 0)
                ? (uint64_t)va_arg(args, unsigned int)
                : va_arg(args, uint64_t);
            unsigned base = (*format == 'u') ? 10U
                          : (*format == 'o') ? 8U : 16U;

            put_number(&sink, value, base, *format == 'X', false,
                       width, left, zero);
            break;
        }

        case 'p':
        {
            uintptr_t value = (uintptr_t)va_arg(args, void *);

            put(&sink, '0');
            put(&sink, 'x');
            put_number(&sink, value, 16, false, false, 16, false, true);
            break;
        }

        default:
            /* Unknown conversion: print it verbatim so it is visible. */
            put(&sink, '%');
            put(&sink, *format);
            break;
        }
    }

    if (size != 0)
        buffer[sink.length < size ? sink.length : size - 1U] = '\0';

    return sink.length;
}

size_t origin_snprintf(char *buffer, size_t size, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    size_t length = origin_vsnprintf(buffer, size, format, args);
    va_end(args);

    return length;
}
