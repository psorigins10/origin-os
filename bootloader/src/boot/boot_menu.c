/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIGIN OS Contributors
 *
 * Author:     LLM (AI Generated)
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * LLM Disclaimer:
 * This file was generated with the assistance of a Large Language Model (LLM). 
 * It may contain mistakes, outdated functions, or bugs.
 */

#include <boot/boot_menu.h>
#include <boot/ui/ui_graphics.h>
#include <boot/boot_action.h>
#include <boot/boot_discovery.h>
#include <graphics/graphics.h>
#include <origin/boot/boot_info.h>
#include <boot/boot_tunables&types.h>

/* Boot mode picked in the menu, read through BootMenuGetBootMode(). */

static UINT32 gBootMode = ORIGIN_BOOT_MODE_NORMAL;

UINT32 BootMenuGetBootMode(void)
{
    return gBootMode;
}

/*
 * Whole seconds left on the auto-boot cooldown, shown in the footer.
 * 0 hides the notice. gFootDirty asks for a footer redraw.
 */

static UINT32 gCooldownLeft = 0;
static BOOLEAN gFootDirty = FALSE;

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

    /*
     * Text sizes are em heights in pixels, so type scales smoothly with
     * the screen: at 1080p the labels are 26 px, the description 18 px
     * and the footer 15 px.
     */

    L->RowPx = 8 * S + 2;
    L->DescPx = 5 * S + 3;
    L->SmallPx = 4 * S + 3;
    L->WordPx = 15 * S;

    if (L->DescPx < 10) {
        L->DescPx = 10;
    }

    if (L->SmallPx < 9) {
        L->SmallPx = 9;
    }

    if (L->WordPx < 18) {
        L->WordPx = 18;
    }
    L->W = W;
    L->H = H;
    L->CenterX = W / 2;

    /* Wordmark */

    L->WordTrack = (L->WordPx * 12 + 50) / 100;

    UINT32 WordH = UiFontCap(UI_FONT_DISPLAY, L->WordPx);
    UINT32 SubGap = 7 * S;
    UINT32 SubH = UiFontCap(UI_FONT_TEXT, L->SmallPx);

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
    UINT32 DescH = UiFontCap(UI_FONT_TEXT, L->DescPx);

    L->RuleH = (S + 1) / 2;
    L->FootMargin = 9 * S;

    UINT32 FootH = SubH;

    UINT32 Fixed =
        WordH + SubGap + SubH + GapA + GapB + L->RuleH + GapC + DescH;

    UINT32 CountH = DescH;          /* auto-boot countdown line */
    UINT32 CountGap = 6 * S;

    UINT32 Reserved =
        Fixed + 2 * L->FootMargin + FootH + CountH + CountGap;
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
    L->CountY = L->FootY - CountH - CountGap;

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
    L->Foot.Y0 = L->CountY > 2 * S ? L->CountY - 2 * S : 0;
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
            return L"Start the ORIGIN OS desktop";
        case BOOT_ENTRY_ORIGIN_DEBUG:
            return L"Developer terminal with verbose logging";
        case BOOT_ENTRY_REBOOT:
            return L"Restart this computer";
        case BOOT_ENTRY_SHUTDOWN:
            return L"Power off this computer";
        case BOOT_ENTRY_FIRMWARE_SETTINGS:
            return L"Open the UEFI firmware settings";
        case BOOT_ENTRY_EFI_APPLICATION:
            return Entry->Path[0] != L'\0'
                ? Entry->Path
                : L"UEFI application";
        case BOOT_ENTRY_FIRMWARE:
            return L"Boot entry from UEFI firmware";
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
    const CHAR16 *Os = L"BOOT";

    UINT32 Px = L->WordPx;
    UINT32 Tr = L->WordTrack;

    UINT32 WOrigin = UiTextWidth(UI_FONT_DISPLAY, Origin, Px, Tr);
    UINT32 WOs = UiTextWidth(UI_FONT_DISPLAY, Os, Px, Tr);
    UINT32 Space = Px * 38 / 100 + Tr;
    UINT32 Total = WOrigin + Space + WOs;

    UINT32 X = L->CenterX > Total / 2 ? L->CenterX - Total / 2 : 0;
    UINT32 Mid = Y1 + UiFontCap(UI_FONT_DISPLAY, Px) / 2;

    UiText(
        U, X, Y1, Origin, UI_FONT_DISPLAY, Px, Tr,
        UiFg(U, COL_TEXT, A1, Mid), L->W
    );

    UiText(
        U, X + WOrigin + Space, Y1, Os, UI_FONT_DISPLAY, Px, Tr,
        UiFg(U, COL_ACCENT, A1, Mid), L->W
    );

    /* Subtitle */

    UINT32 A2 = UiIntro(U, 140, 480);
    UINT32 Y2 = L->SubY + (255 - A2) * 5 * S / 255;

    const CHAR16 *Sub = L"Singularity is the point of ORIGIN";
    UINT32 SubPx = L->SmallPx;
    UINT32 Track = (SubPx * 5 + 50) / 100;
    UINT32 SubW = UiTextWidth(UI_FONT_TEXT, Sub, SubPx, Track);

    UiText(
        U,
        L->CenterX > SubW / 2 ? L->CenterX - SubW / 2 : 0,
        Y2,
        Sub,
        UI_FONT_TEXT,
        SubPx,
        Track,
        UiFg(U, COL_MUTED, A2 * 70 / 100, Y2),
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
        UINT32 RowCap = UiFontCap(UI_FONT_TEXT, L->RowPx);
        UINT32 TextY = (UINT32)Y + (L->RowH - RowCap) / 2;

        UiText(
            U, TextX, TextY, Menu->Entries[i].Name,
            UI_FONT_TEXT, L->RowPx, 0,
            UiFg(U, TextColor, Alpha, Mid),
            L->ListW - (TextX - L->ListX) - 8 * S
        );

        /* Accent bar on the selected row. */

        if (Sel > 6) {

            UiRect(
                U,
                L->ListX + 7 * S,
                (UINT32)Y + (L->RowH - RowCap) / 2,
                S,
                RowCap,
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
        U, X, L->DescY, Text, UI_FONT_TEXT, L->DescPx, 0,
        UiFg(U, Color, Alpha, L->DescY),
        L->ListW - (X - L->ListX) - 4 * S
    );
}

typedef struct {
    const CHAR16 *Key;      /* shown in the brighter colour */
    const CHAR16 *Label;
} UI_HINT;

static void UiDrawFooter(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;

    if (!UiTouches(U, &L->Foot)) {
        return;
    }

    UINT32 Px = L->SmallPx;
    UINT32 Alpha = UiIntro(U, 520, 320);
    UINT32 Y = L->FootY;
    UINT32 Gap = Px * 45 / 100;          /* key -> label       */
    UINT32 Between = Px * 24 / 10;       /* hint -> next hint  */

    /* Version, left: capitals with open spacing. */

    UINT32 VerTrack = (Px * 10 + 50) / 100;

    UiText(
        U, L->FootMargin * 2, Y, UI_VERSION_TEXT,
        UI_FONT_TEXT, Px, VerTrack,
        UiFg(U, COL_DIM, Alpha, Y), L->W
    );

    /* Key hints, right. Dropped when the screen is too narrow. */

    static const UI_HINT Hints[] = {
        { L"\u2191 \u2193", L"Navigate" },
        { L"Enter",           L"Select"   }
    };

    UINT32 Total = 0;

    for (UINTN i = 0; i < sizeof(Hints) / sizeof(Hints[0]); i++) {

        Total += UiTextWidth(UI_FONT_TEXT, Hints[i].Key, Px, 0) + Gap +
                 UiTextWidth(UI_FONT_TEXT, Hints[i].Label, Px, 0);

        if (i + 1 < sizeof(Hints) / sizeof(Hints[0])) {
            Total += Between;
        }
    }

    UINT32 VersionW =
        UiTextWidth(UI_FONT_TEXT, UI_VERSION_TEXT, Px, VerTrack) +
        L->FootMargin * 2;

    BOOLEAN HintsFit = L->W >= VersionW + Total + L->FootMargin * 6;
    UINT32 HintsX = L->W - L->FootMargin * 2 - Total;

    if (HintsFit) {

        UINT32 X = HintsX;

        for (UINTN i = 0; i < sizeof(Hints) / sizeof(Hints[0]); i++) {

            UiText(
                U, X, Y, Hints[i].Key, UI_FONT_TEXT, Px, 0,
                UiFg(U, COL_MUTED, Alpha, Y), L->W
            );

            X += UiTextWidth(UI_FONT_TEXT, Hints[i].Key, Px, 0) + Gap;

            UiText(
                U, X, Y, Hints[i].Label, UI_FONT_TEXT, Px, 0,
                UiFg(U, COL_DIM, Alpha, Y), L->W
            );

            X += UiTextWidth(UI_FONT_TEXT, Hints[i].Label, Px, 0) + Between;
        }
    }
}

/*
 * Auto-boot countdown on its own line above the footer. It skips the
 * intro fade so the whole cooldown is visible.
 */

static void UiDrawCountdown(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;

    if (!UiTouches(U, &L->Foot)) {
        return;
    }

    UINT32 Px = L->DescPx;
    UINT32 Y = L->CountY;

    if (gCooldownLeft == 0) {
        return;
    }

    CHAR16 Num[16];
    UINTN Len = 0;
    CHAR16 Digits[12];
    UINTN D = 0;
    UINT32 V = gCooldownLeft;

    while (V > 0 && D < 10) {
        Digits[D++] = (CHAR16)(L'0' + (V % 10));
        V /= 10;
    }

    while (D > 0) {
        Num[Len++] = Digits[--D];
    }

    Num[Len++] = L's';
    Num[Len] = L'\0';

    const CHAR16 *Head = L"Booting ORIGIN OS in ";
    const CHAR16 *Tail = L"  \u00b7  Press any key to stop";

    UINT32 HeadW = UiTextAdvance(UI_FONT_TEXT, Head, Px, 0);
    UINT32 NumW = UiTextAdvance(UI_FONT_TEXT, Num, Px, 0);
    UINT32 TailW = UiTextWidth(UI_FONT_TEXT, Tail, Px, 0);
    UINT32 CTotal = HeadW + NumW + TailW;

    UINT32 X = L->CenterX > CTotal / 2 ? L->CenterX - CTotal / 2 : 0;

    UiText(
        U, X, Y, Head, UI_FONT_TEXT, Px, 0,
        UiFg(U, COL_MUTED, 255, Y), L->W
    );
    UiText(
        U, X + HeadW, Y, Num, UI_FONT_TEXT, Px, 0,
        UiFg(U, COL_ACCENT, 255, Y), L->W
    );
    UiText(
        U, X + HeadW + NumW, Y, Tail, UI_FONT_TEXT, Px, 0,
        UiFg(U, COL_MUTED, 255, Y), L->W
    );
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
    UiDrawCountdown(U);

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
        gFootDirty = FALSE;
    }
    else {

        if (gFootDirty) {
            UiRedrawRect(U, Menu, &U->L.Foot);
            gFootDirty = FALSE;
        }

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
            UiSetStatus(U, L"Restart failed", COL_ERR);
            break;

        case BOOT_ENTRY_SHUTDOWN:

            UiOutro(U, Menu);

            (void)BootActionShutdown(SystemTable);

            UiRecover(U, Menu);
            UiSetStatus(U, L"Shutdown failed", COL_ERR);
            break;

        case BOOT_ENTRY_FIRMWARE_SETTINGS:

            UiOutro(U, Menu);

            (void)BootActionFirmwareSettings(SystemTable);

            UiRecover(U, Menu);
            UiSetStatus(U, L"Firmware setup request failed", COL_ERR);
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
                UiSetStatus(U, L"Application exited", COL_OK);
            }
            else {
                UiSetStatus(U, L"Application failed to start", COL_ERR);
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
                UiSetStatus(U, L"Boot entry returned", COL_OK);
            }
            else {
                UiSetStatus(U, L"Boot entry failed to start", COL_ERR);
            }

            break;

        default:

            UiSetStatus(U, L"Unsupported boot option", COL_WARN);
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
    gCooldownLeft = 0;
    gFootDirty = FALSE;

    /*
     * Built-in choices come first so they are always present, even
     * when many EFI applications are discovered afterwards.
     */

    AddMenuEntry(&Menu, L"Boot ORIGIN OS", BOOT_ENTRY_ORIGIN);
    AddMenuEntry(&Menu, L"Boot ORIGIN OS (debug mode)",
                 BOOT_ENTRY_ORIGIN_DEBUG);
    AddMenuEntry(&Menu, L"Restart", BOOT_ENTRY_REBOOT);
    AddMenuEntry(&Menu, L"Shutdown", BOOT_ENTRY_SHUTDOWN);
    AddMenuEntry(&Menu, L"Firmware setup", BOOT_ENTRY_FIRMWARE_SETTINGS);    

    /*
     * Firmware BootOrder entries and fallback EFI applications. 
     */

    if (BOOT_DISCOVERY_SCAN) {
        
        Status = BootDiscoveryScan(SystemTable, &Menu);
    
        if (Status != EFI_SUCCESS && Status != EFI_NOT_FOUND) {
            return Status;
        }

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

    /*
     * Auto-boot cooldown. Starts together with the menu and boots
     * ORIGIN_BOOT_MODE_NORMAL when it runs out. Any key press cancels
     * it for good. BOOT_MENU_COOLDOWN is in seconds; 0 disables it.
     */

    BOOLEAN CooldownActive = BOOT_MENU_COOLDOWN > 0;
    UINT64 CooldownEndUs =
        Ui.NowUs + (UINT64)BOOT_MENU_COOLDOWN * 1000000;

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

        /* Any key at all (arrows, Enter, anything else) stops the cooldown. */

        if (Polled > 0) {
            CooldownActive = FALSE;
        }

        /* Whole seconds left (rounded up) for the footer notice. */

        UINT32 Left = 0;

        if (CooldownActive) {

            UINT64 Rem = CooldownEndUs > Ui.NowUs
                ? CooldownEndUs - Ui.NowUs
                : 0;

            Left = (UINT32)((Rem + 999999) / 1000000);

            if (Left == 0) {
                Left = 1;
            }
        }

        if (Left != gCooldownLeft) {
            gCooldownLeft = Left;
            gFootDirty = TRUE;
        }

        if (Menu.Selected != SelBefore) {
            UiOnSelectionChanged(&Ui, &Menu);
        }

        /* Cooldown ran out with no key pressed: boot normally. */

        if (CooldownActive && Ui.NowUs >= CooldownEndUs) {

            gBootMode = ORIGIN_BOOT_MODE_NORMAL;
            UiOutro(&Ui, &Menu);

            UiTimerStop(&Ui);
            UiShadowFree(&Ui);

            return EFI_SUCCESS;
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

        /*
         * While idle, UiWait() only wakes on a key. Keep the frame timer
         * in the wait during the cooldown so its expiry is noticed.
         */

        UiWait(&Ui, Ui.WasAnimating || CooldownActive);
    }
}