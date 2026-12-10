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

#ifndef ORIGIN_FRAMEBUFFER_H
#define ORIGIN_FRAMEBUFFER_H

#include <stdint.h>

#include "origin/boot/boot_info.h"

/**
 * Initialize the framebuffer using information supplied by the bootloader.
 *
 * Invalid or incomplete framebuffer descriptors disable drawing. Subsequent
 * drawing operations become no-ops.
 *
 * The bootloader must ensure that the framebuffer remains mapped and
 * accessible for the lifetime of this interface.
 *
 * @param boot_info Boot information containing the framebuffer descriptor.
 */
void framebuffer_init(ORIGIN_BOOT_INFO *boot_info);

/**
 * Clear the entire framebuffer using the specified pixel color.
 *
 * @param color Pixel color value.
 */
void framebuffer_clear(uint32_t color);

/**
 * Draw a single character using the 8x16 terminal font.
 *
 * Pixels outside the visible framebuffer boundaries are clipped by the
 * underlying pixel-writing routine.
 *
 * @param character Character to draw.
 * @param pixel_x   Horizontal pixel coordinate.
 * @param pixel_y   Vertical pixel coordinate.
 * @param color     Character pixel color.
 */
void framebuffer_draw_character(
    const char character,
    uint32_t pixel_x,
    uint32_t pixel_y,
    uint32_t color
);

/**
 * Draw a string using the scalable 8x8 font.
 *
 * @param string String to render.
 * @param x      Horizontal starting coordinate.
 * @param y      Vertical starting coordinate.
 * @param scale  Font scaling factor.
 * @param color  Text pixel color.
 */
void framebuffer_draw_string(
    const char *string,
    uint32_t x,
    uint32_t y,
    uint32_t scale,
    uint32_t color
);

/**
 * Draw one complete opaque 8x16 terminal cell.
 *
 * @param character  ASCII character (non-ASCII values render as '?').
 * @param pixel_x    Horizontal pixel coordinate.
 * @param pixel_y    Vertical pixel coordinate.
 * @param foreground Glyph color.
 * @param background Cell background color.
 */
void framebuffer_draw_cell(
    const char character,
    uint32_t pixel_x,
    uint32_t pixel_y,
    uint32_t foreground,
    uint32_t background
);

#endif /* ORIGIN_FRAMEBUFFER_H */