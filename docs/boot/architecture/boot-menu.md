# ORIGIN Boot Menu

The boot menu is the first thing a person sees. It is drawn by
`bootloader/src/boot/boot_menu.c` on top of the UEFI Graphics Output Protocol.

The design goal is "less is more": one centered column, one accent colour, a
short fade-in, and a highlight that glides to the selected row. Nothing moves
while you are not interacting with it.

## Entries

| Entry | What it does |
|---|---|
| **Boot ORIGIN OS** | Normal boot. Meant to start the graphical desktop (not written yet; the kernel falls back to the terminal for now). |
| **Boot ORIGIN OS - Debug Mode** | Boots into the developer terminal with the full kernel log on screen and COM1. |
| **Restart** | Resets the computer through UEFI Runtime Services. |
| **Shutdown** | Powers off through UEFI Runtime Services. |
| **Firmware Setup** | Asks the firmware to open its setup screen on the next reset. |
| *Other entries* | UEFI `BootOrder` entries and fallback EFI applications found by `BootDiscoveryScan()`, listed after the built-in ones. |

The built-in entries are always added first, so they are present even when many
other entries are discovered. The list holds up to 32 entries and scrolls when
it does not fit the screen.

When an entry returns (an EFI application exits, or a restart is refused), the
menu rebuilds the screen and shows a short status line in place of the
description: green for success, red for failure.

## Keys

| Key | Action |
|---|---|
| Up / Down | Move the selection |
| Home / End | First / last entry |
| Page Up / Page Down | Move by one screenful |
| Enter | Run the selected entry |

## Choosing the boot mode

The menu stores the selection and the boot flow reads it with:

```c
UINT32 BootMenuGetBootMode(void);   /* ORIGIN_BOOT_MODE_NORMAL or _DEBUG */
```

The boot flow puts the value into `ORIGIN_BOOT_INFO.boot_mode` and the command
line. See the [boot protocol](boot-protocol.md). `BootMenuRun()` keeps its
original signature.

## Layout

All sizes derive from one glyph scale `S`, so the layout is the same shape on
every screen:

| Screen height | S |
|---|---|
| 480 | 1 |
| 720 | 2 |
| 1080 | 3 |
| 1440 | 4 |
| 2160 | 6 |

Narrow screens are limited by width instead. From top to bottom: the wordmark,
the "BOOT MANAGER" caption, the list, a hairline, and a one-line description of
the selected entry. The footer shows the bootloader version and the key hints.
The column sits slightly above the optical center. The font is the bootloader's
5x7 bitmap font, drawn upper-case with letter spacing.

## Motion

| Element | Motion | Time constant |
|---|---|---|
| Intro | Wordmark rises and fades, rows stagger in, then the description and footer | about 0.9 s in total |
| Highlight | Glides to the selected row | 55 ms (half that on long jumps) |
| Row text | Brightens and shifts 3 px as it becomes selected, dims when it is not | 60 ms |
| List | Scrolls to keep the selection visible; rows fade at the top and bottom edge | 70 ms |
| Description | Fades and slides in when the selection changes | 85 ms |
| Outro | Everything fades to the background before the menu hands over | 0.17 s |

Easing is exponential and time-based, so the motion never overshoots.

## How it stays smooth

- **Back buffer and diff flush.** All drawing goes to a RAM buffer. A second RAM
  copy (`Front`) mirrors what is on screen, and a flush writes only pixels that
  changed, in 64-bit chunks. The framebuffer is never read, which matters on
  real hardware where it is uncached or write-combined.
- **Damage regions.** Only the list is redrawn while it animates and only the
  description while it fades. A navigation frame touches about 2% of a 1080p
  screen at the most in the host test.
- **Real clock.** The TSC is calibrated once against `Stall()`. If calibration
  gives an implausible value, the menu falls back to a fixed step per frame.
  Animation advances by elapsed time, so a slow frame makes the next step
  larger instead of making motion run late. After an idle period one nominal
  frame is used so the first step of a new motion does not jump.
- **Event-driven loop.** The loop sleeps in `WaitForEvent()`. While something
  animates it waits on a 60 Hz timer and the key event; when idle it waits on
  the key event only. A key press wakes it immediately and an idle menu uses
  no CPU.
- **Fallback.** If the back buffer cannot be allocated or the GOP pixel format
  is not RGBX/BGRX, the menu draws directly through `GraphicsFillRect()`.

## Tuning

Constants at the top of `boot_menu.c`:

| Constant | Meaning |
|---|---|
| `UI_INTRO_US`, `UI_OUTRO_US` | Fade-in and fade-out length |
| `UI_TAU_HIGHLIGHT`, `UI_TAU_ROW`, `UI_TAU_SCROLL`, `UI_TAU_DESC` | Easing time constants (smaller is snappier) |
| `UI_STATUS_US` | How long a status line stays |
| `COL_*` | Palette |

## Testing without a VM

`tests/boot-menu-host/` builds `boot_menu.c` and `boot_info.c` for the host with
a fake UEFI firmware, a fake framebuffer, a fake clock and scripted key presses,
and writes screenshots. See its README. It checks layout, animation, scrolling,
pixel formats and the boot information fields. It does not replace a run under
QEMU/OVMF or on real hardware: timer behaviour, TSC calibration and framebuffer
write speed can only be judged there.
