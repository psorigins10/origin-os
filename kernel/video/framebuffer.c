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

#include "origin/video/framebuffer.h"
#include "origin/video/font8x16.h"
#include "origin/video/font8x8.h"

/* Bootloader-provided framebuffer descriptor retained for drawing. */
static ORIGIN_BOOT_INFO *g_fb;

/**
 * Initialize the framebuffer using the bootloader-provided descriptor.
 *
 * Incomplete descriptors are rejected before the pointer is retained.
 * The scanline pitch must accommodate the visible framebuffer width.
 *
 * The bootloader must keep the framebuffer mapped and accessible for
 * the lifetime of this interface.
 *
 * @param boot_info Boot information containing framebuffer metadata.
 */
void framebuffer_init(ORIGIN_BOOT_INFO *boot_info)
{
    if (boot_info == 0 ||
        boot_info->fb_base == 0 ||
        boot_info->fb_width == 0 ||
        boot_info->fb_height == 0 ||
        boot_info->fb_pixels_per_scanline < boot_info->fb_width ||
        boot_info->fb_size < sizeof(uint32_t))
    {
        g_fb = 0;
        return;
    }

    g_fb = boot_info;
}

/**
 * Write a single pixel to the framebuffer.
 *
 * Coordinates and the calculated framebuffer offset are validated
 * before accessing the framebuffer memory.
 *
 * The pixel index accounts for the scanline pitch rather than
 * assuming that each row contains exactly the visible width.
 *
 * @param x     Horizontal pixel coordinate.
 * @param y     Vertical pixel coordinate.
 * @param color Pixel value to write.
 */
static void put_pixel(
    uint32_t x,
    uint32_t y,
    uint32_t color
)
{
    if (g_fb == 0)
        return;

    if (x >= g_fb->fb_width || y >= g_fb->fb_height)
        return;

    /* Use 64-bit arithmetic to prevent intermediate overflow. */
    const uint64_t pixel_index =
        (uint64_t)y * g_fb->fb_pixels_per_scanline + x;

    const uint64_t pixel_count =
        g_fb->fb_size / sizeof(uint32_t);

    if (pixel_index >= pixel_count)
        return;

    /*
     * Framebuffer memory is volatile because writes target
     * memory-mapped display hardware.
     */
    volatile uint32_t *fb =
        (volatile uint32_t *)(uintptr_t)g_fb->fb_base;

    fb[pixel_index] = color;
}

/**
 * Draw a character using the scalable 8x8 bitmap font.
 *
 * Each set glyph bit is expanded into a scale-by-scale pixel block.
 * Pixels outside the visible framebuffer are clipped.
 *
 * @param character Character to render.
 * @param x         Horizontal starting coordinate.
 * @param y         Vertical starting coordinate.
 * @param scale     Glyph scaling factor.
 * @param color     Pixel color.
 */
static void draw_char(
    char character,
    uint32_t x,
    uint32_t y,
    uint32_t scale,
    uint32_t color
)
{
    if (g_fb == 0 || scale == 0 ||
        scale > g_fb->fb_width || scale > g_fb->fb_height)
        return;

    /* The font table contains 128 ASCII glyph entries. */
    if ((unsigned char)character >= 128)
        return;

    const uint8_t *glyph = font[(unsigned char)character];

    for (uint32_t row = 0; row < 8; row++)
    {
        for (uint32_t col = 0; col < 8; col++)
        {
            if (glyph[row] & (0x80 >> col))
            {
                for (uint32_t dy = 0; dy < scale; dy++)
                {
                    for (uint32_t dx = 0; dx < scale; dx++)
                    {
                        const uint64_t pixel_x =
                            (uint64_t)x + (uint64_t)col * scale + dx;

                        const uint64_t pixel_y =
                            (uint64_t)y + (uint64_t)row * scale + dy;

                        if (pixel_x < g_fb->fb_width &&
                            pixel_y < g_fb->fb_height)
                        {
                            put_pixel(
                                (uint32_t)pixel_x,
                                (uint32_t)pixel_y,
                                color
                            );
                        }
                    }
                }
            }
        }
    }
}

/**
 * Draw a null-terminated string using the scalable 8x8 font.
 *
 * Characters are placed consecutively without automatic line wrapping.
 * Rendering stops when the next character begins beyond the visible
 * horizontal framebuffer boundary.
 *
 * @param string Null-terminated text.
 * @param x      Horizontal starting coordinate.
 * @param y      Vertical starting coordinate.
 * @param scale  Glyph scaling factor.
 * @param color  Text pixel color.
 */
void framebuffer_draw_string(
    const char *string,
    uint32_t x,
    uint32_t y,
    uint32_t scale,
    uint32_t color
)
{
    if (string == 0 || scale == 0)
        return;

    while (*string != '\0')
    {
        if (g_fb == 0 || (uint64_t)x >= g_fb->fb_width)
            break;

        draw_char(*string, x, y, scale, color);

        /* Advance using a wide type to prevent cursor overflow. */
        const uint64_t next_x = (uint64_t)x + 8U * scale;

        if (next_x > UINT32_MAX)
            break;

        x = (uint32_t)next_x;
        string++;
    }
}

/**
 * Fill the visible framebuffer area with a single color.
 *
 * Whole scanlines are written through a single pointer. Padding pixels
 * beyond the visible width (the pitch tail) are left untouched, and the
 * descriptor's fb_size is still honoured.
 *
 * @param color Fill color.
 */
void framebuffer_clear(uint32_t color)
{
    if (g_fb == 0)
        return;

    volatile uint32_t *fb =
        (volatile uint32_t *)(uintptr_t)g_fb->fb_base;

    const uint64_t pixel_count = g_fb->fb_size / sizeof(uint32_t);

    for (uint32_t y = 0; y < g_fb->fb_height; y++)
    {
        const uint64_t first = (uint64_t)y * g_fb->fb_pixels_per_scanline;

        if (first + g_fb->fb_width > pixel_count)
            break;

        volatile uint32_t *row = fb + first;

        for (uint32_t x = 0; x < g_fb->fb_width; x++)
            row[x] = color;
    }
}

/**
 * Draw a character using the fixed-size 8x16 terminal font.
 *
 * The glyph is indexed using its unsigned byte value. Pixels outside
 * the visible framebuffer are ignored by put_pixel().
 *
 * @param character Character to render.
 * @param pixel_x   Horizontal starting coordinate.
 * @param pixel_y   Vertical starting coordinate.
 * @param color     Character pixel color.
 */
void framebuffer_draw_character(
    const char character,
    uint32_t pixel_x,
    uint32_t pixel_y,
    uint32_t color
)
{
    if (character == 0)
        return;

    const uint8_t *glyph = font8x16[(uint8_t)character];

    for (uint32_t row = 0; row < 16; row++)
    {
        uint8_t row_data = glyph[row];

        for (uint32_t col = 0; col < 8; col++)
        {
            if (row_data & (0x80 >> col))
            {
                put_pixel(
                    pixel_x + col,
                    pixel_y + row,
                    color
                );
            }
        }
    }
}

/**
 * Draw one complete 8x16 terminal cell.
 *
 * Both foreground and background pixels are written. This is important
 * when replacing a character with a space or a narrower glyph.
 *
 * The cell is clipped against the framebuffer once and then written one
 * scanline at a time. The console redraws thousands of cells when the
 * log scrolls, so this path avoids per-pixel bounds checks and
 * multiplications.
 */
void framebuffer_draw_cell(
    const char character,
    uint32_t pixel_x,
    uint32_t pixel_y,
    uint32_t foreground,
    uint32_t background
)
{
    if (g_fb == 0 ||
        pixel_x >= g_fb->fb_width ||
        pixel_y >= g_fb->fb_height)
        return;

    uint8_t code = (uint8_t)character;
    if (code >= 128U)
        code = (uint8_t)'?';

    const uint8_t *glyph = font8x16[code];

    uint32_t columns = g_fb->fb_width - pixel_x;
    uint32_t rows = g_fb->fb_height - pixel_y;

    if (columns > 8U)
        columns = 8U;
    if (rows > 16U)
        rows = 16U;

    const uint64_t pixel_count = g_fb->fb_size / sizeof(uint32_t);
    volatile uint32_t *fb =
        (volatile uint32_t *)(uintptr_t)g_fb->fb_base;

    for (uint32_t row = 0; row < rows; ++row)
    {
        const uint64_t first =
            (uint64_t)(pixel_y + row) * g_fb->fb_pixels_per_scanline +
            pixel_x;

        if (first + columns > pixel_count)
            return;

        volatile uint32_t *line = fb + first;
        const uint8_t row_data = glyph[row];

        for (uint32_t column = 0; column < columns; ++column)
            line[column] =
                (row_data & (0x80U >> column)) ? foreground : background;
    }
}
