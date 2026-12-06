/* =========================================================
   ORIGIN OS - modern boot menu 
   ========================================================= */

#include <boot/boot_menu.h>
#include <boot/boot_action.h>
#include <boot/boot_discovery.h>
#include <input/keyboard.h>
#include "graphics/graphics.h"

/* =========================================================
   TUNABLES
   ========================================================= */

#define UI_FRAME_US        16667   /* frame period (60 FPS)             */
#define UI_INTRO_FRAMES    0      /* fade-in length, 0 = no intro      */
#define UI_OUTRO_FRAMES    0       /* fade-out length, 0 = no outro     */
#define UI_TOAST_FRAMES    180     /* how long a status message stays   */

#define UI_USE_BACKBUFFER  1       /* 0 = old direct drawing            */
#define UI_SPHERE_EVERY    2       /* sphere redraw interval (frames);
                                      set to 1 for full 60 FPS sphere   */
#define UI_DETAIL_START    70      /* details fade start (0..255)       */
#define UI_DETAIL_STEP     40      /* details fade speed per frame      */
#define UI_MAX_DIRTY       24      /* dirty rectangles per frame        */
#define UI_DEBUG           0      /* top-left overlay: mode + late frames */

#ifndef TPL_CALLBACK
#define TPL_CALLBACK 8
#endif

/* UEFI scan codes that are not used by the original menu */
#define UI_SCAN_HOME       0x05
#define UI_SCAN_END        0x06
#define UI_SCAN_PGUP       0x09
#define UI_SCAN_PGDN       0x0A

/* =========================================================
   PLATFORM HOOKS
   ========================================================= */

static EFI_STATUS UiPollKey(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_INPUT_KEY *Key
)
{
    /* Non-blocking: returns EFI_NOT_READY when no key is waiting. */
    return SystemTable->ConIn->ReadKeyStroke(
        SystemTable->ConIn,
        Key
    );
}

static void UiSleep(
    EFI_SYSTEM_TABLE *SystemTable,
    UINTN Microseconds
)
{
    SystemTable->BootServices->Stall(Microseconds);
}

/* ---- frame pacing: periodic timer event ---- */

static EFI_EVENT UiTickEvent = NULL;
static UINT32 gUiFrames = 0;   /* frames since last debug refresh   */
static UINT32 gUiLate = 0;     /* frames that missed their tick     */

static void UiTimerStart(EFI_SYSTEM_TABLE *SystemTable)
{
    UiTickEvent = NULL;

    if (
        SystemTable->BootServices->CreateEvent(
            EVT_TIMER, TPL_CALLBACK, NULL, NULL, &UiTickEvent
        ) != EFI_SUCCESS
    ) {
        UiTickEvent = NULL;
        return;
    }

    /* SetTimer uses 100 ns units */

    if (
        SystemTable->BootServices->SetTimer(
            UiTickEvent, TimerPeriodic, (UINT64)UI_FRAME_US * 10
        ) != EFI_SUCCESS
    ) {
        SystemTable->BootServices->CloseEvent(UiTickEvent);
        UiTickEvent = NULL;
    }
}

static void UiTimerStop(EFI_SYSTEM_TABLE *SystemTable)
{
    if (UiTickEvent != NULL) {
        SystemTable->BootServices->SetTimer(UiTickEvent, TimerCancel, 0);
        SystemTable->BootServices->CloseEvent(UiTickEvent);
        UiTickEvent = NULL;
    }
}

/* Waits for the next frame tick (falls back to a plain sleep) */

static void UiWaitFrame(EFI_SYSTEM_TABLE *SystemTable)
{
    if (UiTickEvent == NULL) {
        UiSleep(SystemTable, UI_FRAME_US);
        return;
    }

    UINT32 Guard = 0;

    gUiFrames++;

    if (SystemTable->BootServices->CheckEvent(UiTickEvent) == EFI_SUCCESS) {
        gUiLate++;      /* frame took longer than one tick */
        return;
    }

    while (
        SystemTable->BootServices->CheckEvent(UiTickEvent) == EFI_NOT_READY
    ) {
        SystemTable->BootServices->Stall(250);

        if (++Guard > 200) {
            break;
        }
    }
}

/* =========================================================
   COLORS  (0x00RRGGBB)
   ========================================================= */

#define COL_BG_TOP         0x000B1020
#define COL_BG_BOTTOM      0x00040710

#define COL_CARD           0x000F1626
#define COL_CARD_BORDER    0x00222E4A
#define COL_STAGE          0x00080C17
#define COL_STAGE_BORDER   0x00182139

#define COL_PILL_FILL      0x001A2654
#define COL_PILL_BORDER    0x00324DD0
#define COL_KEY_FILL       0x00182034
#define COL_KEY_BORDER     0x002C3856

#define COL_ACCENT         0x003B5BFA
#define COL_ACCENT_LIGHT   0x006C8CFF
#define COL_ACCENT_DIM     0x00243A99
#define COL_VIOLET         0x008B5CF6
#define COL_TEAL           0x0025C4A5

#define COL_WHITE          0x00FFFFFF
#define COL_TEXT           0x00F1F5F9
#define COL_MUTED          0x009AA8BD
#define COL_DIM            0x00586783

#define COL_OK             0x0034D399
#define COL_WARN           0x00FBBF24
#define COL_ERR            0x00F87171
#define COL_INFO           0x006C8CFF

/* =========================================================
   TEXT HELPERS
   ========================================================= */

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

/* Draw text without allowing it to exceed a given width. */

static EFI_STATUS DrawTextClipped(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *Text,
    UINT32 MaxWidth,
    UINT32 Color,
    UINT32 Scale
)
{
    if (Text == NULL || Scale == 0) {
        return EFI_INVALID_PARAMETER;
    }

    UINTN MaxChars = MaxWidth / (6 * Scale);

    if (MaxChars == 0) {
        return EFI_SUCCESS;
    }

    if (MaxChars > 127) {
        MaxChars = 127;
    }

    CHAR16 Buffer[128];

    UINTN Length = GetStringLength(Text);
    UINTN Copy = Length;
    BOOLEAN Dots = FALSE;

    if (Length > MaxChars) {
        if (MaxChars > 3) {
            Copy = MaxChars - 3;
            Dots = TRUE;
        }
        else {
            Copy = MaxChars;
        }
    }

    for (UINTN i = 0; i < Copy; i++) {
        Buffer[i] = Text[i];
    }

    Length = Copy;

    if (Dots) {
        Buffer[Length++] = L'.';
        Buffer[Length++] = L'.';
        Buffer[Length++] = L'.';
    }

    Buffer[Length] = L'\0';

    return GraphicsDrawString(
        Gop,
        X,
        Y,
        Buffer,
        Color,
        Scale
    );
}

/* =========================================================
   MENU ENTRY HELPER
   ========================================================= */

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

/* =========================================================
   INTEGER MATH  (no floating point, no 64-bit division)
   ========================================================= */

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

/* Sine approximation: phase 0..255 is one turn, result -256..256 */

static INT32 UiSin(UINT32 Phase)
{
    UINT32 P = Phase & 255;

    if (P < 128) {
        return (INT32)(P * (128 - P)) / 16;
    }

    P -= 128;

    return -((INT32)(P * (128 - P)) / 16);
}

/* Blend A -> B, T = 0..255 (0 gives A, 255 gives B) */

static UINT32 UiBlend(UINT32 A, UINT32 B, UINT32 T)
{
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

/* Cyclic gradient used by the sphere, phase 0..255 */

static UINT32 UiPalette(UINT32 Phase)
{
    static const UINT32 Stops[5] = {
        0x003B5BFA,
        0x00634FE0,
        0x008B5CF6,
        0x0022B8E8,
        0x0025C4A5
    };

    UINT32 P = (Phase & 255) * 5;
    UINT32 Seg = P >> 8;
    UINT32 Frac = P & 255;

    return UiBlend(Stops[Seg], Stops[(Seg + 1) % 5], Frac);
}

/* =========================================================
   UI STATE AND LAYOUT
   ========================================================= */

typedef struct {
    UINT32 Scale;
    UINT32 ScreenW;
    UINT32 ScreenH;

    UINT32 PanelX, PanelY, PanelW, PanelH, PanelR;
    UINT32 Pad;
    UINT32 LeftW;

    UINT32 StageX, StageY, StageW, StageH;

    UINT32 HeaderY;
    UINT32 LineY, LineH;
    UINT32 ShowCounter;

    UINT32 ListX, ListW, ListTop, ListBottom;
    UINT32 RowH, RowGap, Pitch;
    UINTN  VisibleRows;

    UINT32 FooterY;

    UINT32 TitleY, SubtitleY, TaglineY, TaglineX, PulseX;

    UINT32 DetX, DetY, DetW, DetH;
    UINT32 ToastX, ToastY, ToastW, ToastH;

    UINT32 SphereCX, SphereCY, SphereR;
    UINT32 SphereStep, SphereSlices;
    UINT32 SphereBoxX, SphereBoxW;
} UI_LAYOUT;

typedef struct {
    UINT32 X0, Y0, X1, Y1;
} UI_RECT;

typedef struct {
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;      /* the real screen            */
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Target;   /* where drawing goes         */
    EFI_SYSTEM_TABLE *ST;

    /* back buffer */

    BOOLEAN Shadow;                         /* back buffer active         */
    BOOLEAN ShadowDisabled;                 /* self-test failed           */
    BOOLEAN SwapRB;                         /* real fb is RGBX            */
    UINT32 *Buf;
    UINT32 *Front;          /* copy of what is on the real screen */
    UINT32 BufW, BufH;

    EFI_GRAPHICS_OUTPUT_PROTOCOL ShadowGop;
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE ShadowMode;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION ShadowInfo;

    UI_RECT Dirty[UI_MAX_DIRTY];
    UINT32 DirtyCount;

    UI_LAYOUT L;

    UINT32 Fade;            /* 0..255, global brightness          */
    UINT32 Frame;           /* animation clock                    */

    UINTN  FirstVisible;    /* first visible list entry           */
    INT32  PillY;           /* current pill position (pixels)     */
    INT32  PillTarget;      /* where the pill is heading          */

    UINT32 DetailFade;      /* 0..255, details panel fade-in      */

    const CHAR16 *Message;  /* status toast, NULL = none          */
    UINT32 MessageColor;
    UINT32 MessageTimer;
} UI_STATE;

/* =========================================================
   BACK BUFFER
   A minimal in-memory GOP so that the existing
   GraphicsFillRect / GraphicsDrawString can render into RAM.
   ========================================================= */

static UINT32 *gShBuf = NULL;
static UINTN gShW = 0;
static UINTN gShH = 0;

static void UiShadowFree(UI_STATE *U)
{
    gShBuf = NULL;
    gShW = 0;
    gShH = 0;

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
    U->Target = U->Gop;
}

static void UiShadowZero(UI_STATE *U, UINT32 Size)
{
    for (UINT32 y = 0; y < Size; y++) {
        for (UINT32 x = 0; x < Size; x++) {
            U->Buf[(UINTN)y * U->BufW + x] = 0;
        }
    }
}

/* Checks that the graphics library really renders into the
   back buffer (both fills and text). */

static BOOLEAN UiShadowSelfTest(UI_STATE *U)
{
    UiShadowZero(U, 8);

    GraphicsFillRect(&U->ShadowGop, 0, 0, 4, 4, 0x00123456);

    if (
        (U->Buf[0] & 0x00FFFFFF) != 0x00123456 ||
        (U->Buf[3 * (UINTN)U->BufW + 3] & 0x00FFFFFF) != 0x00123456
    ) {
        return FALSE;
    }

    UiShadowZero(U, 8);

    GraphicsDrawString(&U->ShadowGop, 0, 0, L"#", 0x00FFFFFF, 1);

    BOOLEAN Any = FALSE;

    for (UINT32 y = 0; y < 8 && !Any; y++) {
        for (UINT32 x = 0; x < 8; x++) {
            if ((U->Buf[(UINTN)y * U->BufW + x] & 0x00FFFFFF) != 0) {
                Any = TRUE;
                break;
            }
        }
    }

    UiShadowZero(U, 8);

    return Any;
}

static void UiShadowInit(UI_STATE *U)
{
    U->Shadow = FALSE;
    U->Target = U->Gop;
    U->DirtyCount = 0;

#if UI_USE_BACKBUFFER

    if (U->ShadowDisabled) {
        return;
    }

    {
        UINT32 Fmt = (UINT32)U->Gop->Mode->Info->PixelFormat;

        /* 0 = RGBX, 1 = BGRX. Anything else: stay in direct mode */

        if (
            (Fmt != 0 && Fmt != 1) ||
            U->Gop->Mode->FrameBufferBase == 0
        ) {
            U->ShadowDisabled = TRUE;
            return;
        }

        U->SwapRB = (Fmt == 0);
    }

    UINT32 W = U->Gop->Mode->Info->HorizontalResolution;
    UINT32 H = U->Gop->Mode->Info->VerticalResolution;

    if (U->Buf != NULL && (U->BufW != W || U->BufH != H)) {
        UiShadowFree(U);
    }

    if (U->Buf == NULL) {

        VOID *Memory = NULL;

        if (
            U->ST->BootServices->AllocatePool(
                EfiBootServicesData,
                (UINTN)W * (UINTN)H * 4,
                &Memory
            ) != EFI_SUCCESS ||
            Memory == NULL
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
                EfiBootServicesData,
                (UINTN)W * (UINTN)H * 4,
                &Memory
            ) != EFI_SUCCESS ||
            Memory == NULL
        ) {
            U->ShadowDisabled = TRUE;
            UiShadowFree(U);
            return;
        }

        U->Front = (UINT32 *)Memory;
    }

    /* The screen was just cleared to black: Front mirrors that */

    {
        volatile UINT32 *F = (volatile UINT32 *)U->Front;
        UINTN Count = (UINTN)W * (UINTN)H;

        for (UINTN i = 0; i < Count; i++) {
            F[i] = 0;
        }
    }

    gShBuf = U->Buf;
    gShW = W;
    gShH = H;

    /* In-memory GOP description (BGRX, same as BLT pixels) */

    U->ShadowInfo.HorizontalResolution = W;
    U->ShadowInfo.VerticalResolution = H;
    U->ShadowInfo.PixelFormat = (__typeof__(U->ShadowInfo.PixelFormat))1; /* BGRX */
    U->ShadowInfo.PixelsPerScanLine = W;

    U->ShadowMode.MaxMode = 1;
    U->ShadowMode.Mode = 0;
    U->ShadowMode.Info = &U->ShadowInfo;
    U->ShadowMode.SizeOfInfo = sizeof(U->ShadowInfo);
    U->ShadowMode.FrameBufferBase = (EFI_PHYSICAL_ADDRESS)(UINTN)U->Buf;
    U->ShadowMode.FrameBufferSize = (UINTN)W * (UINTN)H * 4;

    U->ShadowGop.Mode = &U->ShadowMode;

    if (!UiShadowSelfTest(U)) {
        U->ShadowDisabled = TRUE;
        UiShadowFree(U);
        return;
    }

    U->Shadow = TRUE;
    U->Target = &U->ShadowGop;

#endif
}

/* ---- dirty rectangles ---- */

static void UiMark(UI_STATE *U, UINT32 X, UINT32 Y, UINT32 W, UINT32 H)
{
    if (!U->Shadow || W == 0 || H == 0) {
        return;
    }

    if (X >= U->BufW || Y >= U->BufH) {
        return;
    }

    UINT32 X1 = X + W;
    UINT32 Y1 = Y + H;

    if (X1 > U->BufW) {
        X1 = U->BufW;
    }

    if (Y1 > U->BufH) {
        Y1 = U->BufH;
    }

    /* Already covered by an existing rectangle? */

    for (UINT32 i = 0; i < U->DirtyCount; i++) {

        UI_RECT *R = &U->Dirty[i];

        if (X >= R->X0 && Y >= R->Y0 && X1 <= R->X1 && Y1 <= R->Y1) {
            return;
        }
    }

    if (U->DirtyCount >= UI_MAX_DIRTY) {

        /* Too many: collapse everything into one rectangle */

        UI_RECT *R = &U->Dirty[0];

        for (UINT32 i = 1; i < U->DirtyCount; i++) {

            if (U->Dirty[i].X0 < R->X0) R->X0 = U->Dirty[i].X0;
            if (U->Dirty[i].Y0 < R->Y0) R->Y0 = U->Dirty[i].Y0;
            if (U->Dirty[i].X1 > R->X1) R->X1 = U->Dirty[i].X1;
            if (U->Dirty[i].Y1 > R->Y1) R->Y1 = U->Dirty[i].Y1;
        }

        if (X < R->X0) R->X0 = X;
        if (Y < R->Y0) R->Y0 = Y;
        if (X1 > R->X1) R->X1 = X1;
        if (Y1 > R->Y1) R->Y1 = Y1;

        U->DirtyCount = 1;
        return;
    }

    U->Dirty[U->DirtyCount].X0 = X;
    U->Dirty[U->DirtyCount].Y0 = Y;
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
   Copies dirty rectangles into the real framebuffer.

   Real hardware framebuffers are slow to write (often
   uncached / write-combined), so only pixels that actually
   differ from what is already on screen are written, and in
   64-bit chunks. Reads come from the RAM copy (Front), never
   from the framebuffer.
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

/* =========================================================
   LAYOUT
   ========================================================= */

static const CHAR16 UiTagline[] = L"A NEW BEGINNING";

static void UiComputeLayout(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;

    UINT32 W = U->Gop->Mode->Info->HorizontalResolution;
    UINT32 H = U->Gop->Mode->Info->VerticalResolution;

    /* UI scale: 1 at 720p and below, 2 at 1080p, 4 at 4K */

    UINT32 S = H / 540;
    UINT32 SW = W / 960;

    if (SW < S) {
        S = SW;
    }

    if (S < 1) {
        S = 1;
    }

    if (S > 4) {
        S = 4;
    }

    L->Scale = S;
    L->ScreenW = W;
    L->ScreenH = H;

    /* Main card */

    L->PanelW = W * 90 / 100;
    L->PanelH = H * 90 / 100;
    L->PanelX = (W - L->PanelW) / 2;
    L->PanelY = (H - L->PanelH) / 2;
    L->PanelR = 18 * S;
    L->Pad = 28 * S;
    L->LeftW = L->PanelW * 42 / 100;

    /* Right-hand stage */

    L->StageX = L->PanelX + L->LeftW;
    L->StageY = L->PanelY + 14 * S;
    L->StageW = L->PanelW - L->LeftW - 14 * S;
    L->StageH = L->PanelH - 28 * S;

    /* Header */

    L->HeaderY = L->PanelY + L->Pad;
    L->LineH = 1 + (S + 1) / 2;
    L->LineY = L->HeaderY + 44 * S;

    L->ListX = L->PanelX + L->Pad;
    L->ListW = L->LeftW - 2 * L->Pad;

    L->ShowCounter = (L->ListW >= 240 * S) ? 1 : 0;

    /* List */

    L->RowH = 40 * S;
    L->RowGap = 8 * S;
    L->Pitch = L->RowH + L->RowGap;

    L->ListTop = L->LineY + L->LineH + 16 * S;
    L->FooterY = L->PanelY + L->PanelH - L->Pad - 16 * S;
    L->ListBottom = L->FooterY - 18 * S;

    UINT32 Avail =
        L->ListBottom > L->ListTop
        ? L->ListBottom - L->ListTop
        : L->RowH;

    UINTN MaxRows = (Avail + L->RowGap) / L->Pitch;

    if (MaxRows == 0) {
        MaxRows = 1;
    }

    L->VisibleRows = Menu->Count < MaxRows ? Menu->Count : MaxRows;

    /* Stage text */

    UINT32 CenterX = L->StageX + L->StageW / 2;

    L->TitleY = L->StageY + 30 * S;
    L->SubtitleY = L->StageY + 72 * S;
    L->TaglineY = L->StageY + 90 * S;

    UINT32 TagW = (UINT32)GetStringLength(UiTagline) * 6 * S;
    UINT32 GroupW = 14 * S + TagW;

    L->PulseX = CenterX - GroupW / 2;
    L->TaglineX = L->PulseX + 14 * S;

    /* Details block + toast */

    L->DetH = 104 * S;
    L->DetX = L->StageX + 28 * S;
    L->DetW = L->StageW - 56 * S;
    L->DetY = L->StageY + L->StageH - 36 * S - L->DetH;

    L->ToastX = L->StageX + 24 * S;
    L->ToastW = L->StageW - 48 * S;
    L->ToastH = 20 * S;
    L->ToastY = L->StageY + L->StageH - 30 * S;

    /* Sphere: fills the space between tagline and details */

    UINT32 SphereTop = L->StageY + 118 * S;
    UINT32 SphereBottom = L->DetY - 14 * S;

    UINT32 AvailS =
        SphereBottom > SphereTop
        ? SphereBottom - SphereTop
        : 0;

    UINT32 Dia = AvailS;

    if (Dia > L->StageW * 62 / 100) {
        Dia = L->StageW * 62 / 100;
    }

    if (Dia > 270 * S) {
        Dia = 270 * S;
    }

    L->SphereStep = 7 * S;
    L->SphereSlices = Dia / L->SphereStep;

    if (L->SphereSlices < 8) {
        L->SphereSlices = 0;
    }

    if (L->SphereSlices > 64) {
        L->SphereSlices = 64;
    }

    L->SphereR = L->SphereSlices * L->SphereStep / 2;
    L->SphereCX = CenterX;
    L->SphereCY = SphereTop + AvailS / 2;

    UINT32 Margin = L->SphereR / 16 + 6 * S;

    L->SphereBoxX = CenterX - L->SphereR - Margin;
    L->SphereBoxW = 2 * (L->SphereR + Margin);
}

static void UiEnsureVisible(UI_STATE *U, BOOT_MENU *Menu)
{
    UINTN Rows = U->L.VisibleRows;

    if (Rows == 0 || Menu->Count == 0) {
        U->FirstVisible = 0;
        return;
    }

    if (Menu->Selected < U->FirstVisible) {
        U->FirstVisible = Menu->Selected;
    }

    if (Menu->Selected >= U->FirstVisible + Rows) {
        U->FirstVisible = Menu->Selected - Rows + 1;
    }

    if (U->FirstVisible + Rows > Menu->Count) {
        U->FirstVisible = Menu->Count - Rows;
    }
}

static INT32 UiPillTarget(UI_STATE *U, BOOT_MENU *Menu)
{
    UINT32 Index = (UINT32)(Menu->Selected - U->FirstVisible);

    return (INT32)(U->L.ListTop + Index * U->L.Pitch);
}

/* =========================================================
   DRAWING PRIMITIVES
   Every colour goes through the global fade.
   ========================================================= */

static UINT32 UiColor(UI_STATE *U, UINT32 Color)
{
    if (U->Fade >= 255) {
        return Color;
    }

    return UiBlend(0x00000000, Color, U->Fade);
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
    if (W == 0 || H == 0) {
        return;
    }

    /* Never draw outside the screen */

    if (X >= U->L.ScreenW || Y >= U->L.ScreenH) {
        return;
    }

    if (X + W > U->L.ScreenW) {
        W = U->L.ScreenW - X;
    }

    if (Y + H > U->L.ScreenH) {
        H = U->L.ScreenH - Y;
    }

    UINT32 C = UiColor(U, Color);

    if (U->Shadow) {

        /* Fast path: plain memory writes into the back buffer */

        UINT32 Stride = U->BufW;
        UINT32 *Row = U->Buf + (UINTN)Y * Stride + X;

        for (UINT32 j = 0; j < H; j++) {

            for (UINT32 i = 0; i < W; i++) {
                Row[i] = C;
            }

            Row += Stride;
        }

        return;
    }

    GraphicsFillRect(U->Gop, X, Y, W, H, C);
}

/* Horizontal inset of a rounded corner at a given row (0 = outermost) */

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

static void UiText(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *Text,
    UINT32 MaxW,
    UINT32 Color,
    UINT32 Scale
)
{
    DrawTextClipped(
        U->Target,
        X,
        Y,
        Text,
        MaxW,
        UiColor(U, Color),
        Scale
    );
}

static UINT32 UiTextWidth(const CHAR16 *Text, UINT32 Scale)
{
    return (UINT32)GetStringLength(Text) * 6 * Scale;
}

static void UiTextCentered(
    UI_STATE *U,
    UINT32 CenterX,
    UINT32 Y,
    const CHAR16 *Text,
    UINT32 Color,
    UINT32 Scale
)
{
    UINT32 W = UiTextWidth(Text, Scale);
    UINT32 X = CenterX > W / 2 ? CenterX - W / 2 : 0;

    UiText(U, X, Y, Text, W, Color, Scale);
}

static void UiTextRight(
    UI_STATE *U,
    UINT32 RightX,
    UINT32 Y,
    const CHAR16 *Text,
    UINT32 Color,
    UINT32 Scale
)
{
    UINT32 W = UiTextWidth(Text, Scale);
    UINT32 X = RightX > W ? RightX - W : 0;

    UiText(U, X, Y, Text, W, Color, Scale);
}

static UINTN UiUtoa(CHAR16 *Buffer, UINT32 Value)
{
    CHAR16 Tmp[12];
    UINTN N = 0;
    UINTN Out = 0;

    if (Value == 0) {
        Tmp[N++] = L'0';
    }

    while (Value > 0 && N < 11) {
        Tmp[N++] = (CHAR16)(L'0' + (Value % 10));
        Value /= 10;
    }

    while (N > 0) {
        Buffer[Out++] = Tmp[--N];
    }

    return Out;
}

/* =========================================================
   ENTRY TYPE HELPERS
   ========================================================= */

static UINT32 UiTypeColor(BOOT_ENTRY_TYPE Type)
{
    switch (Type) {
        case BOOT_ENTRY_ORIGIN:          return COL_ACCENT_LIGHT;
        case BOOT_ENTRY_EFI_APPLICATION: return COL_VIOLET;
        case BOOT_ENTRY_REBOOT:          return COL_WARN;
        case BOOT_ENTRY_SHUTDOWN:        return COL_ERR;
        case BOOT_ENTRY_FIRMWARE:        return COL_TEAL;
        case BOOT_ENTRY_FIRMWARE_SETTINGS: return COL_TEAL;
        default:                         return COL_MUTED;
    }
}

static const CHAR16 *UiTypeTag(BOOT_ENTRY_TYPE Type)
{
    switch (Type) {
        case BOOT_ENTRY_ORIGIN:          return L"OS";
        case BOOT_ENTRY_EFI_APPLICATION: return L"EFI";
        case BOOT_ENTRY_REBOOT:          return L"POWER";
        case BOOT_ENTRY_SHUTDOWN:        return L"POWER";
        case BOOT_ENTRY_FIRMWARE:        return L"UEFI";
        case BOOT_ENTRY_FIRMWARE_SETTINGS: return L"SETUP";
        default:                         return L"";
    }
}

static const CHAR16 *UiTypeName(BOOT_ENTRY_TYPE Type)
{
    switch (Type) {
        case BOOT_ENTRY_ORIGIN:          return L"ORIGIN OPERATING SYSTEM";
        case BOOT_ENTRY_EFI_APPLICATION: return L"UEFI APPLICATION";
        case BOOT_ENTRY_REBOOT:          return L"SYSTEM RESTART";
        case BOOT_ENTRY_SHUTDOWN:        return L"SYSTEM SHUTDOWN";
        case BOOT_ENTRY_FIRMWARE:        return L"UEFI BOOT OPTION";
        case BOOT_ENTRY_FIRMWARE_SETTINGS: return L"FIRMWARE SETUP";
        default:                         return L"UNKNOWN";
    }
}

static const CHAR16 *UiTypeSource(BOOT_ENTRY_TYPE Type)
{
    switch (Type) {
        case BOOT_ENTRY_ORIGIN:          return L"ORIGIN KERNEL";
        case BOOT_ENTRY_EFI_APPLICATION: return L"UEFI FILESYSTEM";
        default:                         return L"BUILT-IN ACTION";
    }
}

/* =========================================================
   STATIC SCENE
   ========================================================= */

static void UiDrawBackground(UI_STATE *U)
{
    const UINT32 Bands = 48;

    for (UINT32 i = 0; i < Bands; i++) {

        UINT32 Y0 = i * U->L.ScreenH / Bands;
        UINT32 Y1 = (i + 1) * U->L.ScreenH / Bands;

        UiRect(
            U,
            0,
            Y0,
            U->L.ScreenW,
            Y1 - Y0,
            UiBlend(COL_BG_TOP, COL_BG_BOTTOM, i * 255 / (Bands - 1))
        );
    }
}

static void UiDrawCard(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;
    UINT32 B = (S + 1) / 2;

    /* Main card with a thin border */

    UiRoundRect(
        U,
        L->PanelX, L->PanelY, L->PanelW, L->PanelH,
        L->PanelR, COL_CARD_BORDER
    );

    UiRoundRect(
        U,
        L->PanelX + B, L->PanelY + B,
        L->PanelW - 2 * B, L->PanelH - 2 * B,
        L->PanelR - B, COL_CARD
    );

    /* Right-hand stage */

    UiRoundRect(
        U,
        L->StageX, L->StageY, L->StageW, L->StageH,
        16 * S, COL_STAGE_BORDER
    );

    UiRoundRect(
        U,
        L->StageX + B, L->StageY + B,
        L->StageW - 2 * B, L->StageH - 2 * B,
        16 * S - B, COL_STAGE
    );
}

static void UiDrawCounter(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;

    if (!L->ShowCounter) {
        return;
    }

    UINT32 W = 10 * 6 * S;
    UINT32 Y = L->HeaderY + 10 * S;

    UiRect(U, L->ListX + L->ListW - W, Y, W, 8 * S, COL_CARD);

    CHAR16 Buffer[32];
    UINTN Len = 0;

    Len += UiUtoa(Buffer + Len, (UINT32)(Menu->Selected + 1));
    Buffer[Len++] = L' ';
    Buffer[Len++] = L'/';
    Buffer[Len++] = L' ';
    Len += UiUtoa(Buffer + Len, (UINT32)Menu->Count);
    Buffer[Len] = L'\0';

    UiTextRight(U, L->ListX + L->ListW, Y, Buffer, COL_DIM, S);

    UiMark(U, L->ListX + L->ListW - W, Y, W, 8 * S);
}

static void UiDrawHeader(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;

    UINT32 Logo = 28 * S;
    UINT32 LogoCx = L->ListX + Logo / 2;
    UINT32 TextX = L->ListX + Logo + 12 * S;
    UINT32 TextW = L->ListX + L->ListW - TextX;

    /* Small logo: rounded square with three sphere stripes */

    UiRoundRect(U, L->ListX, L->HeaderY, Logo, Logo, 8 * S, COL_ACCENT);

    UiRect(U, LogoCx - 6 * S, L->HeaderY + 7 * S, 12 * S, 3 * S, COL_WHITE);
    UiRect(U, LogoCx - 8 * S, L->HeaderY + 12 * S, 16 * S, 3 * S, COL_WHITE);
    UiRect(U, LogoCx - 6 * S, L->HeaderY + 17 * S, 12 * S, 3 * S, COL_WHITE);

    UiText(
        U,
        TextX,
        L->HeaderY,
        L"ORIGIN OS",
        L->ShowCounter ? TextW - 64 * S : TextW,
        COL_TEXT,
        2 * S
    );

    UiText(
        U,
        TextX,
        L->HeaderY + 20 * S,
        L"SELECT YOUR SYSTEM",
        TextW,
        COL_MUTED,
        S
    );

    UiDrawCounter(U, Menu);
}

static UINT32 UiDrawKeycap(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *Label
)
{
    UINT32 S = U->L.Scale;
    UINT32 W = UiTextWidth(Label, S) + 12 * S;
    UINT32 H = 16 * S;
    UINT32 B = (S + 1) / 2;

    UiRoundRect(U, X, Y, W, H, 4 * S, COL_KEY_BORDER);
    UiRoundRect(U, X + B, Y + B, W - 2 * B, H - 2 * B, 4 * S - B, COL_KEY_FILL);
    UiText(U, X + 6 * S, Y + 4 * S, Label, W - 12 * S, COL_MUTED, S);

    return W;
}

static void UiDrawFooter(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;

    UINT32 X = L->ListX;
    UINT32 Y = L->FooterY;
    UINT32 Limit = L->ListX + L->ListW;

    /* Labels are only shown when everything fits on one line */

    BOOLEAN Labels = (L->ListW >= 212 * S);

    X += UiDrawKeycap(U, X, Y, L"UP") + 4 * S;
    X += UiDrawKeycap(U, X, Y, L"DN") + (Labels ? 8 : 12) * S;

    if (Labels) {
        UiText(U, X, Y + 4 * S, L"NAVIGATE", Limit - X, COL_DIM, S);
        X += UiTextWidth(L"NAVIGATE", S) + 18 * S;
    }

    X += UiDrawKeycap(U, X, Y, L"ENTER") + 8 * S;

    if (Labels) {
        UiText(U, X, Y + 4 * S, L"SELECT", Limit - X, COL_DIM, S);
    }
}

static void UiDrawStageStatic(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;
    UINT32 CenterX = L->StageX + L->StageW / 2;

    UiTextCentered(U, CenterX, L->TitleY, L"ORIGIN", COL_TEXT, 4 * S);

    UiTextCentered(
        U, CenterX, L->SubtitleY,
        L"OPERATING SYSTEM", COL_ACCENT_LIGHT, S
    );

    UiText(
        U, L->TaglineX, L->TaglineY,
        UiTagline, L->StageW, COL_MUTED, S
    );

    /* Divider above the details block */

    UiRect(
        U,
        L->DetX,
        L->DetY - 10 * S,
        L->DetW,
        (S + 1) / 2,
        COL_STAGE_BORDER
    );
}

/* =========================================================
   LIST  (rows, selection pill, scrollbar)
   ========================================================= */

static void UiDrawPill(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;
    UINT32 B = (S + 1) / 2;
    UINT32 Y = (UINT32)U->PillY;

    UiRoundRect(U, L->ListX, Y, L->ListW, L->RowH, 12 * S, COL_PILL_BORDER);

    UiRoundRect(
        U,
        L->ListX + B, Y + B,
        L->ListW - 2 * B, L->RowH - 2 * B,
        12 * S - B, COL_PILL_FILL
    );

    /* Accent bar on the left edge of the pill */

    UiRoundRect(
        U,
        L->ListX + 8 * S, Y + L->RowH / 4,
        3 * S, L->RowH / 2,
        S, COL_ACCENT_LIGHT
    );
}

static void UiDrawRow(
    UI_STATE *U,
    BOOT_MENU *Menu,
    UINTN Index,
    UINT32 RowY
)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;
    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Index];

    /* How strongly the pill covers this row: 0..255 */

    INT32 Dist = (INT32)RowY - U->PillY;

    if (Dist < 0) {
        Dist = -Dist;
    }

    UINT32 Glow =
        Dist >= (INT32)L->RowH
        ? 0
        : (UINT32)((INT32)L->RowH - Dist) * 255 / L->RowH;

    UINT32 TypeColor = UiTypeColor(Entry->Type);

    UINT32 IconColor = UiBlend(
        UiBlend(COL_CARD, TypeColor, 120),
        TypeColor,
        Glow
    );

    UINT32 TextColor = UiBlend(COL_MUTED, COL_TEXT, Glow);
    UINT32 TagColor = UiBlend(COL_DIM, COL_MUTED, Glow);

    /* Icon */

    UiRoundRect(
        U,
        L->ListX + 20 * S,
        RowY + (L->RowH - 10 * S) / 2,
        10 * S, 10 * S,
        3 * S,
        IconColor
    );

    /* Right-aligned type tag */

    const CHAR16 *Tag = UiTypeTag(Entry->Type);
    UINT32 TagW = UiTextWidth(Tag, S);
    UINT32 TagRight = L->ListX + L->ListW - 16 * S;

    UiText(
        U,
        TagRight - TagW,
        RowY + (L->RowH - 8 * S) / 2,
        Tag,
        TagW,
        TagColor,
        S
    );

    /* Name */

    UINT32 NameW = L->ListW > 66 * S + TagW ? L->ListW - 66 * S - TagW : 0;

    UiText(
        U,
        L->ListX + 40 * S,
        RowY + (L->RowH - 8 * S) / 2,
        Entry->Name,
        NameW,
        TextColor,
        S
    );
}

/*
   Redraws every list cell that touches the vertical range
   [Y0, Y1), then the pill, then the rows on top.
   The pill must lie inside that range.
*/

static void UiDrawListRegion(
    UI_STATE *U,
    BOOT_MENU *Menu,
    UINT32 Y0,
    UINT32 Y1
)
{
    UI_LAYOUT *L = &U->L;

    if (L->VisibleRows == 0) {
        return;
    }

    UINT32 MarkTop = 0xFFFFFFFF;
    UINT32 MarkBottom = 0;

    for (UINTN v = 0; v < L->VisibleRows; v++) {

        UINT32 CellTop = L->ListTop + (UINT32)v * L->Pitch;

        if (CellTop >= Y1 || CellTop + L->Pitch <= Y0) {
            continue;
        }

        UiRect(U, L->ListX, CellTop, L->ListW, L->Pitch, COL_CARD);

        if (CellTop < MarkTop) {
            MarkTop = CellTop;
        }

        if (CellTop + L->Pitch > MarkBottom) {
            MarkBottom = CellTop + L->Pitch;
        }
    }

    UiDrawPill(U);

    for (UINTN v = 0; v < L->VisibleRows; v++) {

        UINT32 CellTop = L->ListTop + (UINT32)v * L->Pitch;

        if (CellTop >= Y1 || CellTop + L->Pitch <= Y0) {
            continue;
        }

        UiDrawRow(U, Menu, U->FirstVisible + v, CellTop);
    }

    if (MarkBottom > MarkTop) {
        UiMark(U, L->ListX, MarkTop, L->ListW, MarkBottom - MarkTop);
    }
}

static void UiDrawListAll(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;

    UiDrawListRegion(
        U,
        Menu,
        L->ListTop,
        L->ListTop + (UINT32)L->VisibleRows * L->Pitch
    );
}

static void UiDrawScrollbar(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;

    if (Menu->Count <= L->VisibleRows) {
        return;
    }

    UINT32 Rows = (UINT32)L->VisibleRows;
    UINT32 Count = (UINT32)Menu->Count;

    UINT32 X = L->ListX + L->ListW + 10 * S;
    UINT32 W = 2 * S;
    UINT32 TrackH = Rows * L->Pitch - L->RowGap;

    UINT32 ThumbH = TrackH * Rows / Count;

    if (ThumbH < 12 * S) {
        ThumbH = 12 * S;
    }

    UINT32 Range = Count - Rows;
    UINT32 ThumbY = L->ListTop +
        (TrackH - ThumbH) * (UINT32)U->FirstVisible / Range;

    UiRect(U, X - S, L->ListTop, W + 2 * S, TrackH, COL_CARD);
    UiRoundRect(U, X, L->ListTop, W, TrackH, S, COL_CARD_BORDER);
    UiRoundRect(U, X, ThumbY, W, ThumbH, S, COL_ACCENT_LIGHT);

    UiMark(U, X - S, L->ListTop, W + 2 * S, TrackH);
}

/*
   One animation step of the pill. Returns TRUE if it drew.

   Ease-out that settles in about 6-7 frames. Long jumps
   (PgUp / PgDn / Home / End) move faster so they never feel
   sluggish.
*/

static BOOLEAN UiStepPill(UI_STATE *U, BOOT_MENU *Menu)
{
    INT32 Diff = U->PillTarget - U->PillY;

    if (Diff == 0) {
        return FALSE;
    }

    INT32 Abs = Diff < 0 ? -Diff : Diff;
    INT32 Percent = (Abs > (INT32)(2 * U->L.Pitch)) ? 70 : 50;

    INT32 Step = (Abs * Percent + 99) / 100;

    if (Step < 1) {
        Step = 1;
    }

    if (Step > Abs) {
        Step = Abs;
    }

    if (Diff < 0) {
        Step = -Step;
    }

    INT32 Old = U->PillY;

    U->PillY = Old + Step;

    INT32 Lo = Old < U->PillY ? Old : U->PillY;
    INT32 Hi = Old < U->PillY ? U->PillY : Old;

    UiDrawListRegion(
        U,
        Menu,
        (UINT32)Lo,
        (UINT32)Hi + U->L.RowH
    );

    return TRUE;
}

/* =========================================================
   ANIMATED ACCENTS
   ========================================================= */

/* Thin line under the header with a light sweeping across it */

static void UiDrawShine(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;

    UiRect(U, L->ListX, L->LineY, L->ListW, L->LineH, COL_CARD_BORDER);

    UINT32 SweepW = L->ListW / 3;

    if (SweepW >= 16) {

        UINT32 Cycle = L->ListW + SweepW;
        INT32 P = (INT32)((U->Frame * 6 * L->Scale) % Cycle) - (INT32)SweepW;
        UINT32 Seg = SweepW / 8;

        for (UINT32 j = 0; j < 8; j++) {

            INT32 X0 = P + (INT32)(j * Seg);
            INT32 X1 = X0 + (INT32)Seg;

            if (X1 <= 0 || X0 >= (INT32)L->ListW) {
                continue;
            }

            if (X0 < 0) {
                X0 = 0;
            }

            if (X1 > (INT32)L->ListW) {
                X1 = (INT32)L->ListW;
            }

            UINT32 Tri = (j < 4 ? j + 1 : 8 - j) * 255 / 4;

            UiRect(
                U,
                L->ListX + (UINT32)X0,
                L->LineY,
                (UINT32)(X1 - X0),
                L->LineH,
                UiBlend(COL_CARD_BORDER, COL_ACCENT_LIGHT, Tri)
            );
        }
    }

    UiMark(U, L->ListX, L->LineY, L->ListW, L->LineH);
}

/* Pulsing dot next to the tagline */

static void UiDrawPulse(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;

    UINT32 T = (UINT32)(UiSin(U->Frame * 5) + 256) * 255 / 512;

    UiRoundRect(
        U,
        L->PulseX,
        L->TaglineY + S,
        6 * S, 6 * S,
        3 * S,
        UiBlend(COL_ACCENT_DIM, COL_ACCENT_LIGHT, T)
    );

    UiMark(U, L->PulseX, L->TaglineY + S, 6 * S, 6 * S);
}

/*
   Striped sphere. Every slice is drawn as
   [background | slice | background] so each pixel is written
   exactly once per frame.
*/

static void UiDrawSphere(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;
    UINT32 N = L->SphereSlices;

    if (N == 0) {
        return;
    }

    UINT32 S = L->Scale;
    UINT32 Step = L->SphereStep;
    INT32 R = (INT32)L->SphereR;
    UINT32 Top = L->SphereCY - L->SphereR;

    INT32 BoxL = (INT32)L->SphereBoxX;
    INT32 BoxR = BoxL + (INT32)L->SphereBoxW;

    INT32 Breath = UiSin(U->Frame * 3) / 24;
    INT32 Glint = (INT32)((U->Frame / 2) % (N + 12)) - 6;

    for (UINT32 k = 0; k < N; k++) {

        UINT32 Y = Top + k * Step;

        /* Gaps widen towards the bottom */

        UINT32 Gap = S + (k * 3 * S) / N;
        UINT32 H = (Step > Gap + S) ? Step - Gap : S;

        /* Circle profile */

        INT32 Dy = (INT32)(k * Step + Step / 2) - R;
        INT32 HW = (INT32)UiISqrt((UINT32)(R * R - Dy * Dy));

        HW = HW * (256 + Breath) / 256;

        /* Horizontal wobble */

        INT32 Off =
            (UiSin(U->Frame * 5 + k * 20) * (INT32)(4 * S)) / 256;

        INT32 Left = (INT32)L->SphereCX + Off - HW;
        INT32 Right = Left + 2 * HW;

        if (Left < BoxL) {
            Left = BoxL;
        }

        if (Right > BoxR) {
            Right = BoxR;
        }

        if (Right < Left) {
            Right = Left;
        }

        /* Flowing colour + travelling glint */

        UINT32 Color = UiPalette(((k * 160) / N + U->Frame) & 255);

        INT32 D = (INT32)k - Glint;

        if (D < 0) {
            D = -D;
        }

        if (D == 0) {
            Color = UiBlend(Color, COL_WHITE, 170);
        }
        else if (D == 1) {
            Color = UiBlend(Color, COL_WHITE, 80);
        }
        else if (D == 2) {
            Color = UiBlend(Color, COL_WHITE, 30);
        }

        UiRect(U, (UINT32)BoxL, Y, (UINT32)(Left - BoxL), H, COL_STAGE);
        UiRect(U, (UINT32)Left, Y, (UINT32)(Right - Left), H, Color);
        UiRect(U, (UINT32)Right, Y, (UINT32)(BoxR - Right), H, COL_STAGE);
    }

    UiMark(U, (UINT32)BoxL, Top, L->SphereBoxW, N * Step);
}

/* =========================================================
   DETAILS PANEL + TOAST
   ========================================================= */

static void UiDetailText(
    UI_STATE *U,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *Text,
    UINT32 MaxW,
    UINT32 Color,
    UINT32 Scale
)
{
    UiText(
        U,
        X,
        Y,
        Text,
        MaxW,
        UiBlend(COL_STAGE, Color, U->DetailFade),
        Scale
    );
}

static void UiDrawDetails(UI_STATE *U, BOOT_MENU *Menu)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;

    UiRect(U, L->DetX, L->DetY, L->DetW, L->DetH, COL_STAGE);
    UiMark(U, L->DetX, L->DetY, L->DetW, L->DetH);

    if (Menu->Count == 0 || Menu->Selected >= Menu->Count) {
        return;
    }

    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Selected];

    /* Slide in from the right while fading in */

    UINT32 Slide = (255 - U->DetailFade) * 10 * S / 255;

    UINT32 X = L->DetX + Slide;
    UINT32 W = L->DetW - Slide;

    UINT32 Col = L->DetW / 2;
    UINT32 ColW = Col > 12 * S ? Col - 12 * S : 0;
    UINT32 X2 = L->DetX + Col + Slide;

    UiDetailText(U, X, L->DetY, L"SELECTED", W, COL_ACCENT_LIGHT, S);

    UiDetailText(
        U, X, L->DetY + 14 * S,
        Entry->Name, W, COL_TEXT, 2 * S
    );

    UiDetailText(U, X, L->DetY + 42 * S, L"TYPE", ColW, COL_DIM, S);
    UiDetailText(U, X2, L->DetY + 42 * S, L"SOURCE", ColW, COL_DIM, S);

    UiDetailText(
        U, X, L->DetY + 56 * S,
        UiTypeName(Entry->Type), ColW, COL_MUTED, S
    );

    UiDetailText(
        U, X2, L->DetY + 56 * S,
        UiTypeSource(Entry->Type), ColW, COL_MUTED, S
    );

    /* Third row depends on the entry type */

    const CHAR16 *Label = L"STATUS";
    const CHAR16 *Value = L"NOT AVAILABLE";
    UINT32 ValueColor = COL_WARN;

    switch (Entry->Type) {

        case BOOT_ENTRY_EFI_APPLICATION:
            Label = L"EFI FILE PATH";
            Value = Entry->Path;
            ValueColor = COL_MUTED;
            break;

        case BOOT_ENTRY_ORIGIN:
            Label = L"STATUS";
            Value = L"READY TO BOOT";
            ValueColor = COL_OK;
            break;

        case BOOT_ENTRY_REBOOT:
            Label = L"ACTION";
            Value = L"RESTART THE COMPUTER";
            ValueColor = COL_MUTED;
            break;

        case BOOT_ENTRY_SHUTDOWN:
            Label = L"ACTION";
            Value = L"POWER OFF THE COMPUTER";
            ValueColor = COL_MUTED;
            break;

        default:
            break;
    }

    UiDetailText(U, X, L->DetY + 80 * S, Label, W, COL_DIM, S);
    UiDetailText(U, X, L->DetY + 94 * S, Value, W, ValueColor, S);
}

static void UiDrawToast(UI_STATE *U)
{
    UI_LAYOUT *L = &U->L;
    UINT32 S = L->Scale;

    UiRect(U, L->ToastX, L->ToastY, L->ToastW, L->ToastH, COL_STAGE);
    UiMark(U, L->ToastX, L->ToastY, L->ToastW, L->ToastH);

    if (U->Message == NULL) {
        return;
    }

    UiRoundRect(
        U,
        L->ToastX, L->ToastY, L->ToastW, L->ToastH,
        10 * S,
        UiBlend(COL_STAGE, U->MessageColor, 110)
    );

    UINT32 B = (S + 1) / 2;

    UiRoundRect(
        U,
        L->ToastX + B, L->ToastY + B,
        L->ToastW - 2 * B, L->ToastH - 2 * B,
        10 * S - B,
        UiBlend(COL_STAGE, U->MessageColor, 30)
    );

    UiRoundRect(
        U,
        L->ToastX + 12 * S, L->ToastY + 7 * S,
        6 * S, 6 * S,
        3 * S,
        U->MessageColor
    );

    UiText(
        U,
        L->ToastX + 26 * S,
        L->ToastY + 6 * S,
        U->Message,
        L->ToastW > 38 * S ? L->ToastW - 38 * S : 0,
        U->MessageColor,
        S
    );
}

static void UiSetToast(
    UI_STATE *U,
    const CHAR16 *Message,
    UINT32 Color,
    BOOLEAN Draw
)
{
    U->Message = Message;
    U->MessageColor = Color;
    U->MessageTimer = UI_TOAST_FRAMES;

    if (Draw) {
        UiDrawToast(U);
        UiFlush(U);     /* must be visible before a blocking action */
    }
}

/* =========================================================
   FULL REDRAW + FADES
   ========================================================= */

static void UiDrawAll(UI_STATE *U, BOOT_MENU *Menu)
{
    UiDrawBackground(U);
    UiDrawCard(U);
    UiDrawHeader(U, Menu);
    UiDrawFooter(U);
    UiDrawListAll(U, Menu);
    UiDrawScrollbar(U, Menu);
    UiDrawStageStatic(U);
    UiDrawShine(U);
    UiDrawPulse(U);
    UiDrawSphere(U);
    UiDrawDetails(U, Menu);
    UiDrawToast(U);

    UiMark(U, 0, 0, U->L.ScreenW, U->L.ScreenH);
}

/* Fade in (In = TRUE) or out (In = FALSE) while animating */

static void UiFade(
    EFI_SYSTEM_TABLE *SystemTable,
    UI_STATE *U,
    BOOT_MENU *Menu,
    UINT32 Frames,
    BOOLEAN In
)
{
    if (Frames == 0) {
        U->Fade = In ? 255 : 0;
        return;
    }

    /* Very large screens: fewer, bigger steps keep it quick */

    if ((UINT64)U->L.ScreenW * U->L.ScreenH > 3000000ULL) {
        Frames = (Frames + 1) / 2;
    }

    for (UINT32 i = 1; i <= Frames; i++) {

        UINT32 T = i * 255 / Frames;

        if (In) {
            /* ease-out */
            UINT32 Inv = 255 - T;
            U->Fade = 255 - (Inv * Inv) / 255;
        }
        else {
            U->Fade = 255 - T;
        }

        U->Frame++;

        UiDrawAll(U, Menu);
        UiFlush(U);
        UiWaitFrame(SystemTable);
    }

    U->Fade = In ? 255 : 0;
}

static void UiDrainKeys(EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_INPUT_KEY Key;
    UINT32 Count = 0;

    while (Count < 64 && UiPollKey(SystemTable, &Key) == EFI_SUCCESS) {
        Count++;
    }
}

/* Used after an external application returned: redo everything */

static void UiRecover(
    EFI_SYSTEM_TABLE *SystemTable,
    UI_STATE *U,
    BOOT_MENU *Menu
)
{
    UiDrainKeys(SystemTable);

    GraphicsClear(U->Gop, 0x00000000);

    /* The other application may have changed the video mode */

    UiShadowInit(U);
    UiComputeLayout(U, Menu);
    UiEnsureVisible(U, Menu);

    U->PillTarget = UiPillTarget(U, Menu);
    U->PillY = U->PillTarget;
    U->DetailFade = 255;
    U->Fade = 255;

    UiDrawAll(U, Menu);
    UiFlush(U);
}

/* =========================================================
   ACTIVATE SELECTED ENTRY
   Returns TRUE when the menu should exit (ORIGIN chosen).
   ========================================================= */

static BOOLEAN UiActivate(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    UI_STATE *U,
    BOOT_MENU *Menu
)
{
    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Selected];
    EFI_STATUS Status;

    switch (Entry->Type) {

        case BOOT_ENTRY_ORIGIN:

            /* Continue ORIGIN kernel loading */

            UiSetToast(U, L"LOADING ORIGIN KERNEL", COL_INFO, FALSE);
            U->MessageTimer = 0xFFFF;

            UiFade(SystemTable, U, Menu, UI_OUTRO_FRAMES, FALSE);

            return TRUE;

        case BOOT_ENTRY_REBOOT:

            UiSetToast(U, L"RESTARTING SYSTEM", COL_WARN, TRUE);

            (void)BootActionReboot(SystemTable);

            /* Only reached when the restart did not happen */

            UiSetToast(U, L"RESTART FAILED", COL_ERR, TRUE);
            break;

        case BOOT_ENTRY_SHUTDOWN:

            UiSetToast(U, L"SHUTTING DOWN", COL_WARN, TRUE);

            (void)BootActionShutdown(SystemTable);

            UiSetToast(U, L"SHUTDOWN FAILED", COL_ERR, TRUE);
            break;

        case BOOT_ENTRY_FIRMWARE_SETTINGS:

            UiSetToast(U, L"REQUESTING FIRMWARE SETUP", COL_INFO, TRUE);
            Status = BootActionFirmwareSettings(SystemTable);
            UiSetToast(U, L"FIRMWARE SETUP REQUEST FAILED", COL_ERR, TRUE);
            (void)Status;
            break;

        case BOOT_ENTRY_EFI_APPLICATION:

            UiSetToast(U, L"LAUNCHING EFI APPLICATION", COL_INFO, TRUE);

            Status = BootActionLaunch(
                ImageHandle,
                Entry->DeviceHandle,
                Entry->Path,
                SystemTable
            );

            if (Status == EFI_SUCCESS) {
                UiSetToast(U, L"APPLICATION EXITED", COL_OK, FALSE);
            }
            else {
                UiSetToast(U, L"EFI APPLICATION LAUNCH FAILED", COL_ERR, FALSE);
            }

            UiRecover(SystemTable, U, Menu);
            break;

        case BOOT_ENTRY_FIRMWARE:

            UiSetToast(U, L"STARTING FIRMWARE BOOT ENTRY", COL_INFO, TRUE);

            Status = BootActionLaunchDevicePath(
                ImageHandle,
                Entry->DevicePath,
                SystemTable
            );

            if (Status == EFI_SUCCESS) {
                UiSetToast(U, L"BOOT APPLICATION RETURNED", COL_OK, FALSE);
            }
            else {
                UiSetToast(U, L"FIRMWARE ENTRY FAILED TO START", COL_ERR, FALSE);
            }

            /* Rebuild the screen if the selected EFI app returns. */
            UiRecover(SystemTable, U, Menu);
            break;

        default:

            UiSetToast(U, L"UNSUPPORTED BOOT OPTION", COL_WARN, TRUE);
            break;
    }

    return FALSE;
}

#if UI_DEBUG
static void UiDrawDebug(UI_STATE *U)
{
    CHAR16 B[48];
    UINTN N = 0;
    const CHAR16 *Mode = U->Shadow ? L"BACKBUFFER" : L"DIRECT";

    while (*Mode) {
        B[N++] = *Mode++;
    }

    B[N++] = L' ';
    B[N++] = L'L';
    B[N++] = L'A';
    B[N++] = L'T';
    B[N++] = L'E';
    B[N++] = L' ';
    N += UiUtoa(B + N, gUiLate);
    B[N++] = L'/';
    N += UiUtoa(B + N, gUiFrames);
    B[N] = L'\0';

    UiRect(U, 0, 0, 200, 12, COL_BG_TOP);
    UiText(U, 4, 2, B, 196, COL_WARN, 1);
    UiMark(U, 0, 0, 200, 12);

    gUiFrames = 0;
    gUiLate = 0;
}
#endif

/* =========================================================
   BOOT MENU
   ========================================================= */

EFI_STATUS BootMenuRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop
)
{
    if (
        SystemTable == NULL ||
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

    /*
       Add built-in options first.

       This reserves room for ORIGIN, Restart and Shutdown
       even when many EFI applications are discovered.
    */

    AddMenuEntry(
        &Menu,
        L"ORIGIN OS",
        BOOT_ENTRY_ORIGIN
    );

    AddMenuEntry(
        &Menu,
        L"RESTART",
        BOOT_ENTRY_REBOOT
    );

    AddMenuEntry(
        &Menu,
        L"SHUTDOWN",
        BOOT_ENTRY_SHUTDOWN
    );

    AddMenuEntry(
        &Menu,
        L"FIRMWARE SETUP",
        BOOT_ENTRY_FIRMWARE_SETTINGS
    );

    /* Discover firmware BootOrder entries and fallback EFI applications */

    Status = BootDiscoveryScan(
        SystemTable,
        &Menu
    );

    if (
        Status != EFI_SUCCESS &&
        Status != EFI_NOT_FOUND
    ) {
        return Status;
    }

    /* Initialise UI state */

    Ui.Gop = Gop;
    Ui.Target = Gop;
    Ui.ST = SystemTable;
    Ui.Fade = 255;
    Ui.Frame = 0;
    Ui.FirstVisible = 0;
    Ui.DetailFade = 255;
    Ui.Message = NULL;
    Ui.MessageColor = COL_INFO;
    Ui.MessageTimer = 0;
    Ui.DirtyCount = 0;

    /* Intro */

    Status = GraphicsClear(Gop, 0x00000000);

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    UiShadowInit(&Ui);
    UiComputeLayout(&Ui, &Menu);
    UiEnsureVisible(&Ui, &Menu);

    Ui.PillTarget = UiPillTarget(&Ui, &Menu);
    Ui.PillY = Ui.PillTarget;

    UiTimerStart(SystemTable);

    if (UI_INTRO_FRAMES > 0) {
        Ui.Fade = 0;
        UiFade(SystemTable, &Ui, &Menu, UI_INTRO_FRAMES, TRUE);
    }
    else {
        UiDrawAll(&Ui, &Menu);
        UiFlush(&Ui);
    }

    /* =====================================================
       MAIN LOOP  (non-blocking input + animation frames)

       Per frame:  input -> state -> draw into back buffer
                   -> ONE flush to the screen -> wait for tick
       ===================================================== */

    while (1) {

        UINTN SelBefore = Menu.Selected;
        UINTN FirstBefore = Ui.FirstVisible;

        BOOLEAN Activate = FALSE;
        UINT32 Polled = 0;

        EFI_INPUT_KEY Key;

        /* ---------- input ---------- */

        while (
            Polled < 8 &&
            UiPollKey(SystemTable, &Key) == EFI_SUCCESS
        ) {
            Polled++;

            UINTN Page = Ui.L.VisibleRows;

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

        /* ---------- selection changed ---------- */

        BOOLEAN SelChanged = (Menu.Selected != SelBefore);
        BOOLEAN Scrolled = FALSE;
        BOOLEAN PillMoved = FALSE;

        if (SelChanged) {

            UiEnsureVisible(&Ui, &Menu);

            Scrolled = (Ui.FirstVisible != FirstBefore);

            Ui.PillTarget = UiPillTarget(&Ui, &Menu);

            /* Restart the details fade from a partial value so the
               text never blinks out while a key is held down */

            Ui.DetailFade = UI_DETAIL_START;

            UiDrawCounter(&Ui, &Menu);
        }

        if (Scrolled) {

            /* List window moved: redraw it in one go */

            Ui.PillY = Ui.PillTarget;
            PillMoved = TRUE;

            UiDrawListAll(&Ui, &Menu);
            UiDrawScrollbar(&Ui, &Menu);
        }
        else {
            PillMoved = UiStepPill(&Ui, &Menu);
        }

        /* ---------- enter pressed ---------- */

        if (Activate) {

            UiFlush(&Ui);

            if (UiActivate(ImageHandle, SystemTable, &Ui, &Menu)) {

                UiFlush(&Ui);
                UiTimerStop(SystemTable);
                UiShadowFree(&Ui);

                return EFI_SUCCESS;
            }
        }

        /* ---------- animations ---------- */

        Ui.Frame++;

        /* While the user is navigating, spend the whole frame on
           the pill and details; ambient animation resumes after. */

        BOOLEAN Busy = PillMoved || SelChanged || (Polled > 0);

        if (!Busy) {

            UiDrawShine(&Ui);
            UiDrawPulse(&Ui);

            /* Big screens: the sphere is expensive, update it less */

            UINT32 SphereEvery =
                ((UINT64)Ui.L.ScreenW * Ui.L.ScreenH > 2500000ULL)
                ? 4
                : UI_SPHERE_EVERY;

            if ((Ui.Frame % SphereEvery) == 0) {
                UiDrawSphere(&Ui);
            }
        }

#if UI_DEBUG
        if (gUiFrames >= 60) {
            UiDrawDebug(&Ui);
        }
#endif

        if (Ui.DetailFade < 255) {

            Ui.DetailFade += UI_DETAIL_STEP;

            if (Ui.DetailFade > 255) {
                Ui.DetailFade = 255;
            }

            UiDrawDetails(&Ui, &Menu);
        }

        if (Ui.Message != NULL) {

            if (Ui.MessageTimer > 0) {
                Ui.MessageTimer--;
            }

            if (Ui.MessageTimer == 0) {
                Ui.Message = NULL;
                UiDrawToast(&Ui);
            }
        }

        /* ---------- present + pace ---------- */

        UiFlush(&Ui);
        UiWaitFrame(SystemTable);
    }
}
