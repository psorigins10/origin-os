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

#include "origin/printk/printk.h"
#include "origin/lib/format.h"
#include "origin/log/log.h"

/* Large enough for a long diagnostic line; longer output is truncated. */
#define PRINTK_BUFFER_SIZE 256U

/**
 * Print a message using the default console color.
 *
 * @param message Null-terminated string to display.
 */
void printk(const char *message)
{
    origin_log_raw(message, ORIGIN_COLOR_WHITE);
}

/**
 * Print a message using the specified console color.
 *
 * @param message Null-terminated string to display.
 * @param color   Console text color.
 */
void printk_color(const char *message, origin_color_t color)
{
    origin_log_raw(message, color);
}

void printkf_color(origin_color_t color, const char *format, ...)
{
    char buffer[PRINTK_BUFFER_SIZE];
    va_list args;

    va_start(args, format);
    origin_vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    origin_log_raw(buffer, color);
}

void printkf(const char *format, ...)
{
    char buffer[PRINTK_BUFFER_SIZE];
    va_list args;

    va_start(args, format);
    origin_vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    origin_log_raw(buffer, ORIGIN_COLOR_WHITE);
}
