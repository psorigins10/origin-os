# Kernel logging and build presets

Kernel debug output is no longer switched on and off by editing source
files. You pick a **log preset** when you configure the build, and the
kernel is compiled with exactly those logs. You also choose **where** the
logs appear.

```sh
cmake --preset memory            # memory-map logs, QEMU window + terminal
cmake --preset input-serial      # keyboard/mouse logs, terminal only
cmake --build build --target run
```

Switching presets re-configures the same `build/` directory and rebuilds
only the kernel. Use `cmake --preset <name> --fresh` if you previously
passed extra `-D` overrides and want to drop them.

## Where logs go (sinks)

| Sink     | Shows up in                                   | QEMU wiring                  |
|----------|-----------------------------------------------|------------------------------|
| `screen` | framebuffer console (QEMU window / real screen) | `-serial file:build/serial.log` |
| `serial` | COM1 = your Linux / Windows terminal          | `-serial stdio`              |
| `both`   | both of the above (the default)               | `-serial stdio`              |

Every topic has three presets: `<topic>` (both), `<topic>-screen`,
`<topic>-serial`. Or set it explicitly:

```sh
cmake --preset memory -DORIGIN_LOG_SINKS=serial
```

Notes:

- Fatal exceptions and boot errors are **always** written to both outputs,
  whatever sink you picked, so a crash is never hidden.
- With `screen`, COM1 is written to `build/serial.log` instead of the
  terminal, so nothing is lost.
- `-DORIGIN_QEMU_HEADLESS=ON` runs QEMU without a window (terminal only).
- Serial colors use ANSI codes: on by default, off on native Windows.
  Override with `-DORIGIN_LOG_ANSI=ON|OFF`.

## Presets

| Preset       | Level | Channels                                   | Use it to debug        |
|--------------|-------|--------------------------------------------|------------------------|
| `quiet`      | error | none                                       | clean screen           |
| `default`    | info  | BOOT MM CPU IRQ PS2 KBD MOUSE              | everyday work          |
| `boot`       | info  | every channel                              | whole boot sequence    |
| `memory`     | debug | BOOT MM                                    | UEFI memory map        |
| `cpu`        | debug | BOOT CPU                                   | GDT / TSS / IDT        |
| `interrupts` | debug | BOOT CPU IRQ PIT                           | PIC, IRQs, timer       |
| `input`      | debug | BOOT PS2 KBD MOUSE                         | keys, buttons, wheel   |
| `keyboard`   | trace | BOOT PS2 KBD                               | raw scancodes          |
| `mouse`      | trace | BOOT PS2 MOUSE                             | raw packets, motion    |
| `video`      | debug | BOOT VIDEO CONSOLE                         | framebuffer / console  |
| `drivers`    | debug | BOOT IRQ PIT PS2 KBD MOUSE SERIAL          | all drivers            |
| `full`       | debug | every channel                              | everything             |
| `trace`      | trace | every channel                              | very noisy             |

Levels, quietest to noisiest: `error`, `warn`, `info`, `debug`, `trace`.
A message is built in when its channel is enabled **and** its level is at
or below the preset level.

Build your own combination without editing any file:

```sh
cmake --preset default -DORIGIN_LOG_CHANNELS="MM;MOUSE" -DORIGIN_LOG_LEVEL=trace
```

Presets are defined in `cmake/LogPresets.cmake`; the preset list in
`CMakePresets.json` only selects one by name. `cmake --build build --target help-origin`
prints the active configuration.

`ORIGIN_KEYBOARD_ECHO` (default `ON`) controls echoing typed characters.
That is a feature, not a log, so presets do not change it.

## Writing logs in kernel code

```c
#include "origin/log/log.h"

KLOG_INFO(MM, "usable memory: %lu MiB", (unsigned long)mib);
KLOG_DEBUG(MOUSE, "wheel %s by %d", up ? "up" : "down", n);
KLOG_TRACE(KBD, "raw scancode 0x%02x", (unsigned)byte);
```

- Statements that the preset disables are removed by the compiler: zero
  cost, no `#if` needed.
- Formats: `%c %s %d %i %u %x %X %o %p %%`, flags `0` and `-`, a width,
  and `l`, `ll`, `z`. Use `%lu`/`%lx` for `uint64_t` and cast to
  `unsigned long` where the type is not obviously 64-bit.
- To add a channel: add it to `ORIGIN_LOG_ALL_CHANNELS` in
  `cmake/LogPresets.cmake`, to the `origin_log_channel_t` enum, the
  `channel_names` table in `kernel/log/log.c`, and give it a default in
  `include/origin/log/log.h`.
- `printk()` / `printk_color()` / `printkf()` print raw text that is never
  filtered (banner, typing echo) but still obeys the sinks.

### Interrupt safety

Logging is safe in interrupt handlers. Inside an IRQ a message is only
copied into a 256-line queue; the idle loop in `kernel_main` writes it to
the screen and serial port afterwards. This keeps the slow serial port and
framebuffer out of the keyboard and mouse handlers, so heavy logging
(`trace`) cannot make them lose bytes. If the queue ever fills, a
`[LOG] N line(s) dropped` notice is printed.

## Console behaviour

- Output is rendered lazily: a burst of lines repaints one screenful at a
  time instead of the whole screen per line, so large dumps are fast.
- Supported control characters: `\n`, `\r`, `\b` (erase), `\t` (4 columns).
- Mouse wheel up scrolls toward older output, wheel down toward newer.
  Page Up/Down, Home and End also scroll; typing returns to the live end.
