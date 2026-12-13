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

#include "graphics/graphics.h"
#include <boot/boot_debug.h>
#include "console/console.h"
#include "uefi/efi_system_table.h"
#include "uefi/efi_types.h"

EFI_GUID GopGuid = {
    0x9042a9de,
    0x23dc,
    0x4a38,
    {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}
};

/**
 * Initializes access to the UEFI Graphics Output Protocol.
 *
 * Locates the firmware-provided GOP interface and stores its
 * protocol pointer in the caller-provided output parameter.
 *
 * @param SystemTable Pointer to the UEFI system table.
 * @param Gop         Receives the located GOP interface.
 *
 * @return EFI status returned by LocateProtocol(), or
 *         EFI_SUCCESS when the protocol is located.
 */
EFI_STATUS GraphicsInitialize(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
)
{
    *Gop = NULL;

    EFI_STATUS Status = SystemTable->BootServices->LocateProtocol(
        &GopGuid,
        NULL,
        (VOID **)Gop
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

#if ORIGIN_BOOT_DEBUG

    for (UINT32 Mode = 0; Mode < (*Gop)->Mode->MaxMode; Mode++) {
        EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info = NULL;
        UINTN InfoSize = 0;

        Status = (*Gop)->QueryMode(
            *Gop,
            Mode,
            &InfoSize,
            &Info
        );

        if (Status == EFI_SUCCESS) {
            Print(L"GOP Mode: ", SystemTable);
            PrintHex64(Mode, SystemTable);

            Print(L" Width: ", SystemTable);
            PrintHex64(Info->HorizontalResolution, SystemTable);

            Print(L" Height: ", SystemTable);
            PrintHex64(Info->VerticalResolution, SystemTable);

            Print(L"\r\n", SystemTable);

            SystemTable->BootServices->FreePool(Info);
        }
    }

#endif

    return EFI_SUCCESS;
}

/**
 * Writes a pixel directly to the GOP framebuffer.
 *
 * Calculates the pixel location using the firmware-reported
 * scan-line stride and validates the requested coordinates
 * against the visible resolution and framebuffer size.
 *
 * @param Gop   Pointer to the active GOP interface.
 * @param X     Horizontal pixel coordinate.
 * @param Y     Vertical pixel coordinate.
 * @param Color Pixel color in 0x00RRGGBB form.
 *
 * @return EFI status indicating whether the pixel was written.
 */
EFI_STATUS GraphicsPutPixel(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Color
)
{
    if (Gop == NULL || Gop->Mode == NULL ||
        Gop->Mode->Info == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    UINT32 Width = Gop->Mode->Info->HorizontalResolution;
    UINT32 Height = Gop->Mode->Info->VerticalResolution;
    UINT32 PixelsPerScanLine =
        Gop->Mode->Info->PixelsPerScanLine;

    if (X >= Width || Y >= Height) {
        return EFI_INVALID_PARAMETER;
    }

    /*
     * Use the firmware-reported scan-line stride because it
     * may differ from the visible horizontal resolution.
     */
    UINTN PixelIndex =
        (UINTN)Y * PixelsPerScanLine + X;

    UINTN Offset = PixelIndex * sizeof(UINT32);

    if (Offset + sizeof(UINT32) > Gop->Mode->FrameBufferSize) {
        return EFI_INVALID_PARAMETER;
    }

    volatile UINT32 *FrameBuffer =
        (volatile UINT32 *)(UINTN)Gop->Mode->FrameBufferBase;

    UINT32 Pixel = Color;

    if (Gop->Mode->Info->PixelFormat == 0) {
        /* Convert the input 0x00RRGGBB color to the GOP RGB byte order. */
        Pixel = ((Color & 0x000000FF) << 16) |
                (Color & 0x0000FF00) |
                ((Color & 0x00FF0000) >> 16);
    }
    else if (Gop->Mode->Info->PixelFormat != 1) {
        /* BitMask and BltOnly formats require separate handling. */
        return EFI_UNSUPPORTED;
    }

    FrameBuffer[PixelIndex] = Pixel;

    return EFI_SUCCESS;
}

/**
 * Draws a filled rectangle in the GOP framebuffer.
 *
 * Clips the requested rectangle to the visible screen area,
 * converts the color for the active pixel format, and writes
 * the resulting pixels directly to framebuffer memory.
 *
 * @param Gop    Pointer to the active GOP interface.
 * @param X      Horizontal starting coordinate.
 * @param Y      Vertical starting coordinate.
 * @param Width  Requested rectangle width.
 * @param Height Requested rectangle height.
 * @param Color  Rectangle color in 0x00RRGGBB form.
 *
 * @return EFI status indicating whether the rectangle was drawn.
 */
EFI_STATUS GraphicsFillRect(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Width,
    UINT32 Height,
    UINT32 Color
)
{
    if (Gop == NULL || Gop->Mode == NULL ||
        Gop->Mode->Info == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    if (Width == 0 || Height == 0) {
        return EFI_SUCCESS;
    }

    UINT32 ScreenWidth =
        Gop->Mode->Info->HorizontalResolution;

    UINT32 ScreenHeight =
        Gop->Mode->Info->VerticalResolution;

    UINT32 PixelsPerScanLine =
        Gop->Mode->Info->PixelsPerScanLine;

    UINT32 PixelFormat =
        Gop->Mode->Info->PixelFormat;

    if (X >= ScreenWidth || Y >= ScreenHeight) {
        return EFI_INVALID_PARAMETER;
    }

    /*
     * Clip the rectangle to the visible screen boundaries.
     * Subtraction-based checks avoid overflowing X + Width
     * or Y + Height during the clipping calculation.
     */
    if (Width > ScreenWidth - X) {
        Width = ScreenWidth - X;
    }

    if (Height > ScreenHeight - Y) {
        Height = ScreenHeight - Y;
    }

    /*
     * Convert the color once before drawing instead of
     * repeating the conversion for every pixel.
     */
    UINT32 Pixel = Color;

    if (PixelFormat == 0) {
        Pixel = ((Color & 0x000000FF) << 16) |
                (Color & 0x0000FF00) |
                ((Color & 0x00FF0000) >> 16);
    }
    else if (PixelFormat != 1) {
        return EFI_UNSUPPORTED;
    }

    volatile UINT32 *FrameBuffer =
        (volatile UINT32 *)(UINTN)Gop->Mode->FrameBufferBase;

    UINTN FrameBufferPixels =
        Gop->Mode->FrameBufferSize / sizeof(UINT32);

    /*
     * Draw one scan line at a time directly into framebuffer
     * memory, checking each row against the buffer capacity.
     */
    for (UINT32 Row = 0; Row < Height; Row++) {

        UINTN RowStart =
            (UINTN)(Y + Row) * PixelsPerScanLine + X;

        if (RowStart > FrameBufferPixels ||
            Width > FrameBufferPixels - RowStart) {
            return EFI_INVALID_PARAMETER;
        }

        volatile UINT32 *Destination =
            FrameBuffer + RowStart;

        for (UINT32 Col = 0; Col < Width; Col++) {
            Destination[Col] = Pixel;
        }
    }

    return EFI_SUCCESS;
}

/**
 * Clears the visible graphics area with a solid color.
 *
 * Delegates the operation to GraphicsFillRect() using the
 * current GOP resolution as the rectangle dimensions.
 *
 * @param Gop   Pointer to the active GOP interface.
 * @param Color Color used to clear the screen.
 *
 * @return Status returned by GraphicsFillRect().
 */
EFI_STATUS GraphicsClear(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 Color
)
{
    if (Gop == NULL || Gop->Mode == NULL ||
        Gop->Mode->Info == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    return GraphicsFillRect(
        Gop,
        0,
        0,
        Gop->Mode->Info->HorizontalResolution,
        Gop->Mode->Info->VerticalResolution,
        Color
    );
}

/*
 * Each glyph stores five vertical columns. The seven least
 * significant bits of each column represent its seven rows.
 */
typedef struct {
    CHAR16 Character;
    UINT8 Columns[5];
} FONT_GLYPH;

static const FONT_GLYPH Font[] = {
    {L' ', {0x00, 0x00, 0x00, 0x00, 0x00}},
    {L'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}},
    {L'B', {0x7F, 0x49, 0x49, 0x49, 0x36}},
    {L'C', {0x3E, 0x41, 0x41, 0x41, 0x22}},
    {L'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {L'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {L'F', {0x7F, 0x09, 0x09, 0x09, 0x01}},
    {L'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}},
    {L'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {L'I', {0x00, 0x41, 0x7F, 0x41, 0x00}},
    {L'J', {0x20, 0x40, 0x41, 0x3F, 0x01}},
    {L'K', {0x7F, 0x08, 0x14, 0x22, 0x41}},
    {L'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
    {L'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}},
    {L'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}},
    {L'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}},
    {L'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {L'Q', {0x3E, 0x41, 0x51, 0x21, 0x5E}},
    {L'R', {0x7F, 0x09, 0x19, 0x29, 0x46}},
    {L'S', {0x46, 0x49, 0x49, 0x49, 0x31}},
    {L'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {L'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}},
    {L'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}},
    {L'W', {0x7F, 0x20, 0x18, 0x20, 0x7F}},
    {L'X', {0x63, 0x14, 0x08, 0x14, 0x63}},
    {L'Y', {0x07, 0x08, 0x70, 0x08, 0x07}},
    {L'Z', {0x61, 0x51, 0x49, 0x45, 0x43}},

    {L'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}},
    {L'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {L'2', {0x42, 0x61, 0x51, 0x49, 0x46}},
    {L'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {L'4', {0x18, 0x14, 0x12, 0x7F, 0x10}},
    {L'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
    {L'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}},
    {L'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {L'8', {0x36, 0x49, 0x49, 0x49, 0x36}},
    {L'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},

    {L'-', {0x08, 0x08, 0x08, 0x08, 0x08}},
    {L'.', {0x00, 0x60, 0x60, 0x00, 0x00}},
    {L':', {0x00, 0x36, 0x36, 0x00, 0x00}},
    {L'/', {0x20, 0x10, 0x08, 0x04, 0x02}},
    {L'?', {0x02, 0x01, 0x51, 0x09, 0x06}},
    {L'_', {0x40, 0x40, 0x40, 0x40, 0x40}},

    /*
     * Punctuation used by the boot menu labels.
     */
    {L'(', {0x00, 0x1C, 0x22, 0x41, 0x00}},
    {L')', {0x00, 0x41, 0x22, 0x1C, 0x00}},
    {L',', {0x00, 0x50, 0x30, 0x00, 0x00}},
    {L'+', {0x08, 0x08, 0x3E, 0x08, 0x08}},
    {L'=', {0x14, 0x14, 0x14, 0x14, 0x14}},
    {L'>', {0x41, 0x22, 0x14, 0x08, 0x00}},
    {L'<', {0x08, 0x14, 0x22, 0x41, 0x00}},
    {L'!', {0x00, 0x00, 0x5F, 0x00, 0x00}},
    {L'\\', {0x02, 0x04, 0x08, 0x10, 0x20}},
    {L'#', {0x14, 0x7F, 0x14, 0x7F, 0x14}},

    /*
     * Lowercase glyphs used by the ORIGIN boot wordmark.
     */
    {L'b', {0x7F, 0x48, 0x44, 0x44, 0x38}},
    {L'o', {0x38, 0x44, 0x44, 0x44, 0x38}},
    {L't', {0x04, 0x3F, 0x44, 0x40, 0x20}}
};

#define FONT_GLYPH_COUNT (sizeof(Font) / sizeof(Font[0]))

/**
 * Finds the bitmap glyph associated with a character.
 *
 * Searches the font table for an exact match. Lowercase
 * characters without dedicated glyphs are converted to
 * uppercase before the fallback search.
 *
 * @param Character Character to look up.
 *
 * @return Pointer to the matching glyph, or the fallback glyph.
 */
static const FONT_GLYPH *FindGlyph(CHAR16 Character)
{
    for (UINTN i = 0; i < FONT_GLYPH_COUNT; i++) {
        if (Font[i].Character == Character) {
            return &Font[i];
        }
    }

    /*
     * Use the uppercase glyph when a dedicated lowercase
     * glyph is not present in the font table.
     */
    if (Character >= L'a' && Character <= L'z') {
        Character -= (L'a' - L'A');

        for (UINTN i = 0; i < FONT_GLYPH_COUNT; i++) {
            if (Font[i].Character == Character) {
                return &Font[i];
            }
        }
    }

    for (UINTN i = 0; i < FONT_GLYPH_COUNT; i++) {
        if (Font[i].Character == L'?') {
            return &Font[i];
        }
    }

    return &Font[0];
}

/**
 * Draws the border of a rectangle using filled rectangles.
 *
 * The requested thickness is limited to the rectangle
 * dimensions before the four border edges are rendered.
 *
 * @param Gop       Pointer to the active GOP interface.
 * @param X         Horizontal starting coordinate.
 * @param Y         Vertical starting coordinate.
 * @param Width     Rectangle width.
 * @param Height    Rectangle height.
 * @param Thickness Border thickness in pixels.
 * @param Color     Border color.
 *
 * @return EFI status indicating whether the border was drawn.
 */
EFI_STATUS GraphicsDrawRect(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Width,
    UINT32 Height,
    UINT32 Thickness,
    UINT32 Color
)
{
    if (Width == 0 || Height == 0 || Thickness == 0) {
        return EFI_INVALID_PARAMETER;
    }

    if (Thickness > Width) Thickness = Width;
    if (Thickness > Height) Thickness = Height;

    EFI_STATUS Status;

    Status = GraphicsFillRect(
        Gop, X, Y, Width, Thickness, Color
    );

    if (Status != EFI_SUCCESS) return Status;

    Status = GraphicsFillRect(
        Gop, X, Y + Height - Thickness,
        Width, Thickness, Color
    );

    if (Status != EFI_SUCCESS) return Status;

    Status = GraphicsFillRect(
        Gop, X, Y, Thickness, Height, Color
    );

    if (Status != EFI_SUCCESS) return Status;

    return GraphicsFillRect(
        Gop, X + Width - Thickness, Y,
        Thickness, Height, Color
    );
}

/**
 * Draws a bitmap character at the specified screen position.
 *
 * Each set bit in the glyph's five-column, seven-row bitmap
 * is rendered as a Scale-by-Scale filled rectangle.
 *
 * @param Gop       Pointer to the active GOP interface.
 * @param X         Horizontal starting coordinate.
 * @param Y         Vertical starting coordinate.
 * @param Character Character to render.
 * @param Color     Character color.
 * @param Scale     Pixel scale factor; must not be zero.
 *
 * @return EFI status indicating whether the character was drawn.
 */
EFI_STATUS GraphicsDrawChar(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    CHAR16 Character,
    UINT32 Color,
    UINT32 Scale
)
{
    if (Scale == 0) return EFI_INVALID_PARAMETER;

    const FONT_GLYPH *Glyph = FindGlyph(Character);

    for (UINT32 Column = 0; Column < 5; Column++) {
        for (UINT32 Row = 0; Row < 7; Row++) {
            if (Glyph->Columns[Column] & (1U << Row)) {
                EFI_STATUS Status = GraphicsFillRect(
                    Gop,
                    X + Column * Scale,
                    Y + Row * Scale,
                    Scale,
                    Scale,
                    Color
                );

                if (Status != EFI_SUCCESS) return Status;
            }
        }
    }

    return EFI_SUCCESS;
}

/**
 * Draws a null-terminated string using the built-in bitmap font.
 *
 * Characters are rendered sequentially with a horizontal
 * advance of six scaled pixels per character.
 *
 * @param Gop    Pointer to the active GOP interface.
 * @param X      Horizontal starting coordinate.
 * @param Y      Vertical starting coordinate.
 * @param String Null-terminated string to render.
 * @param Color  Text color.
 * @param Scale  Character scale factor; must not be zero.
 *
 * @return EFI status indicating whether the string was drawn.
 */
EFI_STATUS GraphicsDrawString(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *String,
    UINT32 Color,
    UINT32 Scale
)
{
    if (String == NULL || Scale == 0) {
        return EFI_INVALID_PARAMETER;
    }

    while (*String != L'\0') {
        EFI_STATUS Status = GraphicsDrawChar(
            Gop,
            X,
            Y,
            *String,
            Color,
            Scale
        );

        if (Status != EFI_SUCCESS) return Status;

        X += 6 * Scale;
        String++;
    }

    return EFI_SUCCESS;
}

/**
 * Return the five glyph columns used to draw a character.
 *
 * Each byte is one column; bit 0 is the top row and bit 6 the bottom
 * row. Characters without a glyph map to the '?' glyph.
 *
 * This lets callers that need their own drawing (clipping, alpha,
 * letter spacing) share the bootloader font.
 */
const UINT8 *GraphicsGlyphColumns(CHAR16 Character)
{
    return FindGlyph(Character)->Columns;
}
