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

#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "uefi/efi_system_table.h"
#include "uefi/protocols/efi_graphics_output.h"

/*
 * Locate and initialize the UEFI Graphics Output Protocol.
 *
 * SystemTable provides access to UEFI Boot Services.
 * Gop receives the located graphics output protocol interface.
 *
 * Returns an EFI status describing the initialization result.
 */
EFI_STATUS GraphicsInitialize(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
);

/*
 * Write a pixel to the specified framebuffer coordinates.
 *
 * Gop provides access to the graphics output protocol.
 * X and Y specify the pixel coordinates.
 * Color specifies the pixel color in the format expected by
 * the graphics implementation.
 */
EFI_STATUS GraphicsPutPixel(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Color
);

/*
 * Fill a rectangular framebuffer region with a solid color.
 *
 * X and Y specify the rectangle's starting coordinates.
 * Width and Height specify its dimensions in pixels.
 * Color specifies the fill color.
 */
EFI_STATUS GraphicsFillRect(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Width,
    UINT32 Height,
    UINT32 Color
);

/*
 * Clear the graphics output using the specified color.
 *
 * Gop provides access to the framebuffer.
 * Color specifies the color used to fill the screen.
 */
EFI_STATUS GraphicsClear(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 Color
);

/*
 * Draw the outline of a rectangle.
 *
 * X and Y specify the rectangle's starting coordinates.
 * Width and Height specify its dimensions in pixels.
 * Thickness specifies the outline thickness.
 * Color specifies the outline color.
 */
EFI_STATUS GraphicsDrawRect(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Width,
    UINT32 Height,
    UINT32 Thickness,
    UINT32 Color
);

/*
 * Draw a character using the graphics font implementation.
 *
 * X and Y specify the character's starting coordinates.
 * Character is the CHAR16 character to render.
 * Color specifies the foreground color.
 * Scale specifies the glyph scaling factor.
 */
EFI_STATUS GraphicsDrawChar(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    CHAR16 Character,
    UINT32 Color,
    UINT32 Scale
);

/*
 * Draw a null-terminated CHAR16 string.
 *
 * X and Y specify the starting coordinates.
 * String points to the text to render.
 * Color specifies the foreground color.
 * Scale specifies the glyph scaling factor.
 */
EFI_STATUS GraphicsDrawString(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *String,
    UINT32 Color,
    UINT32 Scale
);

/*
 * Return the five glyph columns of a character.
 *
 * Each byte is one column, bit 0 is the top row of the 5x7 cell.
 * Characters that have no glyph return the '?' glyph.
 */
const UINT8 *GraphicsGlyphColumns(CHAR16 Character);

#endif