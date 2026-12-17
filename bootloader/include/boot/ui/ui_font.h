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

#ifndef BOOT_UI_FONT_H
#define BOOT_UI_FONT_H

#include <uefi/efi_types.h>

/*
 * Signed distance field font used by the boot menu.
 *
 * Every glyph is a small 8-bit field: 128 lies on the glyph outline,
 * 255 is Spread texels inside it and 0 is Spread texels outside it.
 * The renderer samples the field at any pixel size and turns the
 * distance into anti-aliased coverage.
 *
 * Advances and kerning are stored in 1/UI_FONT_UPM em.
 * The tables are produced by tools/gen_ui_font.py.
 */

#define UI_FONT_UPM 2048

typedef enum {
    UI_FONT_TEXT = 0,       /* Inter Medium, labels and small text   */
    UI_FONT_DISPLAY = 1     /* Inter Display SemiBold, the wordmark  */
} UI_FONT_ID;

typedef struct {
    UINT16 Code;            /* UTF-16 code unit                      */
    UINT16 Adv;             /* advance, 1/UI_FONT_UPM em             */
    UINT32 Off;             /* offset of the field in Pixels         */
    UINT8 W, H;             /* field size in texels                  */
    signed char BX;         /* left edge, texels right of the origin */
    signed char BY;         /* top edge, texels above the baseline   */
} UI_FONT_GLYPH;

typedef struct {
    UINT16 Key;             /* (index of left glyph << 8) | right    */
    INT16 Val;              /* kerning, 1/UI_FONT_UPM em             */
} UI_FONT_KERN;

typedef struct {
    UINT32 Em;              /* texels per em in the stored fields    */
    UINT32 Spread;          /* distance range stored, in texels      */
    UINT32 Cap;             /* cap height, 1/UI_FONT_UPM em          */
    UINT32 GlyphCount;
    const UI_FONT_GLYPH *Glyphs;    /* sorted by Code                */
    const UINT8 *Pixels;
    UINT32 KernCount;
    const UI_FONT_KERN *Kern;       /* sorted by Key                 */
} UI_FONT_FACE;

#endif
