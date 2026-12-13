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

#ifndef ORIGIN_PRINTK_H
#define ORIGIN_PRINTK_H

#include "origin/video/color/framebuffer_color.h"

/*
 * Prints a null-terminated message using the default console color.
 *
 * @param message Pointer to the message to display.
 */
void printk(const char *message);

/*
 * Prints a null-terminated message using the specified console color.
 *
 * @param message Pointer to the message to display.
 * @param color   Foreground color used for the message.
 */
void printk_color(
    const char *message,
    origin_color_t color
);

/*
 * Prints printf-style formatted text to the console. Supports
 * %c %s %d %i %u %x %X %o %p %% with 0 and - flags, a width, and the
 * l, ll, z length modifiers. Output longer than 256 bytes is truncated.
 */
void printkf(const char *format, ...)
    __attribute__((format(printf, 1, 2)));

/* Formatted variant of printk_color(). */
void printkf_color(origin_color_t color, const char *format, ...)
    __attribute__((format(printf, 2, 3)));

#endif