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

/*
 * ORIGIN boot menu.
 *
 * Design: one centered column. A wordmark, a short list of choices, a
 * one-line description of the highlighted choice, and a quiet footer.
 * Motion is limited to a short fade-in, a highlight that glides to the
 * selected row, and a cross-fade of the description.
 *
 * How it stays smooth:
 *
 *   - Everything is drawn into a RAM back buffer. A second RAM copy
 *     (Front) mirrors what is on screen, so a flush writes only the
 *     pixels that really changed. The framebuffer is never read.
 *
 *   - Only the regions that changed are redrawn: the list while it
 *     animates, the description while it fades. When nothing moves,
 *     nothing is drawn.
 *
 *   - Animation is driven by a real clock (TSC calibrated once against
 *     Stall), not by counting frames. A slow frame therefore makes the
 *     next step larger instead of making the motion run late.
 *
 *   - The loop sleeps in WaitForEvent on the key event (and the 60 Hz
 *     frame timer only while something animates). A key press wakes it
 *     at once; an idle menu uses no CPU.
 */

#include <boot/boot_menu.h>
#include <boot/boot_action.h>
#include <boot/boot_discovery.h>
#include <graphics/graphics.h>
#include <origin/boot/boot_info.h>

/* ------------------------------------------------------------------ */
/* Tunables                                                            */
/* ------------------------------------------------------------------ */

#define UI_VERSION_TEXT    L"ORIGIN BOOT 0.2"

#define UI_FRAME_US        16667     /* frame period (60 Hz)              */
#define UI_FRAME_MAX_US    50000     /* longest step one frame may take   */
#define UI_INTRO_US        900000    /* fade-in, everything included      */
#define UI_OUTRO_US        170000    /* fade-out before leaving the menu  */
#define UI_STATUS_US       3500000   /* how long a status line stays      */

#define UI_TAU_HIGHLIGHT   55000     /* highlight glide (us, time const.) */
#define UI_TAU_ROW         60000     /* row brighten / dim                */
#define UI_TAU_SCROLL      70000     /* list scrolling                    */
#define UI_TAU_DESC        85000     /* description cross-fade            */

#define UI_MAX_DIRTY       8         /* dirty rectangles per frame        */

#ifndef TPL_CALLBACK
#define TPL_CALLBACK 8
#endif

/* UEFI scan codes not defined by the input header. */
#define UI_SCAN_HOME       0x05
#define UI_SCAN_END        0x06
#define UI_SCAN_PGUP       0x09
#define UI_SCAN_PGDN       0x0A

/* ------------------------------------------------------------------ */
/* Palette: near-black, one accent                                     */
/* ------------------------------------------------------------------ */

#define COL_BG_TOP         0x00101319
#define COL_BG_BOTTOM      0x00060709

#define COL_TEXT           0x00F3F5F9
#define COL_MUTED          0x00868EA0
#define COL_DIM            0x00535B6D
#define COL_RULE           0x001C212B

#define COL_ROW_FILL       0x00171B25
#define COL_ROW_BORDER     0x00262C3B

#define COL_ACCENT         0x007C93FF

#define COL_OK             0x0072E0A6
#define COL_WARN           0x00F5C451
#define COL_ERR            0x00F47A7A

/* ------------------------------------------------------------------ */
/* Types                                                               */
/* ------------------------------------------------------------------ */

typedef struct {
    UINT32 X0, Y0, X1, Y1;          /* half-open: [X0,X1) x [Y0,Y1) */
} UI_RECT;

typedef struct {
    UINT32 S;                       /* base glyph scale (1..8)           */
    UINT32 SmallS;                  /* footer scale                      */
    UINT32 DescS;                   /* description scale                 */
    UINT32 W, H;

    UINT32 CenterX;

    UINT32 WordY, WordS, WordTrack; /* wordmark                          */
    UINT32 SubY;                    /* "BOOT MANAGER"                    */

    UINT32 ListX, ListW, ListTop, ListH;
    UINT32 RowH, RowGap, Pitch;
    UINTN  Visible;

    UINT32 RuleY, RuleH, DescY;
    UINT32 FootY, FootMargin;

    UI_RECT Word, List, Desc, Foot; /* redraw regions                    */
} UI_LAYOUT;

typedef struct {
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
    EFI_SYSTEM_TABLE *ST;

    /* Back buffer */

    BOOLEAN Shadow;
    BOOLEAN ShadowDisabled;
    BOOLEAN SwapRB;                 /* real framebuffer is RGBX          */
    UINT32 *Buf;                    /* what we draw into                 */
    UINT32 *Front;                  /* copy of what is on screen         */
    UINT32 BufW, BufH;

    UI_RECT Dirty[UI_MAX_DIRTY];
    UINT32 DirtyCount;
    UI_RECT Clip;

    UI_LAYOUT L;

    /* Clock */

    BOOLEAN ClockOk;
    UINT64 TscPerUs;
    UINT64 TscBase;
    UINT64 SoftUs;                  /* fallback clock, one tick per frame */
    UINT64 NowUs;
    UINT64 LastUs;
    UINT64 IntroStartUs;
    BOOLEAN WasIntro;
    BOOLEAN WasAnimating;

    /* Frame pacing */

    EFI_EVENT PaceEvent;

    /* Animated values. "Q8" means value * 256 (fixed point). */

    UINT32 Master;                  /* 0..255, global brightness         */
    INT32  Row[BOOT_MENU_MAX_ENTRIES];  /* Q8 0..255: row emphasis       */
    INT32  HiY, HiYTarget;          /* Q8 pixels, list content space     */
    INT32  Scroll, ScrollTarget;    /* Q8 pixels, list content space     */
    INT32  DescA;                   /* Q8 0..255: description opacity    */

    BOOLEAN ListDirty;
    BOOLEAN DescDirty;

    /* Status line (replaces the description for a few seconds) */

    const CHAR16 *Status;
    UINT32 StatusColor;
    UINT64 StatusUntilUs;
} UI_STATE;

/* Boot mode picked in the menu, read through BootMenuGetBootMode(). */

static UINT32 gBootMode = ORIGIN_BOOT_MODE_NORMAL;

UINT32 BootMenuGetBootMode(void)
{
    return gBootMode;
}

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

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

static void AddMenuEntry(
    BOOT_MENU *Menu,
    const CHAR16 *Name,
    BOOT_ENTRY_TYPE Type
)
{
    if (Menu->Count >= BOOT_MENU_MAX_ENTRIES) {
        return;
    }

    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Count];

    UINTN i = 0;

    while (Name[i] != L'\0' && i < 63) {
        Entry->Name[i] = Name[i];
        i++;
    }

    Entry->Name[i] = L'\0';
    Entry->Path[0] = L'\0';
    Entry->DeviceHandle = NULL;
    Entry->DevicePath = NULL;
    Entry->DevicePathSize = 0;
    Entry->BootNumber = 0;
    Entry->Type = Type;

    Menu->Count++;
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

/* The project type set has no signed 64-bit type. */

typedef long long UI_I64;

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

/* Cubic ease-out, T and result 0..255. */

static UINT32 UiEaseOut(UINT32 T)
{
    if (T >= 255) {
        return 255;
    }

    UINT32 I = 255 - T;

    return 255 - (((I * I) / 255) * I) / 255;
}

/*
 * Move Cur toward Target with an exponential ease. Dt and Tau are in
 * microseconds; Dt / (Dt + Tau) is a cheap stand-in for 1 - e^(-Dt/Tau)
 * that never overshoots, whatever the frame time. Values are Q8.
 */
static INT32 UiApproach(INT32 Cur, INT32 Target, UINT32 DtUs, UINT32 TauUs)
{
    INT32 Diff = Target - Cur;

    if (Diff == 0) {
        return Cur;
    }

    INT32 Abs = Diff < 0 ? -Diff : Diff;

    /* Closer than about 1/10 pixel: finish. */
    if (Abs <= 24) {
        return Target;
    }

    UI_I64 K = ((UI_I64)DtUs * 256) / ((UI_I64)DtUs + (UI_I64)TauUs);
    INT32 Step = (INT32)(((UI_I64)Diff * K) / 256);

    if (Step == 0) {
        Step = Diff > 0 ? 1 : -1;
    }

    return Cur + Step;
}

/* ------------------------------------------------------------------ */
/* Clock                                                               */
/* ------------------------------------------------------------------ */

#ifdef ORIGIN_UI_HOST_TEST
extern UINT64 UiHostNowUs(void);
#endif

#ifndef ORIGIN_UI_HOST_TEST
static UINT64 UiReadTsc(void)
{
    UINT32 Lo;
    UINT32 Hi;

    __asm__ volatile ("rdtsc" : "=a"(Lo), "=d"(Hi));

    return ((UINT64)Hi << 32) | Lo;
}
#endif

/*
 * Calibrate the TSC against the firmware Stall() timer. If the result
 * looks wrong (no TSC, or a clock outside 100 MHz .. 10 GHz) the menu
 * falls back to counting one fixed step per frame.
 */
static void UiClockInit(UI_STATE *U)
{
#ifdef ORIGIN_UI_HOST_TEST
    U->ClockOk = TRUE;
    U->TscPerUs = 1;
    U->TscBase = 0;
#else
    U->ClockOk = FALSE;
    U->TscPerUs = 0;

    UINT64 T0 = UiReadTsc();
    U->ST->BootServices->Stall(10000);
    UINT64 T1 = UiReadTsc();

    if (T1 > T0) {
        UINT64 PerUs = (T1 - T0) / 10000;

        if (PerUs >= 100 && PerUs <= 10000) {
            U->TscPerUs = PerUs;
            U->ClockOk = TRUE;
        }
    }

    U->TscBase = UiReadTsc();
#endif

    U->SoftUs = 0;
    U->NowUs = 0;
    U->LastUs = 0;
}

static UINT64 UiClockRead(UI_STATE *U)
{
#ifdef ORIGIN_UI_HOST_TEST
    (void)U;
    return UiHostNowUs();
#else
    if (U->ClockOk) {
        return (UiReadTsc() - U->TscBase) / U->TscPerUs;
    }

    U->SoftUs += UI_FRAME_US;

    return U->SoftUs;
#endif
}

static void UiClockUpdate(UI_STATE *U)
{
    U->NowUs = UiClockRead(U);
}

/* ------------------------------------------------------------------ */
/* Frame pacing and input                                              */
/* ------------------------------------------------------------------ */

static void UiTimerStart(UI_STATE *U)
{
    U->PaceEvent = NULL;

    EFI_BOOT_SERVICES *BS = U->ST->BootServices;

    if (
        BS->CreateEvent(
            EVT_TIMER, TPL_CALLBACK, NULL, NULL, &U->PaceEvent
        ) != EFI_SUCCESS
    ) {
        U->PaceEvent = NULL;
        return;
    }

    /* SetTimer uses 100 ns units. */

    if (
        BS->SetTimer(
            U->PaceEvent, TimerPeriodic, (UINT64)UI_FRAME_US * 10
        ) != EFI_SUCCESS
    ) {
        BS->CloseEvent(U->PaceEvent);
        U->PaceEvent = NULL;
    }
}

static void UiTimerStop(UI_STATE *U)
{
    if (U->PaceEvent != NULL) {
        U->ST->BootServices->SetTimer(U->PaceEvent, TimerCancel, 0);
        U->ST->BootServices->CloseEvent(U->PaceEvent);
        U->PaceEvent = NULL;
    }
}

/*
 * Sleep until the next frame (while animating) or until a key arrives.
 *
 * Idle: only the key event is waited on, so the CPU sleeps and a key
 * press is handled the moment the firmware reports it.
 */
static void UiWait(UI_STATE *U, BOOLEAN Animating)
{
    EFI_BOOT_SERVICES *BS = U->ST->BootServices;
    EFI_EVENT Events[2];
    UINTN Count = 0;
    UINTN Index = 0;

    EFI_EVENT KeyEvent = U->ST->ConIn != NULL
        ? U->ST->ConIn->WaitForKey
        : NULL;

    if (Animating) {

        if (U->PaceEvent == NULL) {
            /* No timer available: sleep a little and poll. */
            BS->Stall(UI_FRAME_US / 2);
            return;
        }

        Events[Count++] = U->PaceEvent;
    }

    if (KeyEvent != NULL) {
        Events[Count++] = KeyEvent;
    }

    if (Count == 0) {
        BS->Stall(8000);
        return;
    }

    (void)BS->WaitForEvent(Count, Events, &Index);
}

static EFI_STATUS UiPollKey(UI_STATE *U, EFI_INPUT_KEY *Key)
{
    /* Non-blocking: returns EFI_NOT_READY when no key is waiting. */

    return U->ST->ConIn->ReadKeyStroke(U->ST->ConIn, Key);
}

static void UiDrainKeys(UI_STATE *U)
{
    EFI_INPUT_KEY Key;
    UINT32 Count = 0;

    while (Count < 64 && UiPollKey(U, &Key) == EFI_SUCCESS) {
        Count++;
    }
}

/* ------------------------------------------------------------------ */
/* Back buffer                                                         */
/* ------------------------------------------------------------------ */

static void UiShadowFree(UI_STATE *U)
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

static void UiShadowInit(UI_STATE *U)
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

static void UiMark(UI_STATE *U, UINT32 X0, UINT32 Y0, UINT32 X1, UINT32 Y1)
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
static void UiFlush(UI_STATE *U)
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

static void UiSetClip(UI_STATE *U, const UI_RECT *R)
{
    U->Clip.X0 = R->X0;
    U->Clip.Y0 = R->Y0;
    U->Clip.X1 = R->X1 > U->L.W ? U->L.W : R->X1;
    U->Clip.Y1 = R->Y1 > U->L.H ? U->L.H : R->Y1;
}

static BOOLEAN UiTouches(const UI_STATE *U, const UI_RECT *R)
{
    return R->X0 < U->Clip.X1 && R->X1 > U->Clip.X0 &&
           R->Y0 < U->Clip.Y1 && R->Y1 > U->Clip.Y0;
}

static void UiIntersectClip(UI_STATE *U, const UI_RECT *R)
{
    if (R->X0 > U->Clip.X0) U->Clip.X0 = R->X0;
    if (R->Y0 > U->Clip.Y0) U->Clip.Y0 = R->Y0;
    if (R->X1 < U->Clip.X1) U->Clip.X1 = R->X1;
    if (R->Y1 < U->Clip.Y1) U->Clip.Y1 = R->Y1;
}

static void UiRect(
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

static void UiFillBackground(UI_STATE *U)
{
    for (UINT32 y = U->Clip.Y0; y < U->Clip.Y1; y++) {
        UiRect(U, U->Clip.X0, y, U->Clip.X1 - U->Clip.X0, 1, UiBgAt(U, y));
    }
}

/*
 * Foreground colour: Color at opacity Alpha (0..255), also scaled by
 * the global Master brightness, composited over the background at Y.
 */
static UINT32 UiFg(UI_STATE *U, UINT32 Color, UINT32 Alpha, UINT32 Y)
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

static void UiRoundRect(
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

static UINT32 UiCharsWidth(UINTN N, UINT32 Scale, UINT32 Track)
{
    if (N == 0) {
        return 0;
    }

    return (UINT32)N * (6 * Scale + Track) - Scale - Track;
}

static UINT32 UiTextWidth(const CHAR16 *Text, UINT32 Scale, UINT32 Track)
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
static void UiText(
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

static void UiComputeLayout(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;

    UINT32 W = U->Gop->Mode->Info->HorizontalResolution;
    UINT32 H = U->Gop->Mode->Info->VerticalResolution;

    /*
     * Glyph scale: 2 at 720p, 3 at 1080p, 4 at 1440p, 6 at 4K. Narrow
     * screens are limited by width so the column always fits.
     */

    UINT32 S = (H + 239) / 360;
    UINT32 SW = (W + 319) / 640;

    if (SW < S) {
        S = SW;
    }

    if (S < 1) {
        S = 1;
    }

    if (S > 8) {
        S = 8;
    }

    L->S = S;
    L->SmallS = (S + 1) / 2;
    L->DescS = (2 * S + 1) / 3;
    L->W = W;
    L->H = H;
    L->CenterX = W / 2;

    /* Wordmark */

    L->WordS = 2 * S;
    L->WordTrack = 3 * S;

    UINT32 WordH = 7 * L->WordS;
    UINT32 SubGap = 6 * S;
    UINT32 SubH = 7 * L->SmallS;

    /* List */

    L->RowH = 12 * S;
    L->RowGap = 2 * S;
    L->Pitch = L->RowH + L->RowGap;

    L->ListW = 240 * S;

    if (L->ListW > W - 8 * S) {
        L->ListW = W - 8 * S;
    }

    L->ListX = (W - L->ListW) / 2;

    UINT32 GapA = 14 * S;           /* header -> list      */
    UINT32 GapB = 9 * S;            /* list -> rule        */
    UINT32 GapC = 6 * S;            /* rule -> description */
    UINT32 DescH = 7 * L->DescS;

    L->RuleH = (S + 1) / 2;
    L->FootMargin = 9 * S;

    UINT32 FootH = 7 * L->SmallS;

    UINT32 Fixed =
        WordH + SubGap + SubH + GapA + GapB + L->RuleH + GapC + DescH;

    UINT32 Reserved = Fixed + 2 * L->FootMargin + FootH;
    UINT32 Avail = H > Reserved ? H - Reserved : L->Pitch;

    UINTN MaxRows = (Avail + L->RowGap) / L->Pitch;

    if (MaxRows == 0) {
        MaxRows = 1;
    }

    L->Visible = Menu->Count < MaxRows ? Menu->Count : MaxRows;

    if (L->Visible == 0) {
        L->Visible = 1;
    }

    L->ListH = (UINT32)L->Visible * L->Pitch - L->RowGap;

    UINT32 Block = Fixed + L->ListH;

    /* Sit slightly above the optical center. */

    UINT32 Top = H > Block ? (H - Block) * 42 / 100 : 0;

    if (Top < L->FootMargin) {
        Top = L->FootMargin;
    }

    L->WordY = Top;
    L->SubY = L->WordY + WordH + SubGap;
    L->ListTop = L->SubY + SubH + GapA;
    L->RuleY = L->ListTop + L->ListH + GapB;
    L->DescY = L->RuleY + L->RuleH + GapC;
    L->FootY = H - L->FootMargin - FootH;

    /* Redraw regions. Full-width strips where text is centered. */

    L->Word.X0 = 0;
    L->Word.X1 = W;
    L->Word.Y0 = L->WordY > 2 * S ? L->WordY - 2 * S : 0;
    L->Word.Y1 = L->SubY + SubH + 6 * S;

    L->List.X0 = L->ListX;
    L->List.X1 = L->ListX + L->ListW;
    L->List.Y0 = L->ListTop;
    L->List.Y1 = L->ListTop + L->ListH;

    L->Desc.X0 = L->ListX;
    L->Desc.X1 = L->ListX + L->ListW;
    L->Desc.Y0 = L->RuleY;
    L->Desc.Y1 = L->DescY + DescH + 2 * S;

    L->Foot.X0 = 0;
    L->Foot.X1 = W;
    L->Foot.Y0 = L->FootY > 2 * S ? L->FootY - 2 * S : 0;
    L->Foot.Y1 = L->FootY + FootH + 2 * S;
}

/* ------------------------------------------------------------------ */
/* Intro timing                                                        */
/* ------------------------------------------------------------------ */

/* Eased 0..255 progress of an intro step that starts after DelayMs. */

static UINT32 UiIntro(UI_STATE *U, UINT32 DelayMs, UINT32 DurMs)
{
    UINT64 T = U->NowUs - U->IntroStartUs;
    UINT64 Delay = (UINT64)DelayMs * 1000;
    UINT64 Dur = (UINT64)DurMs * 1000;

    if (T <= Delay) {
        return 0;
    }

    T -= Delay;

    if (T >= Dur) {
        return 255;
    }

    return UiEaseOut((UINT32)(T * 255 / Dur));
}

static BOOLEAN UiIntroActive(const UI_STATE *U)
{
    return (U->NowUs - U->IntroStartUs) < UI_INTRO_US;
}

/* ------------------------------------------------------------------ */
/* Entry text                                                          */
/* ------------------------------------------------------------------ */

static const CHAR16 *UiEntryDescription(BOOT_MENU_ENTRY *Entry)
{
    switch (Entry->Type) {
        case BOOT_ENTRY_ORIGIN:
            return L"START THE ORIGIN OS DESKTOP";
        case BOOT_ENTRY_ORIGIN_DEBUG:
            return L"DEVELOPER TERMINAL WITH VERBOSE LOGGING";
        case BOOT_ENTRY_REBOOT:
            return L"RESTART THIS COMPUTER";
        case BOOT_ENTRY_SHUTDOWN:
            return L"POWER OFF THIS COMPUTER";
        case BOOT_ENTRY_FIRMWARE_SETTINGS:
            return L"OPEN THE UEFI FIRMWARE SETTINGS";
        case BOOT_ENTRY_EFI_APPLICATION:
            return Entry->Path[0] != L'\0'
                ? Entry->Path
                : L"UEFI APPLICATION";
        case BOOT_ENTRY_FIRMWARE:
            return L"BOOT ENTRY FROM UEFI FIRMWARE";
        default:
            return L"";
    }
}

/* ------------------------------------------------------------------ */
/* Scene                                                               */
/* ------------------------------------------------------------------ */

static void UiDrawWordmark(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;

    if (!UiTouches(U, &L->Word)) {
        return;
    }

    UINT32 S = L->S;

    /* Wordmark: rises into place while fading in. */

    UINT32 A1 = UiIntro(U, 0, 480);
    UINT32 Y1 = L->WordY + (255 - A1) * 8 * S / 255;

    const CHAR16 *Origin = L"ORIGIN";
    const CHAR16 *Os = L"OS";

    UINT32 WOrigin = UiTextWidth(Origin, L->WordS, L->WordTrack);
    UINT32 WOs = UiTextWidth(Os, L->WordS, L->WordTrack);
    UINT32 Space = 6 * L->WordS + L->WordTrack + 2 * S;
    UINT32 Total = WOrigin + Space + WOs;

    UINT32 X = L->CenterX > Total / 2 ? L->CenterX - Total / 2 : 0;
    UINT32 Mid = Y1 + 3 * L->WordS;

    UiText(
        U, X, Y1, Origin, L->WordS, L->WordTrack,
        UiFg(U, COL_TEXT, A1, Mid), L->W
    );

    UiText(
        U, X + WOrigin + Space, Y1, Os, L->WordS, L->WordTrack,
        UiFg(U, COL_ACCENT, A1, Mid), L->W
    );

    /* Subtitle */

    UINT32 A2 = UiIntro(U, 140, 480);
    UINT32 Y2 = L->SubY + (255 - A2) * 5 * S / 255;

    const CHAR16 *Sub = L"BOOT MANAGER";
    UINT32 Track = 2 * L->SmallS;
    UINT32 SubW = UiTextWidth(Sub, L->SmallS, Track);

    UiText(
        U,
        L->CenterX > SubW / 2 ? L->CenterX - SubW / 2 : 0,
        Y2,
        Sub,
        L->SmallS,
        Track,
        UiFg(U, COL_DIM, A2, Y2),
        L->W
    );
}

static void UiDrawList(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;

    if (!UiTouches(U, &L->List)) {
        return;
    }

    UI_RECT Saved = U->Clip;

    UiIntersectClip(U, &L->List);

    UINT32 S = L->S;
    INT32 ScrollPx = (U->Scroll + 128) / 256;

    /* Selection highlight: fades in after the rows, glides afterwards. */

    {
        UINT32 HiA = UiIntro(U, 260, 320);
        INT32 HiTop = (INT32)L->ListTop + (U->HiY + 128) / 256 - ScrollPx;

        /* The list clip rectangle cuts any part that sticks out. */

        if (
            HiA > 0 &&
            HiTop >= 0 &&
            HiTop + (INT32)L->RowH > (INT32)L->ListTop &&
            HiTop < (INT32)(L->ListTop + L->ListH)
        ) {
            UINT32 B = (S + 1) / 2;
            UINT32 Y = (UINT32)HiTop;
            UINT32 Mid = Y + L->RowH / 2;

            UiRoundRect(
                U, L->ListX, Y, L->ListW, L->RowH, 4 * S,
                UiFg(U, COL_ROW_BORDER, HiA, Mid)
            );

            UiRoundRect(
                U, L->ListX + B, Y + B,
                L->ListW - 2 * B, L->RowH - 2 * B, 4 * S - B,
                UiFg(U, COL_ROW_FILL, HiA, Mid)
            );
        }
    }

    /* Rows */

    for (UINTN i = 0; i < Menu->Count; i++) {

        INT32 Top =
            (INT32)L->ListTop + (INT32)(i * L->Pitch) - ScrollPx;

        INT32 Bottom = Top + (INT32)L->RowH;
        INT32 ListBottom = (INT32)(L->ListTop + L->ListH);

        if (Bottom <= (INT32)L->ListTop || Top >= ListBottom) {
            continue;
        }

        /* Rows entering or leaving the list fade with how much shows. */

        UINT32 Edge = 255;

        if (Top < (INT32)L->ListTop) {
            Edge = (UINT32)(Bottom - (INT32)L->ListTop) * 255 / L->RowH;
        }
        else if (Bottom > ListBottom) {
            Edge = (UINT32)(ListBottom - Top) * 255 / L->RowH;
        }

        /* Staggered rise during the intro. */

        UINTN Stagger = i < 8 ? i : 8;
        UINT32 In = UiIntro(U, 150 + (UINT32)Stagger * 55, 340);

        UINT32 Alpha = In * Edge / 255;

        if (Alpha == 0) {
            continue;
        }

        INT32 Rise = (INT32)((255 - In) * 7 * S / 255);
        INT32 Y = Top + Rise;

        if (Y < 0) {
            continue;
        }

        UINT32 Sel = (UINT32)(U->Row[i] / 256);

        if (Sel > 255) {
            Sel = 255;
        }

        UINT32 Mid = (UINT32)Y + L->RowH / 2;
        UINT32 TextColor = UiBlend(COL_MUTED, COL_TEXT, Sel);

        UINT32 TextX = L->ListX + 15 * S + Sel * 3 * S / 255;
        UINT32 TextY = (UINT32)Y + (L->RowH - 7 * S) / 2;

        UiText(
            U, TextX, TextY, Menu->Entries[i].Name, S, S,
            UiFg(U, TextColor, Alpha, Mid),
            L->ListW - (TextX - L->ListX) - 8 * S
        );

        /* Accent bar on the selected row. */

        if (Sel > 6) {

            UiRect(
                U,
                L->ListX + 7 * S,
                (UINT32)Y + (L->RowH - 7 * S) / 2,
                S,
                7 * S,
                UiFg(U, COL_ACCENT, Sel * Alpha / 255, Mid)
            );
        }
    }

    U->Clip = Saved;
}

static void UiDrawDescription(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;

    if (!UiTouches(U, &L->Desc)) {
        return;
    }

    UINT32 S = L->S;

    UINT32 In = UiIntro(U, 380, 320);

    UiRect(
        U, L->ListX, L->RuleY, L->ListW, L->RuleH,
        UiFg(U, COL_RULE, In, L->RuleY)
    );

    if (Menu->Count == 0 || Menu->Selected >= Menu->Count) {
        return;
    }

    const CHAR16 *Text;
    UINT32 Color;

    if (U->Status != NULL) {
        Text = U->Status;
        Color = U->StatusColor;
    }
    else {
        Text = UiEntryDescription(&Menu->Entries[Menu->Selected]);
        Color = COL_MUTED;
    }

    UINT32 Fade = (UINT32)(U->DescA / 256);

    if (Fade > 255) {
        Fade = 255;
    }

    UINT32 Alpha = In * Fade / 255;
    UINT32 Slide = (255 - Fade) * 3 * S / 255;
    UINT32 X = L->ListX + 15 * S + Slide;

    UiText(
        U, X, L->DescY, Text, L->DescS, L->DescS,
        UiFg(U, Color, Alpha, L->DescY),
        L->ListW - (X - L->ListX) - 4 * S
    );
}

typedef struct {
    const CHAR16 *Text;
    UINT32 Color;
} UI_SEG;

static void UiDrawFooter(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;

    if (!UiTouches(U, &L->Foot)) {
        return;
    }

    UINT32 Sm = L->SmallS;
    UINT32 Track = Sm;
    UINT32 Alpha = UiIntro(U, 520, 320);

    UINT32 Y = L->FootY;

    /* Version, left. */

    UiText(
        U, L->FootMargin * 2, Y, UI_VERSION_TEXT, Sm, Track,
        UiFg(U, COL_DIM, Alpha, Y), L->W
    );

    /* Key hints, right. Dropped when the screen is too narrow. */

    static const UI_SEG Hints[] = {
        { L"UP DOWN",  COL_MUTED },
        { L" NAVIGATE", COL_DIM },
        { L"    ",      COL_DIM },
        { L"ENTER",    COL_MUTED },
        { L" SELECT",  COL_DIM }
    };

    UINT32 Total = 0;
    UINTN Chars = 0;

    for (UINTN i = 0; i < sizeof(Hints) / sizeof(Hints[0]); i++) {
        Chars += GetStringLength(Hints[i].Text);
    }

    Total = UiCharsWidth(Chars, Sm, Track);

    UINT32 VersionW =
        UiTextWidth(UI_VERSION_TEXT, Sm, Track) + L->FootMargin * 2;

    if (L->W < VersionW + Total + L->FootMargin * 6) {
        return;
    }

    UINT32 X = L->W - L->FootMargin * 2 - Total;

    for (UINTN i = 0; i < sizeof(Hints) / sizeof(Hints[0]); i++) {

        UINTN N = GetStringLength(Hints[i].Text);

        UiText(
            U, X, Y, Hints[i].Text, Sm, Track,
            UiFg(U, Hints[i].Color, Alpha, Y), L->W
        );

        X += (UINT32)N * (6 * Sm + Track);
    }
}

/* Redraw one region: background first, then every element on it. */

static void UiRedrawRect(UI_STATE *U, BOOT_MENU *Menu, const UI_RECT *R)
{
    UiSetClip(U, R);

    if (U->Clip.X0 >= U->Clip.X1 || U->Clip.Y0 >= U->Clip.Y1) {
        return;
    }

    UiFillBackground(U);
    UiDrawWordmark(U);
    UiDrawList(U, Menu);
    UiDrawDescription(U, Menu);
    UiDrawFooter(U);

    UiMark(U, U->Clip.X0, U->Clip.Y0, U->Clip.X1, U->Clip.Y1);
}

static void UiRedrawContent(UI_STATE *U, BOOT_MENU *Menu)
{
    UiRedrawRect(U, Menu, &U->L.Word);
    UiRedrawRect(U, Menu, &U->L.List);
    UiRedrawRect(U, Menu, &U->L.Desc);
    UiRedrawRect(U, Menu, &U->L.Foot);
}

static void UiRedrawScreen(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_RECT All;

    All.X0 = 0;
    All.Y0 = 0;
    All.X1 = U->L.W;
    All.Y1 = U->L.H;

    UiRedrawRect(U, Menu, &All);
}

/* ------------------------------------------------------------------ */
/* Selection and animation                                             */
/* ------------------------------------------------------------------ */

static INT32 UiMaxScroll(const UI_STATE *U, const BOOT_MENU *Menu)
{
    const UI_LAYOUT *L = &U->L;

    if (Menu->Count <= L->Visible) {
        return 0;
    }

    return (INT32)(Menu->Count * L->Pitch - L->RowGap - L->ListH);
}

/* Compute where the highlight and the list scroll should end up. */

static void UiRetarget(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;

    INT32 SelTop = (INT32)(Menu->Selected * L->Pitch);
    INT32 Target = U->ScrollTarget / 256;

    if (SelTop < Target) {
        Target = SelTop;
    }

    if (SelTop + (INT32)L->RowH > Target + (INT32)L->ListH) {
        Target = SelTop + (INT32)L->RowH - (INT32)L->ListH;
    }

    INT32 Max = UiMaxScroll(U, Menu);

    if (Target > Max) {
        Target = Max;
    }

    if (Target < 0) {
        Target = 0;
    }

    U->ScrollTarget = Target * 256;
    U->HiYTarget = SelTop * 256;
}

static void UiSetStatus(
    UI_STATE *U,
    const CHAR16 *Text,
    UINT32 Color
)
{
    U->Status = Text;
    U->StatusColor = Color;
    U->StatusUntilUs = U->NowUs + UI_STATUS_US;
    U->DescA = 60 * 256;
    U->DescDirty = TRUE;
}

static void UiOnSelectionChanged(UI_STATE *U, BOOT_MENU *Menu)
{
    UiRetarget(U, Menu);

    U->Status = NULL;
    U->DescA = 60 * 256;
    U->DescDirty = TRUE;
    U->ListDirty = TRUE;
}

/* Advance every animated value by Dt microseconds. */

static void UiAnimate(UI_STATE *U, BOOT_MENU *Menu, UINT32 Dt)
{
    for (UINTN i = 0; i < Menu->Count; i++) {

        INT32 Target = (i == Menu->Selected) ? 255 * 256 : 0;
        INT32 Next = UiApproach(U->Row[i], Target, Dt, UI_TAU_ROW);

        if (Next != U->Row[i]) {
            U->Row[i] = Next;
            U->ListDirty = TRUE;
        }
    }

    /*
     * Long jumps (Home, End, Page Up/Down) glide twice as fast so they
     * never feel sluggish; a one-row step keeps the calmer easing.
     */
    INT32 Far = (INT32)(3 * U->L.Pitch) * 256;
    INT32 HiDist = U->HiYTarget - U->HiY;
    INT32 ScDist = U->ScrollTarget - U->Scroll;

    if (HiDist < 0) HiDist = -HiDist;
    if (ScDist < 0) ScDist = -ScDist;

    INT32 Hi = UiApproach(
        U->HiY, U->HiYTarget, Dt,
        HiDist > Far ? UI_TAU_HIGHLIGHT / 2 : UI_TAU_HIGHLIGHT
    );

    if (Hi != U->HiY) {
        U->HiY = Hi;
        U->ListDirty = TRUE;
    }

    INT32 Sc = UiApproach(
        U->Scroll, U->ScrollTarget, Dt,
        ScDist > Far ? UI_TAU_SCROLL / 2 : UI_TAU_SCROLL
    );

    if (Sc != U->Scroll) {
        U->Scroll = Sc;
        U->ListDirty = TRUE;
    }

    INT32 Da = UiApproach(U->DescA, 255 * 256, Dt, UI_TAU_DESC);

    if (Da != U->DescA) {
        U->DescA = Da;
        U->DescDirty = TRUE;
    }

    if (U->Status != NULL && U->NowUs >= U->StatusUntilUs) {
        U->Status = NULL;
        U->DescA = 60 * 256;
        U->DescDirty = TRUE;
    }
}

static BOOLEAN UiIsAnimating(const UI_STATE *U, const BOOT_MENU *Menu)
{
    if (UiIntroActive(U) || U->Status != NULL) {
        return TRUE;
    }

    if (
        U->HiY != U->HiYTarget ||
        U->Scroll != U->ScrollTarget ||
        U->DescA != 255 * 256
    ) {
        return TRUE;
    }

    for (UINTN i = 0; i < Menu->Count; i++) {

        INT32 Target = (i == Menu->Selected) ? 255 * 256 : 0;

        if (U->Row[i] != Target) {
            return TRUE;
        }
    }

    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Frame                                                               */
/* ------------------------------------------------------------------ */

static void UiRender(UI_STATE *U, BOOT_MENU *Menu)
{
    BOOLEAN Intro = UiIntroActive(U);

    if (Intro || U->WasIntro) {

        /* Everything fades in; the last frame draws the final state. */

        UiRedrawContent(U, Menu);

        U->ListDirty = FALSE;
        U->DescDirty = FALSE;
    }
    else {

        if (U->ListDirty) {
            UiRedrawRect(U, Menu, &U->L.List);
        }

        if (U->DescDirty) {
            UiRedrawRect(U, Menu, &U->L.Desc);
        }

        U->ListDirty = FALSE;
        U->DescDirty = FALSE;
    }

    U->WasIntro = Intro;

    UiFlush(U);
}

static void UiResetAnimation(UI_STATE *U, BOOT_MENU *Menu)
{
    UiRetarget(U, Menu);

    U->HiY = U->HiYTarget;
    U->Scroll = U->ScrollTarget;
    U->DescA = 255 * 256;
    U->Master = 255;

    for (UINTN i = 0; i < BOOT_MENU_MAX_ENTRIES; i++) {
        U->Row[i] = (i == Menu->Selected) ? 255 * 256 : 0;
    }

    U->ListDirty = FALSE;
    U->DescDirty = FALSE;
}

/* Fade the whole menu to the background, then return. */

static void UiOutro(UI_STATE *U, BOOT_MENU *Menu)
{
    UINT64 Start = UiClockRead(U);

    for (;;) {

        U->NowUs = UiClockRead(U);

        UINT64 T = U->NowUs - Start;

        if (T >= UI_OUTRO_US) {
            break;
        }

        U->Master = 255 - (UINT32)(T * 255 / UI_OUTRO_US);

        UiRedrawContent(U, Menu);
        UiFlush(U);
        UiWait(U, TRUE);
    }

    U->Master = 0;

    UiRedrawContent(U, Menu);
    UiFlush(U);
}

/* Used after an external application returned: redo everything. */

static void UiRecover(UI_STATE *U, BOOT_MENU *Menu)
{
    UiDrainKeys(U);

    GraphicsClear(U->Gop, 0x00000000);

    /* The other application may have changed the video mode. */

    UiShadowInit(U);
    UiComputeLayout(U, Menu);

    UiClockUpdate(U);

    U->IntroStartUs = U->NowUs;
    U->WasIntro = TRUE;
    U->LastUs = U->NowUs;
    U->WasAnimating = TRUE;

    UiResetAnimation(U, Menu);

    UiRedrawScreen(U, Menu);
    UiFlush(U);
}

/* Returns TRUE when the menu should hand over to the kernel. */

static BOOLEAN UiActivate(
    EFI_HANDLE ImageHandle,
    UI_STATE *U,
    BOOT_MENU *Menu
)
{
    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Selected];
    EFI_SYSTEM_TABLE *SystemTable = U->ST;
    EFI_STATUS Status;

    switch (Entry->Type) {

        case BOOT_ENTRY_ORIGIN:

            gBootMode = ORIGIN_BOOT_MODE_NORMAL;
            UiOutro(U, Menu);

            return TRUE;

        case BOOT_ENTRY_ORIGIN_DEBUG:

            gBootMode = ORIGIN_BOOT_MODE_DEBUG;
            UiOutro(U, Menu);

            return TRUE;

        case BOOT_ENTRY_REBOOT:

            UiOutro(U, Menu);

            (void)BootActionReboot(SystemTable);

            /* Only reached when the restart did not happen. */

            UiRecover(U, Menu);
            UiSetStatus(U, L"RESTART FAILED", COL_ERR);
            break;

        case BOOT_ENTRY_SHUTDOWN:

            UiOutro(U, Menu);

            (void)BootActionShutdown(SystemTable);

            UiRecover(U, Menu);
            UiSetStatus(U, L"SHUTDOWN FAILED", COL_ERR);
            break;

        case BOOT_ENTRY_FIRMWARE_SETTINGS:

            UiOutro(U, Menu);

            (void)BootActionFirmwareSettings(SystemTable);

            UiRecover(U, Menu);
            UiSetStatus(U, L"FIRMWARE SETUP REQUEST FAILED", COL_ERR);
            break;

        case BOOT_ENTRY_EFI_APPLICATION:

            UiOutro(U, Menu);

            Status = BootActionLaunch(
                ImageHandle,
                Entry->DeviceHandle,
                Entry->Path,
                SystemTable
            );

            UiRecover(U, Menu);

            if (Status == EFI_SUCCESS) {
                UiSetStatus(U, L"APPLICATION EXITED", COL_OK);
            }
            else {
                UiSetStatus(U, L"APPLICATION FAILED TO START", COL_ERR);
            }

            break;

        case BOOT_ENTRY_FIRMWARE:

            UiOutro(U, Menu);

            Status = BootActionLaunchDevicePath(
                ImageHandle,
                Entry->DevicePath,
                SystemTable
            );

            UiRecover(U, Menu);

            if (Status == EFI_SUCCESS) {
                UiSetStatus(U, L"BOOT ENTRY RETURNED", COL_OK);
            }
            else {
                UiSetStatus(U, L"BOOT ENTRY FAILED TO START", COL_ERR);
            }

            break;

        default:

            UiSetStatus(U, L"UNSUPPORTED BOOT OPTION", COL_WARN);
            break;
    }

    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

EFI_STATUS BootMenuRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop
)
{
    if (
        SystemTable == NULL ||
        SystemTable->BootServices == NULL ||
        SystemTable->ConIn == NULL ||
        Gop == NULL ||
        Gop->Mode == NULL ||
        Gop->Mode->Info == NULL
    ) {
        return EFI_INVALID_PARAMETER;
    }

    EFI_STATUS Status;

    static BOOT_MENU Menu;
    static UI_STATE Ui;

    Menu.Count = 0;
    Menu.Selected = 0;

    gBootMode = ORIGIN_BOOT_MODE_NORMAL;

    /*
     * Built-in choices come first so they are always present, even
     * when many EFI applications are discovered afterwards.
     */

    AddMenuEntry(&Menu, L"BOOT ORIGIN OS", BOOT_ENTRY_ORIGIN);
    AddMenuEntry(&Menu, L"BOOT ORIGIN OS - DEBUG MODE",
                 BOOT_ENTRY_ORIGIN_DEBUG);
    AddMenuEntry(&Menu, L"RESTART", BOOT_ENTRY_REBOOT);
    AddMenuEntry(&Menu, L"SHUTDOWN", BOOT_ENTRY_SHUTDOWN);
    AddMenuEntry(&Menu, L"FIRMWARE SETUP", BOOT_ENTRY_FIRMWARE_SETTINGS);

    /* Firmware BootOrder entries and fallback EFI applications. */

    Status = BootDiscoveryScan(SystemTable, &Menu);

    if (Status != EFI_SUCCESS && Status != EFI_NOT_FOUND) {
        return Status;
    }

    /* Initialise the UI state. */

    Ui.Gop = Gop;
    Ui.ST = SystemTable;
    Ui.Status = NULL;
    Ui.DirtyCount = 0;

    Status = GraphicsClear(Gop, 0x00000000);

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    UiShadowInit(&Ui);
    UiComputeLayout(&Ui, &Menu);
    UiClockInit(&Ui);
    UiTimerStart(&Ui);
    UiDrainKeys(&Ui);

    UiClockUpdate(&Ui);

    Ui.IntroStartUs = Ui.NowUs;
    Ui.LastUs = Ui.NowUs;
    Ui.WasIntro = TRUE;
    Ui.WasAnimating = TRUE;

    UiResetAnimation(&Ui, &Menu);

    /* First frame: background everywhere, content at zero opacity. */

    UiRedrawScreen(&Ui, &Menu);
    UiFlush(&Ui);

    for (;;) {

        UiClockUpdate(&Ui);

        /*
         * Time since the previous frame. After an idle period the
         * previous frame is long ago, so one nominal frame is used
         * instead; otherwise the first step of a new motion would jump.
         */

        UINT64 Delta = Ui.NowUs - Ui.LastUs;
        UINT32 Dt = Ui.WasAnimating
            ? (Delta > UI_FRAME_MAX_US ? UI_FRAME_MAX_US : (UINT32)Delta)
            : UI_FRAME_US;

        Ui.LastUs = Ui.NowUs;

        if (Dt == 0) {
            Dt = 1;
        }

        /* Input */

        BOOLEAN Activate = FALSE;
        UINTN SelBefore = Menu.Selected;
        UINT32 Polled = 0;
        EFI_INPUT_KEY Key;

        while (Polled < 16 && UiPollKey(&Ui, &Key) == EFI_SUCCESS) {

            Polled++;

            UINTN Page = Ui.L.Visible;

            if (Key.ScanCode == EFI_SCAN_DOWN) {

                if (Menu.Selected + 1 < Menu.Count) {
                    Menu.Selected++;
                }
            }
            else if (Key.ScanCode == EFI_SCAN_UP) {

                if (Menu.Selected > 0) {
                    Menu.Selected--;
                }
            }
            else if (Key.ScanCode == UI_SCAN_HOME) {
                Menu.Selected = 0;
            }
            else if (Key.ScanCode == UI_SCAN_END) {
                Menu.Selected = Menu.Count - 1;
            }
            else if (Key.ScanCode == UI_SCAN_PGUP) {
                Menu.Selected =
                    Menu.Selected > Page ? Menu.Selected - Page : 0;
            }
            else if (Key.ScanCode == UI_SCAN_PGDN) {

                Menu.Selected += Page;

                if (Menu.Selected >= Menu.Count) {
                    Menu.Selected = Menu.Count - 1;
                }
            }
            else if (
                Key.UnicodeChar == L'\r' ||
                Key.UnicodeChar == L'\n'
            ) {
                Activate = TRUE;
                break;
            }
        }

        if (Menu.Selected != SelBefore) {
            UiOnSelectionChanged(&Ui, &Menu);
        }

        if (Activate) {

            if (UiActivate(ImageHandle, &Ui, &Menu)) {

                UiTimerStop(&Ui);
                UiShadowFree(&Ui);

                return EFI_SUCCESS;
            }

            /* The action took time and rebuilt the screen. */

            UiClockUpdate(&Ui);
            Ui.LastUs = Ui.NowUs;
            Dt = UI_FRAME_US;
        }

        /* Animate, draw, show */

        UiAnimate(&Ui, &Menu, Dt);
        UiRender(&Ui, &Menu);

        Ui.WasAnimating = UiIsAnimating(&Ui, &Menu);

        UiWait(&Ui, Ui.WasAnimating);
    }
}
