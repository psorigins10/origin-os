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

#endif