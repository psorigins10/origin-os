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

#ifndef ORIXIN_FRAMEBUFFER_COLOR_H
#define ORIXIN_FRAMEBUFFER_COLOR_H

#include <stdint.h>

/*
 * Supported framebuffer foreground colors.
 */
typedef enum
{
    ORIXIN_COLOR_WHITE,
    ORIXIN_COLOR_RED,
    ORIXIN_COLOR_GREEN,
    ORIXIN_COLOR_BLUE,
    ORIXIN_COLOR_YELLOW,
    ORIXIN_COLOR_BLACK,
    ORIXIN_COLOR_CYAN,
    ORIXIN_COLOR_GRAY
} orixin_color_t;

/*
 * Converts a logical console color into its 32-bit RGB value.
 *
 * The returned value uses the 0x00RRGGBB representation.
 * Unsupported values default to white.
 *
 * @param color Logical color to convert.
 * @return      Corresponding 32-bit RGB color value.
 */
static inline uint32_t framebuffer_color_value(orixin_color_t color)
{
    switch (color)
    {
        case ORIXIN_COLOR_WHITE:
            return 0x00FFFFFF;

        case ORIXIN_COLOR_RED:
            return 0x00FF0000;

        case ORIXIN_COLOR_GREEN:
            return 0x0000FF00;

        case ORIXIN_COLOR_BLUE:
            return 0x000000FF;

        case ORIXIN_COLOR_YELLOW:
            return 0x00FFFF00;

        case ORIXIN_COLOR_BLACK:
            return 0x00000000;

        case ORIXIN_COLOR_CYAN:
            return 0x0000E0E0;

        case ORIXIN_COLOR_GRAY:
            return 0x00A0A0A0;

        default:
            return 0x00FFFFFF;
    }
}

#endif