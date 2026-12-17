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
#include <boot/ui/ui_font_data.h>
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

/*
 * Text is drawn from signed distance field glyphs (see ui_font.h).
 *
 * Pen positions are kept in Q6 (1/64 pixel) so letter spacing and
 * kerning stay exact at every size, and each glyph is sampled at its
 * true sub-pixel position.  Everything is integer math.
 *
 * Y passed to UiText is the top of the capital letters; descenders
 * hang below the baseline.
 */

static const UI_FONT_FACE *UiFace(UI_FONT_ID F)
{
    return F == UI_FONT_DISPLAY ? &UiFaceDisplay : &UiFaceText;
}

static BOOLEAN UiGlyphIndex(
    const UI_FONT_FACE *Face,
    CHAR16 Ch,
    UINT32 *Index
)
{
    UINT32 Lo = 0;
    UINT32 Hi = Face->GlyphCount;

    while (Lo < Hi) {

        UINT32 Mid = (Lo + Hi) / 2;
        CHAR16 Code = Face->Glyphs[Mid].Code;

        if (Code == Ch) {
            *Index = Mid;
            return TRUE;
        }

        if (Code < Ch) {
            Lo = Mid + 1;
        }
        else {
            Hi = Mid;
        }
    }

    return FALSE;
}

/* Glyph for a character: exact, then upper case, then '?'. */

static UINT32 UiLookup(const UI_FONT_FACE *Face, CHAR16 Ch)
{
    UINT32 Index = 0;

    if (UiGlyphIndex(Face, Ch, &Index)) {
        return Index;
    }

    if (Ch >= L'a' && Ch <= L'z') {
        if (UiGlyphIndex(Face, (CHAR16)(Ch - (L'a' - L'A')), &Index)) {
            return Index;
        }
    }

    if (UiGlyphIndex(Face, L'?', &Index)) {
        return Index;
    }

    return 0;
}

static INT32 UiKern(const UI_FONT_FACE *Face, UINT32 A, UINT32 B)
{
    UINT32 Key = (A << 8) | B;
    UINT32 Lo = 0;
    UINT32 Hi = Face->KernCount;

    while (Lo < Hi) {

        UINT32 Mid = (Lo + Hi) / 2;
        UINT32 K = Face->Kern[Mid].Key;

        if (K == Key) {
            return Face->Kern[Mid].Val;
        }

        if (K < Key) {
            Lo = Mid + 1;
        }
        else {
            Hi = Mid;
        }
    }

    return 0;
}

/* Font units -> Q6 pixels at size Px, rounded to nearest. */

static INT32 UiUnitsQ6(INT32 Units, UINT32 Px)
{
    INT32 V = Units * (INT32)Px;

    return (V >= 0 ? V + (UI_FONT_UPM / 128) : V - (UI_FONT_UPM / 128))
        / (UI_FONT_UPM / 64);
}

UINT32 UiFontCap(UI_FONT_ID F, UINT32 Px)
{
    return (UiFace(F)->Cap * Px + UI_FONT_UPM / 2) / UI_FONT_UPM;
}

/* Pen travel of Len characters in Q6, tracking included after each. */

static INT32 UiMeasureQ6(
    const UI_FONT_FACE *Face,
    const CHAR16 *Text,
    UINTN Len,
    UINT32 Px,
    INT32 TrackQ6
)
{
    INT32 Pen = 0;
    UINT32 Prev = 0;

    for (UINTN i = 0; i < Len; i++) {

        UINT32 G = UiLookup(Face, Text[i]);

        if (i > 0) {
            Pen += UiUnitsQ6(UiKern(Face, Prev, G), Px);
        }

        Pen += UiUnitsQ6(Face->Glyphs[G].Adv, Px) + TrackQ6;
        Prev = G;
    }

    return Pen;
}

/* Full pen advance in pixels (trailing spaces and tracking count). */

UINT32 UiTextAdvance(
    UI_FONT_ID F,
    const CHAR16 *Text,
    UINT32 Px,
    UINT32 Track
)
{
    INT32 Q6 = UiMeasureQ6(
        UiFace(F), Text, GetStringLength(Text), Px, (INT32)Track * 64
    );

    return Q6 > 0 ? (UINT32)((Q6 + 32) >> 6) : 0;
}

/* Width of the text without the tracking after the last character. */

UINT32 UiTextWidth(
    UI_FONT_ID F,
    const CHAR16 *Text,
    UINT32 Px,
    UINT32 Track
)
{
    UINTN Len = GetStringLength(Text);

    if (Len == 0) {
        return 0;
    }

    INT32 Q6 = UiMeasureQ6(
        UiFace(F), Text, Len, Px, (INT32)Track * 64
    ) - (INT32)Track * 64;

    return Q6 > 0 ? (UINT32)((Q6 + 32) >> 6) : 0;
}

/*
 * Light text on a dark background looks thin when coverage is blended
 * linearly, so coverage is lifted slightly: c' = c^(3/4).  The curve is
 * built once, with integer square roots only.
 */

static UINT8 UiCovCurve[256];
static BOOLEAN UiCovReady = FALSE;

static void UiCovInit(void)
{
    for (UINT32 i = 0; i < 256; i++) {

        UINT32 X = i * 16384 / 255;             /* Q14, 0..1          */
        UINT32 R2 = UiISqrt(X << 14);           /* x^(1/2), Q14       */
        UINT32 R4 = UiISqrt(R2 << 14);          /* x^(1/4), Q14       */
        UINT32 V = ((R2 * R4) >> 14) * 255 >> 14;   /* x^(3/4) * 255  */

        UiCovCurve[i] = (UINT8)(V > 255 ? 255 : V);
    }

    UiCovCurve[0] = 0;
    UiCovCurve[255] = 255;
    UiCovReady = TRUE;
}

static UINT32 UiTexel(
    const UI_FONT_GLYPH *G,
    const UINT8 *Pix,
    INT32 X,
    INT32 Y
)
{
    if (X < 0 || Y < 0 || X >= (INT32)G->W || Y >= (INT32)G->H) {
        return 0;
    }

    return Pix[(UINTN)Y * G->W + (UINTN)X];
}

/*
 * Draw one glyph.  PenQ6 is the pen x in 1/64 pixel, Base the baseline
 * row, Gain converts field distance into coverage.
 */

static void UiGlyphSdf(
    UI_STATE *U,
    const UI_FONT_FACE *Face,
    const UI_FONT_GLYPH *G,
    INT32 PenQ6,
    INT32 Base,
    UINT32 Px,
    UINT32 Gain,
    UINT32 Color
)
{
    if (G->W == 0 || G->H == 0) {
        return;
    }

    const UINT8 *Pix = Face->Pixels + G->Off;
    INT32 Em = (INT32)Face->Em;
    INT32 Inv = (INT32)(((UINT32)Em << 16) / Px);

    /* Destination box, one pixel larger than needed on every side. */

    INT32 Left = PenQ6 + (G->BX * (INT32)Px * 64) / Em;
    INT32 Right = PenQ6 + ((G->BX + (INT32)G->W) * (INT32)Px * 64) / Em;

    INT32 X0 = (Left >> 6) - 1;
    INT32 X1 = ((Right + 63) >> 6) + 1;
    INT32 Y0 = Base - (G->BY * (INT32)Px) / Em - 1;
    INT32 Y1 = Base + (((INT32)G->H - G->BY) * (INT32)Px) / Em + 2;

    if (X0 < (INT32)U->Clip.X0) X0 = (INT32)U->Clip.X0;
    if (Y0 < (INT32)U->Clip.Y0) Y0 = (INT32)U->Clip.Y0;
    if (X1 > (INT32)U->Clip.X1) X1 = (INT32)U->Clip.X1;
    if (Y1 > (INT32)U->Clip.Y1) Y1 = (INT32)U->Clip.Y1;

    if (X0 >= X1 || Y0 >= Y1) {
        return;
    }

    /* Field x at the centre of the first pixel, Q16 texels. */

    INT32 Ux0 =
        (INT32)((((long long)((X0 << 6) + 32 - PenQ6)) * Inv) >> 6)
        - ((INT32)G->BX << 16) - 32768;

    UINT32 Cr = (Color >> 16) & 0xFF;
    UINT32 Cg = (Color >> 8) & 0xFF;
    UINT32 Cb = Color & 0xFF;

    for (INT32 y = Y0; y < Y1; y++) {

        /* Field row at the centre of this pixel row, Q16 texels. */

        INT32 V =
            ((INT32)G->BY << 16)
            + (((2 * (y - Base) + 1) * Inv) >> 1) - 32768;

        INT32 Iv = V >> 16;
        UINT32 Fv = (UINT32)(V >> 8) & 255;

        if (Iv + 1 < 0 || Iv >= (INT32)G->H) {
            continue;
        }

        INT32 Ux = Ux0;
        INT32 RunStart = -1;

        UINT32 *Dst = U->Shadow
            ? U->Buf + (UINTN)y * U->BufW
            : NULL;

        for (INT32 x = X0; x < X1; x++, Ux += Inv) {

            INT32 Iu = Ux >> 16;
            UINT32 Fu = (UINT32)(Ux >> 8) & 255;

            UINT32 A = UiTexel(G, Pix, Iu, Iv);
            UINT32 B = UiTexel(G, Pix, Iu + 1, Iv);
            UINT32 C = UiTexel(G, Pix, Iu, Iv + 1);
            UINT32 D = UiTexel(G, Pix, Iu + 1, Iv + 1);

            UINT32 Top = A * (256 - Fu) + B * Fu;
            UINT32 Bot = C * (256 - Fu) + D * Fu;
            UINT32 Val = (Top * (256 - Fv) + Bot * Fv) >> 16;

            INT32 Cov = 128 + (((INT32)Val - 128) * (INT32)Gain >> 8);

            if (Cov < 0) Cov = 0;
            if (Cov > 255) Cov = 255;

            Cov = UiCovCurve[Cov];

            if (Dst != NULL) {

                if (Cov == 0) {
                    continue;
                }

                if (Cov == 255) {
                    Dst[x] = Color;
                    continue;
                }

                UINT32 P = Dst[x];
                UINT32 Inverse = 255 - (UINT32)Cov;

                UINT32 R = (((P >> 16) & 0xFF) * Inverse + Cr * (UINT32)Cov + 127) / 255;
                UINT32 Gr = (((P >> 8) & 0xFF) * Inverse + Cg * (UINT32)Cov + 127) / 255;
                UINT32 Bl = ((P & 0xFF) * Inverse + Cb * (UINT32)Cov + 127) / 255;

                Dst[x] = (R << 16) | (Gr << 8) | Bl;
                continue;
            }

            /*
             * Direct framebuffer mode cannot read pixels back, so the
             * glyph is drawn without anti-aliasing: runs of pixels that
             * are at least half covered.
             */

            if (Cov >= 128) {
                if (RunStart < 0) {
                    RunStart = x;
                }
            }
            else if (RunStart >= 0) {
                UiRect(U, (UINT32)RunStart, (UINT32)y,
                       (UINT32)(x - RunStart), 1, Color);
                RunStart = -1;
            }
        }

        if (RunStart >= 0) {
            UiRect(U, (UINT32)RunStart, (UINT32)y,
                   (UINT32)(X1 - RunStart), 1, Color);
        }
    }
}

/* Draw Len characters from Text, advancing *PenQ6. */

static void UiDrawRun(
    UI_STATE *U,
    const UI_FONT_FACE *Face,
    const CHAR16 *Text,
    UINTN Len,
    INT32 *PenQ6,
    INT32 Base,
    UINT32 Px,
    INT32 TrackQ6,
    UINT32 Color
)
{
    /* Field distance -> coverage: one pixel wide ramp at the outline. */

    UINT32 Gain =
        (255 * Face->Spread * Px * 256) / (127 * Face->Em);

    UINT32 Prev = 0;

    for (UINTN i = 0; i < Len; i++) {

        UINT32 G = UiLookup(Face, Text[i]);

        if (i > 0) {
            *PenQ6 += UiUnitsQ6(UiKern(Face, Prev, G), Px);
        }

        UiGlyphSdf(U, Face, &Face->Glyphs[G], *PenQ6, Base, Px, Gain, Color);

        *PenQ6 += UiUnitsQ6(Face->Glyphs[G].Adv, Px) + TrackQ6;
        Prev = G;
    }
}

/*
 * Draw Text at size Px (em height in pixels) with Track extra pixels
 * between characters.  Text wider than MaxW is cut and ends in "...".
 * Color is the final colour (already composited).
 */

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
)
{
    if (Text == NULL || Px == 0) {
        return;
    }

    if (!UiCovReady) {
        UiCovInit();
    }

    const UI_FONT_FACE *Face = UiFace(F);
    UINTN Len = GetStringLength(Text);
    INT32 TrackQ6 = (INT32)Track * 64;
    INT32 Base = (INT32)Y + (INT32)UiFontCap(F, Px);
    INT32 Pen = (INT32)X * 64;

    INT32 Limit = (INT32)MaxW * 64;
    INT32 Total = UiMeasureQ6(Face, Text, Len, Px, TrackQ6) - TrackQ6;

    if (Total <= Limit) {
        UiDrawRun(U, Face, Text, Len, &Pen, Base, Px, TrackQ6, Color);
        return;
    }

    /* Too wide: keep the longest prefix that leaves room for "...". */

    static const CHAR16 Dots[] = { L'.', L'.', L'.', 0 };

    INT32 DotsW = UiMeasureQ6(Face, Dots, 3, Px, TrackQ6) - TrackQ6;
    UINTN Keep = 0;

    for (UINTN n = 1; n <= Len; n++) {

        INT32 W = UiMeasureQ6(Face, Text, n, Px, TrackQ6) + DotsW;

        if (W > Limit) {
            break;
        }

        Keep = n;
    }

    if (Keep == 0 && DotsW > Limit) {
        return;
    }

    UiDrawRun(U, Face, Text, Keep, &Pen, Base, Px, TrackQ6, Color);
    UiDrawRun(U, Face, Dots, 3, &Pen, Base, Px, TrackQ6, Color);
}

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

