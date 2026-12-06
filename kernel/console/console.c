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

#include "origin/console/console.h"
#include "origin/video/framebuffer.h"
#include "origin/video/color/framebuffer_color.h"

/* Console cursor position, measured in character cells. */
static uint32_t cursor_x;
static uint32_t cursor_y;

/* Number of complete 8-pixel character cells per framebuffer row. */
static uint32_t console_columns;

/**
 * Initialize the console cursor and calculate the available columns.
 *
 * The terminal uses an 8-pixel-wide character cell. A missing boot
 * information structure results in zero available columns.
 *
 * @param boot_info Boot information containing framebuffer dimensions.
 */
void console_init(ORIGIN_BOOT_INFO *boot_info)
{
    cursor_x = 0;
    cursor_y = 0;

    console_columns = (boot_info != 0)
        ? boot_info->fb_width / 8
        : 0;

    /* A zero-column console cannot safely advance or wrap its cursor. */
    if (console_columns == 0)
        cursor_x = cursor_y = 0;
}

/**
 * Write text using the fixed-size 8x16 terminal font.
 *
 * Newline characters reset the horizontal cursor and advance to the
 * next terminal row. Characters automatically wrap at the framebuffer
 * column boundary.
 *
 * @param string Text to display.
 * @param color  Logical console text color.
 */
void console_writeLine(
    const char *string,
    origin_color_t color
)
{
    if (string == 0 || console_columns == 0)
        return;

    while (*string != '\0')
    {
        if (*string == '\n')
        {
            cursor_x = 0;
            cursor_y++;
        }
        else
        {
            framebuffer_draw_character(
                *string,
                cursor_x * 8,
                cursor_y * 16,
                framebuffer_color_value(color)
            );

            cursor_x++;

            if (cursor_x >= console_columns)
            {
                cursor_x = 0;
                cursor_y++;
            }
        }

        string++;
    }
}

/**
 * Draw a scalable heading using the 8x8 font.
 *
 * After rendering, position the console cursor below the heading
 * to prevent subsequent terminal output from overlapping it.
 *
 * @param string Text to render.
 * @param x      Horizontal pixel coordinate.
 * @param y      Vertical pixel coordinate.
 * @param scale  Font scaling factor.
 * @param color  Logical console text color.
 */
void console_headLine(
    const char *string,
    uint32_t x,
    uint32_t y,
    uint32_t scale,
    origin_color_t color
)
{
    if (string == 0 || scale == 0)
        return;

    framebuffer_draw_string(
        string,
        x,
        y,
        scale,
        framebuffer_color_value(color)
    );

    cursor_x = 0;
    cursor_y = (y + (8 * scale) + 15) / 16;
}

/**
 * Clear the framebuffer and reset the console cursor.
 *
 * The display is filled with the configured black color, and
 * subsequent console output begins at the top-left corner.
 */
void console_clear(void)
{
    framebuffer_clear(
        framebuffer_color_value(ORIGIN_COLOR_BLACK)
    );

    cursor_x = 0;
    cursor_y = 0;
}