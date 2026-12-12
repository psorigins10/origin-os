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

#ifndef ORIGIN_CONSOLE_H
#define ORIGIN_CONSOLE_H

#include <stdint.h>

#include "origin/video/color/framebuffer_color.h"
#include "origin/boot/boot_info.h"

/* Initializes the console state and cursor position using boot information. */
void console_init(ORIGIN_BOOT_INFO *boot_info);

/*
 * Writes text using the fixed-size terminal font.
 *
 * Newline characters advance the console cursor to the next line.
 * '\r' returns to column 0, '\b' erases the previous character on the
 * line, and '\t' advances to the next 4-column tab stop.
 *
 * @param string Null-terminated text to display.
 * @param color  Foreground color used for the text.
 */
void console_writeLine(
    const char *string,
    origin_color_t color
);

/*
 * Draws a scalable heading at the specified framebuffer coordinates.
 *
 * Uses the scalable 8x8 font and draws independently of the normal
 * console cursor position.
 *
 * @param string Null-terminated heading text.
 * @param x      Horizontal framebuffer coordinate.
 * @param y      Vertical framebuffer coordinate.
 * @param scale  Font scaling factor.
 * @param color  Foreground color used for the heading.
 */
void console_headLine(
    const char *string,
    uint32_t x,
    uint32_t y,
    uint32_t scale,
    origin_color_t color
);

/* Clears the console and resets its cursor position and scrollback. */
void console_clear(void);

/*
 * Queue a scroll request. Positive values move toward older output;
 * negative values move toward newer output. Safe from IRQ context.
 */
void console_scroll(int32_t lines);

/* Queue a request to return to the live bottom of the console. */
void console_scroll_to_bottom(void);

/* Reports the console grid size in character cells (0 before init). */
void console_get_size(uint32_t *columns, uint32_t *rows);

/* Number of lines in a page-sized scroll, with a minimum of one. */
uint32_t console_page_lines(void);

/*
 * Paint any text that is still waiting on screen. Output is rendered
 * lazily while the log scrolls, so call this after a burst of messages
 * when the screen must be up to date (before halting, or from a fatal
 * error path). The idle loop does it automatically via console_service().
 */
void console_flush(void);

/*
 * Apply queued scrolling and redraw the viewport. Call from the kernel
 * main/idle context, not from a hardware interrupt handler.
 */
void console_service(void);

#endif