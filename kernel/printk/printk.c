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

#include <stdarg.h>

#include "orixin/printk/printk.h"
#include "orixin/console/console.h"
#include "orixin/lib/format.h"

#define PRINTK_BUFFER_SIZE 256U

/**
 * Print a message using the default console color.
 *
 * @param message Null-terminated string to display.
 */
void printk(const char *message)
{
    console_writeLine(message, ORIXIN_COLOR_WHITE);
}

/**
 * Print a message using the specified console color.
 *
 * @param message Null-terminated string to display.
 * @param color   Console text color.
 */
void printk_color(const char *message, orixin_color_t color)
{
    console_writeLine(message, color);
}

void printkf_color(orixin_color_t color, const char *format, ...)
{
    char buffer[PRINTK_BUFFER_SIZE];
    va_list args;

    va_start(args, format);
    orixin_vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    console_writeLine(buffer, color);
}

void printkf(const char *format, ...)
{
    char buffer[PRINTK_BUFFER_SIZE];
    va_list args;

    va_start(args, format);
    orixin_vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    console_writeLine(buffer, ORIXIN_COLOR_WHITE);
}
