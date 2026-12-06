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

#include "origin/printk/printk.h"
#include "origin/console/console.h"

/**
 * Print a message using the default console color.
 *
 * @param message Null-terminated string to display.
 */
void printk(const char *message)
{
    console_writeLine(
        message,
        ORIGIN_COLOR_WHITE
    );
}

/**
 * Print a message using the specified console color.
 *
 * @param message Null-terminated string to display.
 * @param color   Console text color.
 */
void printk_color(
    const char *message,
    origin_color_t color
)
{
    console_writeLine(
        message,
        color
    );
}