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

#ifndef BOOT_TUNABLES_TYPES_H
#define BOOT_TUNABLES_TYPES_H

#include <uefi/protocols/efi_graphics_output.h>
#include <uefi/efi_system_table.h>
#include <stdbool.h>

/*
* Maximum number of entries that can be stored in the boot menu.
*/
#define BOOT_MENU_MAX_ENTRIES 32

/*
 * Change to True for automatic boot discovery scan
 * for available bootables
 */
#define BOOT_DISCOVERY_SCAN false

/*
 * Hotkey that opens the boot menu.
 *
 * When BOOT_MENU_HOTKEY_ENABLED is true, the loader listens for the
 * hotkey right after it starts, the same way firmware listens for
 * F2 or DEL. The menu is shown only if the key is pressed at least
 * BOOT_MENU_HOTKEY_PRESSES times within BOOT_MENU_HOTKEY_WINDOW_MS.
 * Otherwise the menu is skipped and the kernel loads in normal mode.
 *
 * Set BOOT_MENU_HOTKEY_ENABLED to false to always show the menu.
 */
#define BOOT_MENU_HOTKEY_ENABLED      false
/*
 * Seconds the boot menu waits before booting ORIGIN_BOOT_MODE_NORMAL
 * on its own. Counted from the moment the menu starts. Any key press
 * cancels it. Set to 0 to disable the auto-boot.
 */
#define BOOT_MENU_COOLDOWN            3
#define BOOT_MENU_HOTKEY_CHAR         L'o'   /* matched case-insensitive */
#define BOOT_MENU_HOTKEY_PRESSES      3
#define BOOT_MENU_HOTKEY_WINDOW_MS    2000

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
    UINT32 S;                       /* base layout unit (1..8)           */
    UINT32 RowPx;                   /* list label size (em, pixels)      */
    UINT32 DescPx;                  /* description size                  */
    UINT32 SmallPx;                 /* subtitle and footer size          */
    UINT32 WordPx;                  /* wordmark size                     */
    UINT32 W, H;

    UINT32 CenterX;

    UINT32 WordY, WordTrack;        /* wordmark                          */
    UINT32 SubY;                    /* "BOOT MANAGER"                    */

    UINT32 ListX, ListW, ListTop, ListH;
    UINT32 RowH, RowGap, Pitch;
    UINTN  Visible;

    UINT32 RuleY, RuleH, DescY;
    UINT32 FootY, FootMargin;
    UINT32 CountY;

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

#endif