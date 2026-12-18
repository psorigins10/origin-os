# Kernel shell and log commands

When the kernel boots it shows an `orixin>` prompt. Type on a keyboard
that is supported by the active input driver. Nothing noisy is printed at boot: every kernel log line is
**recorded** per component and you ask to see it when you need it.

Build and run exactly as before:

```sh
cmake --preset default
cmake --build build --target run
```

## Commands

| Command | What it does |
|---|---|
| `help` | list commands |
| `clear` | clear the screen |
| `log` | enter **log mode** (prompt becomes `log>`, drop the word `log`; `exit` leaves) |
| `log list` | list the components, how many lines each holds, and live-watch state |
| `log show <component\|all> [options]` | print recorded lines, oldest first |
| `log watch <component\|all> [sink]` | stream new lines live as they happen |
| `log unwatch [component\|all]` | stop streaming |
| `log clear <component\|all>` | forget recorded lines |

## Where output goes

| Flag | Output |
|---|---|
| `--display` (default) | the framebuffer display, in QEMU or on physical hardware |
| `--serial` | the COM1 UART; a physical serial terminal or a hypervisor serial redirect can receive it |
| `--both` | framebuffer display and COM1 UART |

Other options for `show`: `--level error|warn|info|debug|trace` hides
noisier lines, and `-n <count>` prints only the newest lines.

## Examples

```text
orixin> log list
orixin> log show memory --serial            # memory map in your terminal
orixin> log show memory --both --level info   # totals on both outputs
orixin> log show mouse -n 20 --display
orixin> log watch mouse --serial            # live mouse events in the terminal
orixin> log unwatch
orixin> log
log> show keyboard --serial
log> exit
```

Components: `boot`, `memory` (alias `mm`), `cpu`, `irq`, `timer` (`pit`),
`ps2`, `keyboard` (`kbd`), `mouse`, `video`, `console`, `serial`, plus
`all`, which merges every component in time order.

Each component keeps its newest 256 lines. `--serial` requires a serial
terminal connected to COM1. The QEMU `run` target redirects its emulated
COM1 to the launching terminal (`-serial stdio`).

## Writing logs in kernel code

```c
#include "orixin/log/log.h"

KLOG_INFO(MM, "usable memory: %lu MiB", (unsigned long)mib);
KLOG_DEBUG(MOUSE, "wheel up by %d", n);
KLOG_TRACE(KBD, "raw scancode 0x%02x", (unsigned)byte);
```

`KLOG_<LEVEL>(CHANNEL, "printf format", ...)`. Levels are `ERROR`, `WARN`,
`INFO`, `DEBUG`, `TRACE`. Channels are `BOOT MM CPU IRQ PIT PS2 KBD MOUSE
VIDEO CONSOLE SERIAL`. Formats: `%c %s %d %i %u %x %X %o %p %%`, flags `0`
and `-`, a width, and `l`, `ll`, `z`.

To add a component: add it to `orixin_log_channel_t` in
`include/orixin/log/log.h` and to the `info[]` table in `kernel/log/log.c`.

Logging is safe in interrupt handlers: it only copies a line into the
component's ring buffer. Writing to the screen or serial port happens
from the kernel main loop, so logging cannot delay or corrupt keyboard
and mouse handling.

## Keyboard hardware support

The current kernel input driver supports keyboards exposed through a
legacy i8042/PS/2 controller. It resets the keyboard, checks the ACK and
BAT self-test responses, enables scanning, and then receives input on IRQ 1.
Some newer UEFI systems expose only USB keyboards and do not provide a
legacy PS/2 controller; those systems require the not-yet-implemented USB
xHCI/HID driver and will report that PS/2 input is unavailable.
