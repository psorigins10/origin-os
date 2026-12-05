#include <boot/boot_menu.h>
#include <boot/boot_action.h>
#include <boot/boot_discovery.h>
#include <input/keyboard.h>
#include "graphics/graphics.h"

/*
 * ORIGIN graphical boot menu
 *
 * Intro:
 *   1. Draw the geometric O mark in the centre.
 *   2. Move it to the left.
 *   3. Type "ORIGIN boot" and leave the text visible.
 *   4. Reveal the live UEFI boot menu on the right.
 *
 * The menu uses the existing discovery and boot-action layer. It does
 * not replace, rewrite, or reorder firmware Boot#### variables.
 */

#define UI_FRAME_US       16000
#define UI_TYPE_DELAY_US  65000
#define UI_TOAST_FRAMES   180
#define UI_MAX_VISIBLE    8

#define C_BG              0x00070B14
#define C_BG_LIGHT        0x000D1728
#define C_PANEL           0x000D1524
#define C_PANEL_EDGE      0x00202D43
#define C_TEXT            0x00EDF4FF
#define C_MUTED           0x008A9AB1
#define C_DIM             0x0055657D
#define C_CYAN            0x0046D9E8
#define C_CYAN_SOFT       0x001B6676
#define C_SELECTED        0x00142636
#define C_SELECTED_EDGE   0x0037B9C9
#define C_GREEN           0x0046D6A0
#define C_AMBER           0x00F1C36B
#define C_RED             0x00F17D83

static UINTN UiStrLen(const CHAR16 *Text)
{
    UINTN N = 0;
    if (Text == NULL) return 0;
    while (Text[N] != 0) N++;
    return N;
}

static void UiCopyName(CHAR16 *Dst, const CHAR16 *Src, UINTN Capacity)
{
    UINTN I = 0;
    if (Capacity == 0) return;
    while (I + 1 < Capacity && Src[I] != 0) {
        Dst[I] = Src[I];
        I++;
    }
    Dst[I] = 0;
}

static void UiSleep(EFI_SYSTEM_TABLE *SystemTable, UINTN Microseconds)
{
    SystemTable->BootServices->Stall(Microseconds);
}

static EFI_STATUS UiPollKey(EFI_SYSTEM_TABLE *SystemTable, EFI_INPUT_KEY *Key)
{
    return SystemTable->ConIn->ReadKeyStroke(SystemTable->ConIn, Key);
}

static UINT32 UiScale(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop)
{
    UINT32 H = Gop->Mode->Info->VerticalResolution;
    UINT32 S = H / 720;
    if (S == 0) S = 1;
    if (S > 3) S = 3;
    return S;
}

static void UiRect(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
                   UINT32 X, UINT32 Y, UINT32 W, UINT32 H, UINT32 Color)
{
    if (W == 0 || H == 0) return;
    (void)GraphicsFillRect(Gop, X, Y, W, H, Color);
}

static void UiText(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
                   UINT32 X, UINT32 Y, const CHAR16 *Text,
                   UINT32 Color, UINT32 Scale)
{
    if (Text == NULL) return;
    (void)GraphicsDrawString(Gop, X, Y, Text, Color, Scale);
}

static void UiTextLimit(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
                        UINT32 X, UINT32 Y, const CHAR16 *Text,
                        UINT32 MaxPixels, UINT32 Color, UINT32 Scale)
{
    CHAR16 Buffer[96];
    UINTN MaxChars = MaxPixels / (6 * Scale);
    UINTN N = UiStrLen(Text);
    if (MaxChars > 95) MaxChars = 95;
    if (N > MaxChars) N = MaxChars;
    for (UINTN I = 0; I < N; I++) Buffer[I] = Text[I];
    Buffer[N] = 0;
    UiText(Gop, X, Y, Buffer, Color, Scale);
}

static void UiBackground(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop)
{
    UINT32 W = Gop->Mode->Info->HorizontalResolution;
    UINT32 H = Gop->Mode->Info->VerticalResolution;

    (void)GraphicsClear(Gop, C_BG);

    /* Quiet, static graphite/navy lighting. */
    for (UINT32 I = 0; I < 24; I++) {
        UINT32 X = (W * I) / 24;
        UINT32 Width = (W / 24) + 1;
        UINT32 T = (I < 12) ? I * 5 : (23 - I) * 5;
        UINT32 R = 7 + T / 3;
        UINT32 G = 11 + T / 2;
        UINT32 B = 20 + T;
        UINT32 Color = (R << 16) | (G << 8) | B;
        UiRect(Gop, X, 0, Width, H, Color);
    }

    /* A faint lower baseline anchors the composition. */
    UiRect(Gop, W / 20, H - 2, W * 9 / 10, 1, C_PANEL_EDGE);
}

static void UiHeader(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop, UINT32 S)
{
    UiText(Gop, 36 * S, 24 * S, L"ORIGIN SYSTEMS", C_TEXT, S);
    UiText(Gop, 36 * S, 40 * S, L"UEFI BOOT ENVIRONMENT", C_MUTED, S);
    UiRect(Gop, 36 * S, 58 * S, 132 * S, 2 * S, C_CYAN);
}

static void UiDrawMark(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
                       INT32 CenterX, INT32 CenterY, UINT32 Radius,
                       UINT32 Thickness, UINT32 Color, UINT32 DotColor)
{
    INT32 R = (INT32)Radius;
    INT32 Outer2 = R * R;
    INT32 Inner = R - (INT32)Thickness;
    INT32 Inner2 = Inner * Inner;

    for (INT32 Y = -R; Y <= R; Y++) {
        for (INT32 X = -R; X <= R; X++) {
            INT32 D2 = X * X + Y * Y;
            if (D2 > Outer2 || D2 < Inner2) continue;

            /* Open the ring slightly at the upper-right for the ORIGIN mark. */
            if (X > 0 && Y < 0 && X > -Y / 2) continue;

            INT32 PX = CenterX + X;
            INT32 PY = CenterY + Y;
            if (PX >= 0 && PY >= 0) {
                (void)GraphicsPutPixel(Gop, (UINT32)PX, (UINT32)PY, Color);
            }
        }
    }

    UINT32 Dot = Thickness * 2;
    if (Dot < 4) Dot = 4;
    UiRect(Gop,
           CenterX - (INT32)(Dot / 2),
           CenterY - (INT32)(Dot / 2),
           Dot, Dot, DotColor);
}

static void UiDrawIntroFrame(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
                             UINT32 S, UINT32 LogoX, UINT32 LogoY,
                             const CHAR16 *Word, UINTN WordLength,
                             BOOLEAN ShowCaret)
{
    UINT32 W = Gop->Mode->Info->HorizontalResolution;
    UiBackground(Gop);
    UiHeader(Gop, S);

    UINT32 Radius = 42 * S;
    UINT32 Thickness = 5 * S;
    UiDrawMark(Gop, (INT32)LogoX, (INT32)LogoY,
               Radius, Thickness, C_CYAN, C_CYAN);

    if (WordLength > 0) {
        CHAR16 Visible[24];
        UINTN N = WordLength;
        if (N > 20) N = 20;
        for (UINTN I = 0; I < N; I++) Visible[I] = Word[I];
        Visible[N] = 0;

        UINT32 TextX = LogoX + Radius + 24 * S;
        UINT32 TextY = LogoY - 9 * S;
        UiText(Gop, TextX, TextY, Visible, C_TEXT, 2 * S);

        if (ShowCaret) {
            UINT32 CaretX = TextX + (UINT32)N * 12 * S + 3 * S;
            UiRect(Gop, CaretX, TextY, 2 * S, 16 * S, C_CYAN);
        }
    }

    (void)W;
}

static void UiIntro(EFI_SYSTEM_TABLE *SystemTable,
                    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop, UINT32 S)
{
    static const CHAR16 Title[] = L"ORIGIN boot";
    UINT32 W = Gop->Mode->Info->HorizontalResolution;
    UINT32 H = Gop->Mode->Info->VerticalResolution;

    UINT32 Radius = 42 * S;
    UINT32 CenterY = H / 2;
    UINT32 StartX = W / 2;
    UINT32 EndX = W * 28 / 100;

    /* Logo appears at centre, then eases left. */
    for (UINT32 Frame = 0; Frame <= 42; Frame++) {
        UINT32 T = Frame * 255 / 42;
        UINT32 Ease = 255 - ((255 - T) * (255 - T) / 255);
        UINT32 X = StartX - ((StartX - EndX) * Ease / 255);
        UiDrawIntroFrame(Gop, S, X, CenterY, Title, 0, FALSE);
        UiSleep(SystemTable, UI_FRAME_US);
    }

    /* Type the wordmark; keep the completed title visible. */
    UINTN Length = UiStrLen(Title);
    for (UINTN N = 0; N <= Length; N++) {
        UiDrawIntroFrame(Gop, S, EndX, CenterY, Title, N, TRUE);
        UiSleep(SystemTable, UI_TYPE_DELAY_US);
    }

    UiDrawIntroFrame(Gop, S, EndX, CenterY, Title, Length, FALSE);
    UiSleep(SystemTable, 180000);
    (void)Radius;
}

static void UiAddEntry(BOOT_MENU *Menu, const CHAR16 *Name, BOOT_ENTRY_TYPE Type)
{
    if (Menu->Count >= BOOT_MENU_MAX_ENTRIES) return;

    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Count];
    UiCopyName(Entry->Name, Name, 64);
    Entry->Path[0] = 0;
    Entry->DeviceHandle = NULL;
    Entry->DevicePath = NULL;
    Entry->DevicePathSize = 0;
    Entry->BootNumber = 0;
    Entry->Type = Type;
    Menu->Count++;
}

static UINTN UiVisibleRows(UINT32 H, UINT32 S)
{
    UINT32 PanelInner = (H * 70 / 100) > 130 * S
        ? (H * 70 / 100) - 130 * S
        : 48 * S;
    UINTN Rows = PanelInner / (47 * S);
    if (Rows == 0) Rows = 1;
    if (Rows > UI_MAX_VISIBLE) Rows = UI_MAX_VISIBLE;
    return Rows;
}

static void UiDrawMenu(EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
                       BOOT_MENU *Menu, UINT32 S,
                       UINTN FirstVisible, const CHAR16 *Status)
{
    UINT32 W = Gop->Mode->Info->HorizontalResolution;
    UINT32 H = Gop->Mode->Info->VerticalResolution;

    UINT32 PanelX = W * 57 / 100;
    UINT32 PanelY = H * 17 / 100;
    UINT32 PanelW = W * 37 / 100;
    UINT32 PanelH = H * 70 / 100;
    UINT32 Pad = 24 * S;
    UINT32 RowH = 38 * S;
    UINT32 Gap = 9 * S;
    UINTN Rows = UiVisibleRows(H, S);

    UiBackground(Gop);
    UiHeader(Gop, S);

    /* Left brand lockup: logo + completed typed wordmark. */
    UINT32 MarkX = W * 27 / 100;
    UINT32 MarkY = H / 2 - 18 * S;
    UiDrawMark(Gop, (INT32)MarkX, (INT32)MarkY,
               42 * S, 5 * S, C_CYAN, C_CYAN);
    UiText(Gop, MarkX + 62 * S, MarkY - 9 * S,
           L"ORIGIN boot", C_TEXT, 2 * S);
    UiText(Gop, W * 12 / 100, H * 67 / 100,
           L"CHOOSE A SYSTEM TO START", C_MUTED, S);

    /* Right-side boot menu panel. */
    UiRect(Gop, PanelX, PanelY, PanelW, PanelH, C_PANEL);
    UiRect(Gop, PanelX, PanelY, PanelW, 1 * S, C_PANEL_EDGE);
    UiRect(Gop, PanelX, PanelY, 1 * S, PanelH, C_PANEL_EDGE);
    UiRect(Gop, PanelX + PanelW - 1 * S, PanelY, 1 * S, PanelH, C_PANEL_EDGE);
    UiRect(Gop, PanelX, PanelY + PanelH - 1 * S, PanelW, 1 * S, C_PANEL_EDGE);

    UiText(Gop, PanelX + Pad, PanelY + Pad,
           L"BOOT OPTIONS", C_TEXT, S);
    UiText(Gop, PanelX + Pad, PanelY + Pad + 18 * S,
           L"SELECT AN ENTRY", C_MUTED, S);
    UiRect(Gop, PanelX + Pad, PanelY + Pad + 36 * S,
           PanelW - 2 * Pad, 1 * S, C_PANEL_EDGE);

    UINT32 ListY = PanelY + Pad + 52 * S;
    UINT32 ListW = PanelW - 2 * Pad;

    for (UINTN Row = 0; Row < Rows; Row++) {
        UINTN Index = FirstVisible + Row;
        if (Index >= Menu->Count) break;

        UINT32 Y = ListY + (UINT32)Row * (RowH + Gap);
        BOOLEAN Selected = (Index == Menu->Selected);

        if (Selected) {
            UiRect(Gop, PanelX + Pad, Y, ListW, RowH, C_SELECTED);
            UiRect(Gop, PanelX + Pad, Y, 3 * S, RowH, C_CYAN);
            UiRect(Gop, PanelX + Pad + 3 * S, Y, ListW - 3 * S, 1 * S,
                   C_SELECTED_EDGE);
        }

        UiText(Gop, PanelX + Pad + 14 * S, Y + 13 * S,
               Selected ? L">" : L"-",
               Selected ? C_CYAN : C_DIM, S);
        UiTextLimit(Gop, PanelX + Pad + 34 * S, Y + 13 * S,
                    Menu->Entries[Index].Name,
                    ListW - 48 * S, Selected ? C_TEXT : C_MUTED, S);
    }

    if (Menu->Count == 0) {
        UiText(Gop, PanelX + Pad, ListY + 12 * S,
               L"NO BOOT OPTIONS FOUND", C_AMBER, S);
    }

    UiRect(Gop, PanelX + Pad, PanelY + PanelH - 54 * S,
           ListW, 1 * S, C_PANEL_EDGE);
    UiText(Gop, PanelX + Pad, PanelY + PanelH - 38 * S,
           L"UP / DOWN  SELECT     ENTER  BOOT", C_MUTED, S);

    /* Persistent status line. */
    if (Status != NULL) {
        UiRect(Gop, W * 12 / 100, H - 42 * S,
               W * 76 / 100, 24 * S, C_BG_LIGHT);
        UiTextLimit(Gop, W * 12 / 100 + 10 * S, H - 35 * S,
                    Status, W * 76 / 100 - 20 * S, C_CYAN, S);
    }
}

static void UiRecover(EFI_SYSTEM_TABLE *SystemTable,
                      EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
                      BOOT_MENU *Menu, UINT32 S, UINTN *FirstVisible,
                      const CHAR16 *Status)
{
    EFI_INPUT_KEY Key;
    UINT32 Drain = 0;
    while (Drain < 64 && UiPollKey(SystemTable, &Key) == EFI_SUCCESS) Drain++;
    UiDrawMenu(Gop, Menu, S, *FirstVisible, Status);
}

static void UiEnsureVisible(BOOT_MENU *Menu, UINTN Rows, UINTN *FirstVisible)
{
    if (Menu->Count == 0 || Rows == 0) {
        *FirstVisible = 0;
        return;
    }
    if (Menu->Selected < *FirstVisible) *FirstVisible = Menu->Selected;
    if (Menu->Selected >= *FirstVisible + Rows)
        *FirstVisible = Menu->Selected - Rows + 1;
    if (*FirstVisible + Rows > Menu->Count)
        *FirstVisible = Menu->Count > Rows ? Menu->Count - Rows : 0;
}

static BOOLEAN UiActivate(EFI_HANDLE ImageHandle,
                          EFI_SYSTEM_TABLE *SystemTable,
                          EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
                          BOOT_MENU *Menu, UINT32 S,
                          UINTN *FirstVisible)
{
    if (Menu->Count == 0 || Menu->Selected >= Menu->Count) return FALSE;

    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Selected];
    EFI_STATUS Status;

    switch (Entry->Type) {
        case BOOT_ENTRY_ORIGIN:
            return TRUE;

        case BOOT_ENTRY_REBOOT:
            (void)BootActionReboot(SystemTable);
            UiRecover(SystemTable, Gop, Menu, S, FirstVisible, L"RESTART REQUEST FAILED");
            return FALSE;

        case BOOT_ENTRY_SHUTDOWN:
            (void)BootActionShutdown(SystemTable);
            UiRecover(SystemTable, Gop, Menu, S, FirstVisible, L"SHUTDOWN REQUEST FAILED");
            return FALSE;

        case BOOT_ENTRY_FIRMWARE_SETTINGS:
            (void)BootActionFirmwareSettings(SystemTable);
            UiRecover(SystemTable, Gop, Menu, S, FirstVisible, L"FIRMWARE SETUP REQUEST FAILED");
            return FALSE;

        case BOOT_ENTRY_EFI_APPLICATION:
            Status = BootActionLaunch(ImageHandle, Entry->DeviceHandle,
                                      Entry->Path, SystemTable);
            UiRecover(SystemTable, Gop, Menu, S, FirstVisible,
                      Status == EFI_SUCCESS ? L"EFI APPLICATION RETURNED" :
                                              L"EFI APPLICATION FAILED");
            return FALSE;

        case BOOT_ENTRY_FIRMWARE:
            Status = BootActionLaunchDevicePath(ImageHandle,
                                                Entry->DevicePath,
                                                SystemTable);
            UiRecover(SystemTable, Gop, Menu, S, FirstVisible,
                      Status == EFI_SUCCESS ? L"BOOT APPLICATION RETURNED" :
                                              L"FIRMWARE ENTRY FAILED");
            return FALSE;

        default:
            UiRecover(SystemTable, Gop, Menu, S, FirstVisible, L"UNSUPPORTED BOOT OPTION");
            return FALSE;
    }
}

EFI_STATUS BootMenuRun(EFI_HANDLE ImageHandle,
                       EFI_SYSTEM_TABLE *SystemTable,
                       EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop)
{
    if (SystemTable == NULL || SystemTable->BootServices == NULL ||
        SystemTable->ConIn == NULL || Gop == NULL ||
        Gop->Mode == NULL || Gop->Mode->Info == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    static BOOT_MENU Menu;
    Menu.Count = 0;
    Menu.Selected = 0;

    UiAddEntry(&Menu, L"Boot ORIGIN OS", BOOT_ENTRY_ORIGIN);
    UiAddEntry(&Menu, L"Restart", BOOT_ENTRY_REBOOT);
    UiAddEntry(&Menu, L"Power Off", BOOT_ENTRY_SHUTDOWN);
    UiAddEntry(&Menu, L"Firmware Setup", BOOT_ENTRY_FIRMWARE_SETTINGS);

    EFI_STATUS Status = BootDiscoveryScan(SystemTable, &Menu);
    if (Status != EFI_SUCCESS && Status != EFI_NOT_FOUND) return Status;

    UINT32 S = UiScale(Gop);
    UiIntro(SystemTable, Gop, S);

    UINTN FirstVisible = 0;
    UINTN Rows = UiVisibleRows(Gop->Mode->Info->VerticalResolution, S);
    UiEnsureVisible(&Menu, Rows, &FirstVisible);
    UiDrawMenu(Gop, &Menu, S, FirstVisible, NULL);

    for (;;) {
        EFI_INPUT_KEY Key;
        UINT32 Polled = 0;
        BOOLEAN Activate = FALSE;
        UINTN Previous = Menu.Selected;

        while (Polled < 8 && UiPollKey(SystemTable, &Key) == EFI_SUCCESS) {
            Polled++;
            if (Key.ScanCode == EFI_SCAN_DOWN) {
                if (Menu.Selected + 1 < Menu.Count) Menu.Selected++;
            } else if (Key.ScanCode == EFI_SCAN_UP) {
                if (Menu.Selected > 0) Menu.Selected--;
            } else if (Key.UnicodeChar == L'\r' || Key.UnicodeChar == L'\n') {
                Activate = TRUE;
                break;
            }
        }

        if (Menu.Selected != Previous) {
            UiEnsureVisible(&Menu, Rows, &FirstVisible);
            UiDrawMenu(Gop, &Menu, S, FirstVisible, NULL);
        }

        if (Activate && UiActivate(ImageHandle, SystemTable, Gop,
                                   &Menu, S, &FirstVisible)) {
            return EFI_SUCCESS;
        }

        UiSleep(SystemTable, UI_FRAME_US);
    }
}
