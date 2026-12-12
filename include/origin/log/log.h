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

#ifndef ORIGIN_LOG_LOG_H
#define ORIGIN_LOG_LOG_H

#include "origin/video/color/framebuffer_color.h"

/*
 * ORIGIN OS kernel logging.
 *
 * Every log statement belongs to a CHANNEL (a subsystem such as MM or
 * MOUSE) and has a LEVEL (how noisy it is). Both are decided at BUILD
 * time by the CMake log preset (see cmake/LogPresets.cmake). A disabled
 * statement is removed by the compiler: it costs no code and no time.
 *
 *     KLOG_INFO(MM, "conventional memory: %lu MiB", mib);
 *     KLOG_DEBUG(MOUSE, "wheel delta=%d", delta);
 *     KLOG_TRACE(KBD, "raw scancode 0x%x", byte);
 *
 * Output goes to the sinks chosen at build time:
 *     screen  - the framebuffer console (the QEMU window / real display)
 *     serial  - COM1 (the host terminal when QEMU runs with -serial stdio)
 *     both
 *
 * Logging is IRQ-safe. Statements executed inside an interrupt handler
 * are only queued; the idle loop (origin_log_flush) performs the slow
 * serial and framebuffer writes, so logging never delays the keyboard
 * and mouse interrupt handlers or makes them lose bytes.
 */

/* Severity levels. A statement is built in when level <= ORIGIN_LOG_LEVEL. */
#define ORIGIN_LOG_OFF      0
#define ORIGIN_LOG_ERROR    1
#define ORIGIN_LOG_WARN     2
#define ORIGIN_LOG_INFO     3
#define ORIGIN_LOG_DEBUG    4
#define ORIGIN_LOG_TRACE    5

/* Build configuration produced by CMake (cmake/log_config.h.in). */
#if defined(__has_include)
#  if __has_include("origin/log/log_config.h")
#    include "origin/log/log_config.h"
#  endif
#endif

/*
 * Defaults used when the header is not generated (for example by the
 * host syntax checker). They match the "default" CMake preset.
 */
#ifndef ORIGIN_LOG_LEVEL
#define ORIGIN_LOG_LEVEL        ORIGIN_LOG_INFO
#endif
#ifndef ORIGIN_LOG_SCREEN
#define ORIGIN_LOG_SCREEN       1
#endif
#ifndef ORIGIN_LOG_SERIAL
#define ORIGIN_LOG_SERIAL       1
#endif
#ifndef ORIGIN_LOG_ANSI
#define ORIGIN_LOG_ANSI         0
#endif
#ifndef ORIGIN_KEYBOARD_ECHO
#define ORIGIN_KEYBOARD_ECHO    1
#endif
#ifndef ORIGIN_LOG_PRESET_NAME
#define ORIGIN_LOG_PRESET_NAME  "default"
#endif
#ifndef ORIGIN_LOG_SINKS_NAME
#define ORIGIN_LOG_SINKS_NAME   "both"
#endif
#ifndef ORIGIN_LOG_CHANNELS_NAME
#define ORIGIN_LOG_CHANNELS_NAME "BOOT MM CPU IRQ PS2 KBD MOUSE"
#endif
#ifndef ORIGIN_LOG_LEVEL_NAME
#define ORIGIN_LOG_LEVEL_NAME   "info"
#endif

#ifndef ORIGIN_LOG_CH_BOOT
#define ORIGIN_LOG_CH_BOOT      1
#endif
#ifndef ORIGIN_LOG_CH_MM
#define ORIGIN_LOG_CH_MM        1
#endif
#ifndef ORIGIN_LOG_CH_CPU
#define ORIGIN_LOG_CH_CPU       1
#endif
#ifndef ORIGIN_LOG_CH_IRQ
#define ORIGIN_LOG_CH_IRQ       1
#endif
#ifndef ORIGIN_LOG_CH_PIT
#define ORIGIN_LOG_CH_PIT       0
#endif
#ifndef ORIGIN_LOG_CH_PS2
#define ORIGIN_LOG_CH_PS2       1
#endif
#ifndef ORIGIN_LOG_CH_KBD
#define ORIGIN_LOG_CH_KBD       1
#endif
#ifndef ORIGIN_LOG_CH_MOUSE
#define ORIGIN_LOG_CH_MOUSE     1
#endif
#ifndef ORIGIN_LOG_CH_VIDEO
#define ORIGIN_LOG_CH_VIDEO     0
#endif
#ifndef ORIGIN_LOG_CH_CONSOLE
#define ORIGIN_LOG_CH_CONSOLE   0
#endif
#ifndef ORIGIN_LOG_CH_SERIAL
#define ORIGIN_LOG_CH_SERIAL    0
#endif

/* Channel identifiers used at run time (the tag printed in each line). */
typedef enum
{
    ORIGIN_LOGCH_BOOT,
    ORIGIN_LOGCH_MM,
    ORIGIN_LOGCH_CPU,
    ORIGIN_LOGCH_IRQ,
    ORIGIN_LOGCH_PIT,
    ORIGIN_LOGCH_PS2,
    ORIGIN_LOGCH_KBD,
    ORIGIN_LOGCH_MOUSE,
    ORIGIN_LOGCH_VIDEO,
    ORIGIN_LOGCH_CONSOLE,
    ORIGIN_LOGCH_SERIAL,
    ORIGIN_LOGCH_COUNT
} origin_log_channel_t;

/* True when a statement for this channel and level is compiled in. */
#define ORIGIN_LOG_ENABLED(channel, level) \
    ((ORIGIN_LOG_CH_##channel) != 0 && (level) <= ORIGIN_LOG_LEVEL)

#define KLOG(channel, level, ...)                                         \
    do {                                                                  \
        if (ORIGIN_LOG_ENABLED(channel, level))                           \
            origin_log_write(ORIGIN_LOGCH_##channel, (level),             \
                             __VA_ARGS__);                                \
    } while (0)

#define KLOG_ERROR(channel, ...) KLOG(channel, ORIGIN_LOG_ERROR, __VA_ARGS__)
#define KLOG_WARN(channel, ...)  KLOG(channel, ORIGIN_LOG_WARN,  __VA_ARGS__)
#define KLOG_INFO(channel, ...)  KLOG(channel, ORIGIN_LOG_INFO,  __VA_ARGS__)
#define KLOG_DEBUG(channel, ...) KLOG(channel, ORIGIN_LOG_DEBUG, __VA_ARGS__)
#define KLOG_TRACE(channel, ...) KLOG(channel, ORIGIN_LOG_TRACE, __VA_ARGS__)

/*
 * Writes one formatted, prefixed line:
 *     [  12.345] INFO  MOUSE  message
 * A trailing newline in the message is optional. Prefer the KLOG_*
 * macros, which apply the build-time channel and level filters.
 */
void origin_log_write(origin_log_channel_t channel, int level,
                      const char *format, ...)
    __attribute__((format(printf, 3, 4)));

/*
 * Writes raw text (no prefix, no filtering) to the enabled sinks.
 * This is the back end of printk().
 */
void origin_log_raw(const char *text, origin_color_t color);

/*
 * Writes queued log lines to the sinks. Call from the kernel main or
 * idle context. It is a no-op inside interrupt handlers and is
 * re-entrancy safe.
 */
void origin_log_flush(void);

/*
 * Switches logging to synchronous, both-sinks mode. Used by fatal
 * exception and panic paths so that the final messages are never
 * stuck in the queue and always reach the screen and the serial port.
 */
void origin_log_emergency(void);

/* One-line description of the active build configuration. */
void origin_log_print_config(void);

#endif
