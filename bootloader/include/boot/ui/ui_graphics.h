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

#ifndef BOOT_UI_GRAPHICS_H
#define BOOT_UI_GRAPHICS_H

#include <boot/boot_tunables&types.h>
#include <boot/ui/ui_font.h>

/*
 * Manage the UI framebuffer shadow buffer and dirty-region output.
 *
 * UiShadowInit prepares the drawing buffers. UiShadowFree releases them.
 * UiFlush copies pending drawing changes to the UEFI framebuffer.
 */
void UiShadowInit(UI_STATE *U);
void UiShadowFree(UI_STATE *U);
void UiFlush(UI_STATE *U);

/*
 * Provide the drawing operations used by the boot-menu scene renderer.
 */
void UiMark(UI_STATE *U, UINT32 X0, UINT32 Y0, UINT32 X1, UINT32 Y1);
void UiRect(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    UINT32 W,
    UINT32 H,
    UINT32 Color
);
void UiSetClip(UI_STATE *U, const UI_RECT *R);
BOOLEAN UiTouches(const UI_STATE *U, const UI_RECT *R);
void UiIntersectClip(UI_STATE *U, const UI_RECT *R);
void UiFillBackground(UI_STATE *U);
UINT32 UiFg(UI_STATE *U, UINT32 Color, UINT32 Alpha, UINT32 Y);
void UiRoundRect(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    UINT32 W,
    UINT32 H,
    UINT32 Radius,
    UINT32 Color
);

/*
 * Text uses the signed distance field fonts in ui_font.h.
 *
 * Px is the em height in pixels, Track the extra space after every
 * character in pixels. UiText takes Y as the top of the capital
 * letters; UiFontCap gives the height of those capitals. UiTextWidth
 * is the visible width, UiTextAdvance the full pen travel (trailing
 * spaces and tracking included) for placing text that follows.
 */
UINT32 UiFontCap(UI_FONT_ID F, UINT32 Px);
UINT32 UiTextWidth(
    UI_FONT_ID F,
    const CHAR16 *Text,
    UINT32 Px,
    UINT32 Track
);
UINT32 UiTextAdvance(
    UI_FONT_ID F,
    const CHAR16 *Text,
    UINT32 Px,
    UINT32 Track
);
void UiText(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *Text,
    UI_FONT_ID F,
    UINT32 Px,
    UINT32 Track,
    UINT32 Color,
    UINT32 MaxW
);

#endif
