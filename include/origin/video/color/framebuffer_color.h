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

#ifndef ORIGIN_FRAMEBUFFER_COLOR_H
#define ORIGIN_FRAMEBUFFER_COLOR_H

#include <stdint.h>

/*
 * Supported framebuffer foreground colors.
 */
typedef enum
{
    ORIGIN_COLOR_WHITE,
    ORIGIN_COLOR_RED,
    ORIGIN_COLOR_GREEN,
    ORIGIN_COLOR_BLUE,
    ORIGIN_COLOR_YELLOW,
    ORIGIN_COLOR_BLACK,
    ORIGIN_COLOR_CYAN,
    ORIGIN_COLOR_GRAY
} origin_color_t;

/*
 * Converts a logical console color into its 32-bit RGB value.
 *
 * The returned value uses the 0x00RRGGBB representation.
 * Unsupported values default to white.
 *
 * @param color Logical color to convert.
 * @return      Corresponding 32-bit RGB color value.
 */
static inline uint32_t framebuffer_color_value(origin_color_t color)
{
    switch (color)
    {
        case ORIGIN_COLOR_WHITE:
            return 0x00FFFFFF;

        case ORIGIN_COLOR_RED:
            return 0x00FF0000;

        case ORIGIN_COLOR_GREEN:
            return 0x0000FF00;

        case ORIGIN_COLOR_BLUE:
            return 0x000000FF;

        case ORIGIN_COLOR_YELLOW:
            return 0x00FFFF00;

        case ORIGIN_COLOR_BLACK:
            return 0x00000000;

        case ORIGIN_COLOR_CYAN:
            return 0x0000E0E0;

        case ORIGIN_COLOR_GRAY:
            return 0x00A0A0A0;

        default:
            return 0x00FFFFFF;
    }
}

#endif