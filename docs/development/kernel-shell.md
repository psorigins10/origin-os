# Kernel shell and log commands

When the kernel boots it shows an `origin>` prompt. Type in the QEMU
window. Nothing noisy is printed at boot: every kernel log line is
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
| `--qemu` (default) | the QEMU window |
| `--console` (also `--terminal`) | the host terminal: Linux terminal, PowerShell, WSL |
| `--screen` (also `--both`) | both of the above |

Other options for `show`: `--level error|warn|info|debug|trace` hides
noisier lines, and `-n <count>` prints only the newest lines.

## Examples

```text
origin> log list
origin> log show memory --console            # memory map in your terminal
origin> log show memory --screen --level info   # totals on both outputs
origin> log show mouse -n 20 --qemu
origin> log watch mouse --console            # live mouse events in the terminal
origin> log unwatch
origin> log
log> show keyboard --console
log> exit
```

Components: `boot`, `memory` (alias `mm`), `cpu`, `irq`, `timer` (`pit`),
`ps2`, `keyboard` (`kbd`), `mouse`, `video`, `console`, `serial`, plus
`all`, which merges every component in time order.

Each component keeps its newest 256 lines. `--console` needs QEMU's serial
port connected to your terminal, which `cmake --build build --target run`
already does (`-serial stdio`).

## Writing logs in kernel code

```c
#include "origin/log/log.h"

KLOG_INFO(MM, "usable memory: %lu MiB", (unsigned long)mib);
KLOG_DEBUG(MOUSE, "wheel up by %d", n);
KLOG_TRACE(KBD, "raw scancode 0x%02x", (unsigned)byte);
```

`KLOG_<LEVEL>(CHANNEL, "printf format", ...)`. Levels are `ERROR`, `WARN`,
`INFO`, `DEBUG`, `TRACE`. Channels are `BOOT MM CPU IRQ PIT PS2 KBD MOUSE
VIDEO CONSOLE SERIAL`. Formats: `%c %s %d %i %u %x %X %o %p %%`, flags `0`
and `-`, a width, and `l`, `ll`, `z`.

To add a component: add it to `origin_log_channel_t` in
`include/origin/log/log.h` and to the `info[]` table in `kernel/log/log.c`.

Logging is safe in interrupt handlers: it only copies a line into the
component's ring buffer. Writing to the screen or serial port happens
from the kernel main loop, so logging cannot delay or corrupt keyboard
and mouse handling.
