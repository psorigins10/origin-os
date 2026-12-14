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

#include <boot/ui/ui_graphics.h>
#include <graphics/graphics.h>
#include <boot/boot_tunables&types.h>

static UINTN GetStringLength(const CHAR16 *Text)
{
    UINTN Length = 0;

    if (Text == NULL) {
        return 0;
    }

    while (Text[Length] != L'\0') {
        Length++;
    }

    return Length;
}

static UINT32 UiISqrt(UINT32 N)
{
    UINT32 Result = 0;
    UINT32 Bit = 1u << 30;

    while (Bit > N) {
        Bit >>= 2;
    }

    while (Bit != 0) {
        if (N >= Result + Bit) {
            N -= Result + Bit;
            Result = (Result >> 1) + Bit;
        }
        else {
            Result >>= 1;
        }

        Bit >>= 2;
    }

    return Result;
}

/* Blend A -> B, T = 0..255 (0 gives A, 255 gives B). */

static UINT32 UiBlend(UINT32 A, UINT32 B, UINT32 T)
{
    if (T == 0) {
        return A;
    }

    if (T >= 255) {
        return B;
    }

    UINT32 Ar = (A >> 16) & 0xFF;
    UINT32 Ag = (A >> 8) & 0xFF;
    UINT32 Ab = A & 0xFF;

    UINT32 Br = (B >> 16) & 0xFF;
    UINT32 Bg = (B >> 8) & 0xFF;
    UINT32 Bb = B & 0xFF;

    UINT32 R = (Ar * (255 - T) + Br * T) / 255;
    UINT32 G = (Ag * (255 - T) + Bg * T) / 255;
    UINT32 Bl = (Ab * (255 - T) + Bb * T) / 255;

    return (R << 16) | (G << 8) | Bl;
}

void UiShadowFree(UI_STATE *U)
{
    if (U->Buf != NULL) {
        U->ST->BootServices->FreePool(U->Buf);
        U->Buf = NULL;
    }

    if (U->Front != NULL) {
        U->ST->BootServices->FreePool(U->Front);
        U->Front = NULL;
    }

    U->BufW = 0;
    U->BufH = 0;
    U->Shadow = FALSE;
}

void UiShadowInit(UI_STATE *U)
{
    U->Shadow = FALSE;
    U->DirtyCount = 0;

    if (U->ShadowDisabled) {
        return;
    }

    UINT32 Fmt = (UINT32)U->Gop->Mode->Info->PixelFormat;

    /* 0 = RGBX, 1 = BGRX. Anything else: stay in direct mode. */

    if (
        (Fmt != 0 && Fmt != 1) ||
        U->Gop->Mode->FrameBufferBase == 0
    ) {
        U->ShadowDisabled = TRUE;
        return;
    }

    U->SwapRB = (Fmt == 0);

    UINT32 W = U->Gop->Mode->Info->HorizontalResolution;
    UINT32 H = U->Gop->Mode->Info->VerticalResolution;

    /* The mode may have changed while another application ran. */

    if (U->Buf != NULL && (U->BufW != W || U->BufH != H)) {
        UiShadowFree(U);
    }

    if (U->Buf == NULL) {

        VOID *Memory = NULL;

        if (
            U->ST->BootServices->AllocatePool(
                EfiBootServicesData, (UINTN)W * H * 4, &Memory
            ) != EFI_SUCCESS || Memory == NULL
        ) {
            U->ShadowDisabled = TRUE;
            return;
        }

        U->Buf = (UINT32 *)Memory;
        U->BufW = W;
        U->BufH = H;

        Memory = NULL;

        if (
            U->ST->BootServices->AllocatePool(
                EfiBootServicesData, (UINTN)W * H * 4, &Memory
            ) != EFI_SUCCESS || Memory == NULL
        ) {
            U->ShadowDisabled = TRUE;
            UiShadowFree(U);
            return;
        }

        U->Front = (UINT32 *)Memory;
    }

    /* The screen was just cleared to black: Front mirrors that. */

    for (UINTN i = 0; i < (UINTN)W * H; i++) {
        U->Front[i] = 0;
    }

    U->Shadow = TRUE;
}

void UiMark(UI_STATE *U, UINT32 X0, UINT32 Y0, UINT32 X1, UINT32 Y1)
{
    if (!U->Shadow || X0 >= X1 || Y0 >= Y1) {
        return;
    }

    if (X1 > U->BufW) {
        X1 = U->BufW;
    }

    if (Y1 > U->BufH) {
        Y1 = U->BufH;
    }

    if (X0 >= X1 || Y0 >= Y1) {
        return;
    }

    /* Already covered by an existing rectangle? */

    for (UINT32 i = 0; i < U->DirtyCount; i++) {

        UI_RECT *R = &U->Dirty[i];

        if (X0 >= R->X0 && Y0 >= R->Y0 && X1 <= R->X1 && Y1 <= R->Y1) {
            return;
        }
    }

    if (U->DirtyCount >= UI_MAX_DIRTY) {

        /* Too many: collapse everything into one rectangle. */

        UI_RECT *R = &U->Dirty[0];

        for (UINT32 i = 1; i < U->DirtyCount; i++) {

            if (U->Dirty[i].X0 < R->X0) R->X0 = U->Dirty[i].X0;
            if (U->Dirty[i].Y0 < R->Y0) R->Y0 = U->Dirty[i].Y0;
            if (U->Dirty[i].X1 > R->X1) R->X1 = U->Dirty[i].X1;
            if (U->Dirty[i].Y1 > R->Y1) R->Y1 = U->Dirty[i].Y1;
        }

        if (X0 < R->X0) R->X0 = X0;
        if (Y0 < R->Y0) R->Y0 = Y0;
        if (X1 > R->X1) R->X1 = X1;
        if (Y1 > R->Y1) R->Y1 = Y1;

        U->DirtyCount = 1;
        return;
    }

    U->Dirty[U->DirtyCount].X0 = X0;
    U->Dirty[U->DirtyCount].Y0 = Y0;
    U->Dirty[U->DirtyCount].X1 = X1;
    U->Dirty[U->DirtyCount].Y1 = Y1;
    U->DirtyCount++;
}

static UINT32 UiConv(UINT32 P, BOOLEAN Swap)
{
    if (!Swap) {
        return P;
    }

    return ((P & 0xFF) << 16) | (P & 0xFF00) | ((P >> 16) & 0xFF);
}

/*
 * Copy dirty rectangles into the real framebuffer.
 *
 * Real framebuffers are slow to write (often uncached or write
 * combined), so only pixels that differ from what is already on screen
 * are written, in 64-bit chunks. Reads come from the RAM copy (Front),
 * never from the framebuffer.
 */
void UiFlush(UI_STATE *U)
{
    if (!U->Shadow) {
        U->DirtyCount = 0;
        return;
    }

    UINT32 *Fb = (UINT32 *)(UINTN)U->Gop->Mode->FrameBufferBase;
    UINTN Stride = (UINTN)U->Gop->Mode->Info->PixelsPerScanLine;
    BOOLEAN Swap = U->SwapRB;
    BOOLEAN Wide = ((Stride & 1) == 0) && (((UINTN)Fb & 7) == 0);

    for (UINT32 i = 0; i < U->DirtyCount; i++) {

        UI_RECT *R = &U->Dirty[i];

        for (UINT32 y = R->Y0; y < R->Y1; y++) {

            const UINT32 *Src = U->Buf + (UINTN)y * U->BufW;
            UINT32 *Fr = U->Front + (UINTN)y * U->BufW;

            UINT32 a = R->X0;
            UINT32 b = R->X1;

            while (a < b && Src[a] == Fr[a]) {
                a++;
            }

            if (a == b) {
                continue;
            }

            while (b > a && Src[b - 1] == Fr[b - 1]) {
                b--;
            }

            volatile UINT32 *Dst = Fb + (UINTN)y * Stride;
            UINT32 x = a;

            if (Wide) {

                if (x & 1) {
                    x--;
                }

                if ((b & 1) && b < U->BufW) {
                    b++;
                }

                volatile UINT64 *D64 = (volatile UINT64 *)Dst;

                for (; x + 1 < b; x += 2) {

                    UINT32 P0 = Src[x];
                    UINT32 P1 = Src[x + 1];

                    D64[x >> 1] =
                        ((UINT64)UiConv(P1, Swap) << 32) |
                        (UINT64)UiConv(P0, Swap);

                    Fr[x] = P0;
                    Fr[x + 1] = P1;
                }
            }

            for (; x < b; x++) {
                Dst[x] = UiConv(Src[x], Swap);
                Fr[x] = Src[x];
            }
        }
    }

    U->DirtyCount = 0;
}

/* ------------------------------------------------------------------ */
/* Drawing primitives (all clipped to U->Clip)                         */
/* ------------------------------------------------------------------ */

void UiSetClip(UI_STATE *U, const UI_RECT *R)
{
    U->Clip.X0 = R->X0;
    U->Clip.Y0 = R->Y0;
    U->Clip.X1 = R->X1 > U->L.W ? U->L.W : R->X1;
    U->Clip.Y1 = R->Y1 > U->L.H ? U->L.H : R->Y1;
}

BOOLEAN UiTouches(const UI_STATE *U, const UI_RECT *R)
{
    return R->X0 < U->Clip.X1 && R->X1 > U->Clip.X0 &&
           R->Y0 < U->Clip.Y1 && R->Y1 > U->Clip.Y0;
}

void UiIntersectClip(UI_STATE *U, const UI_RECT *R)
{
    if (R->X0 > U->Clip.X0) U->Clip.X0 = R->X0;
    if (R->Y0 > U->Clip.Y0) U->Clip.Y0 = R->Y0;
    if (R->X1 < U->Clip.X1) U->Clip.X1 = R->X1;
    if (R->Y1 < U->Clip.Y1) U->Clip.Y1 = R->Y1;
}

void UiRect(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    UINT32 W,
    UINT32 H,
    UINT32 Color
)
{
    UINT32 X1 = X + W;
    UINT32 Y1 = Y + H;

    if (X < U->Clip.X0) X = U->Clip.X0;
    if (Y < U->Clip.Y0) Y = U->Clip.Y0;
    if (X1 > U->Clip.X1) X1 = U->Clip.X1;
    if (Y1 > U->Clip.Y1) Y1 = U->Clip.Y1;

    if (X >= X1 || Y >= Y1) {
        return;
    }

    if (U->Shadow) {

        UINT32 *Row = U->Buf + (UINTN)Y * U->BufW + X;

        for (UINT32 j = Y; j < Y1; j++) {

            for (UINT32 i = 0; i < X1 - X; i++) {
                Row[i] = Color;
            }

            Row += U->BufW;
        }

        return;
    }

    GraphicsFillRect(U->Gop, X, Y, X1 - X, Y1 - Y, Color);
}

/* Background colour at a given screen row. */

static UINT32 UiBgAt(const UI_STATE *U, UINT32 Y)
{
    UINT32 Den = U->L.H > 1 ? U->L.H - 1 : 1;

    if (Y > Den) {
        Y = Den;
    }

    return UiBlend(COL_BG_TOP, COL_BG_BOTTOM, Y * 255 / Den);
}

void UiFillBackground(UI_STATE *U)
{
    for (UINT32 y = U->Clip.Y0; y < U->Clip.Y1; y++) {
        UiRect(U, U->Clip.X0, y, U->Clip.X1 - U->Clip.X0, 1, UiBgAt(U, y));
    }
}

/*
 * Foreground colour: Color at opacity Alpha (0..255), also scaled by
 * the global Master brightness, composited over the background at Y.
 */
UINT32 UiFg(UI_STATE *U, UINT32 Color, UINT32 Alpha, UINT32 Y)
{
    UINT32 A = Alpha * U->Master / 255;

    if (A >= 255) {
        return Color;
    }

    return UiBlend(UiBgAt(U, Y), Color, A);
}

/* Horizontal inset of a rounded corner at a given row (0 = outermost). */

static UINT32 UiRoundInset(UINT32 R, UINT32 Row)
{
    UINT32 Dy2 = 2 * (R - Row) - 1;
    UINT32 R2 = 2 * R;
    UINT32 Dx2 = UiISqrt(R2 * R2 - Dy2 * Dy2);
    UINT32 Half = (Dx2 + 1) / 2;

    return Half >= R ? 0 : R - Half;
}

void UiRoundRect(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    UINT32 W,
    UINT32 H,
    UINT32 R,
    UINT32 Color
)
{
    if (W == 0 || H == 0) {
        return;
    }

    if (R * 2 > W) {
        R = W / 2;
    }

    if (R * 2 > H) {
        R = H / 2;
    }

    if (R == 0) {
        UiRect(U, X, Y, W, H, Color);
        return;
    }

    UiRect(U, X, Y + R, W, H - 2 * R, Color);

    UINT32 i = 0;

    while (i < R) {

        UINT32 Inset = UiRoundInset(R, i);
        UINT32 j = i + 1;

        while (j < R && UiRoundInset(R, j) == Inset) {
            j++;
        }

        UINT32 Rows = j - i;

        UiRect(U, X + Inset, Y + i, W - 2 * Inset, Rows, Color);
        UiRect(U, X + Inset, Y + H - j, W - 2 * Inset, Rows, Color);

        i = j;
    }
}

/* ------------------------------------------------------------------ */
/* Text                                                                */
/* ------------------------------------------------------------------ */

/* Visible width of N characters (no trailing gap). */

UINT32 UiCharsWidth(UINTN N, UINT32 Scale, UINT32 Track)
{
    if (N == 0) {
        return 0;
    }

    return (UINT32)N * (6 * Scale + Track) - Scale - Track;
}

UINT32 UiTextWidth(const CHAR16 *Text, UINT32 Scale, UINT32 Track)
{
    return UiCharsWidth(GetStringLength(Text), Scale, Track);
}

static void UiGlyph(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    CHAR16 Ch,
    UINT32 Scale,
    UINT32 Color
)
{
    if (Ch >= L'a' && Ch <= L'z') {
        Ch = (CHAR16)(Ch - (L'a' - L'A'));
    }

    if (Ch == L' ') {
        return;
    }

    /* Whole glyph outside the clip: skip. */

    if (
        X >= U->Clip.X1 || X + 5 * Scale <= U->Clip.X0 ||
        Y >= U->Clip.Y1 || Y + 7 * Scale <= U->Clip.Y0
    ) {
        return;
    }

    const UINT8 *Cols = GraphicsGlyphColumns(Ch);

    for (UINT32 c = 0; c < 5; c++) {

        UINT32 Bits = Cols[c];
        UINT32 Row = 0;

        while (Row < 7) {

            if (!(Bits & (1u << Row))) {
                Row++;
                continue;
            }

            UINT32 Start = Row;

            while (Row < 7 && (Bits & (1u << Row))) {
                Row++;
            }

            UiRect(
                U,
                X + c * Scale,
                Y + Start * Scale,
                Scale,
                (Row - Start) * Scale,
                Color
            );
        }
    }
}

/*
 * Draw Text with letter spacing. Text wider than MaxW is cut and ends
 * in "...". Color is the final colour (already composited).
 */
void UiText(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *Text,
    UINT32 Scale,
    UINT32 Track,
    UINT32 Color,
    UINT32 MaxW
)
{
    if (Text == NULL) {
        return;
    }

    UINTN Len = GetStringLength(Text);
    UINT32 Adv = 6 * Scale + Track;

    UINTN Fit = (MaxW + Scale + Track) / Adv;
    BOOLEAN Cut = FALSE;

    if (Fit == 0) {
        return;
    }

    if (Len > Fit) {
        Cut = TRUE;
        Len = Fit;
    }

    for (UINTN i = 0; i < Len; i++) {

        CHAR16 Ch = Text[i];

        if (Cut && Fit > 4 && i + 3 >= Len) {
            Ch = L'.';
        }

        UiGlyph(U, X + (UINT32)i * Adv, Y, Ch, Scale, Color);
    }
}

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

