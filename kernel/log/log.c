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

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "origin/log/log.h"
#include "origin/lib/format.h"
#include "origin/console/console.h"
#include "origin/drivers/serial/serial.h"
#include "origin/drivers/timer/pit.h"
#include "origin/arch/x86_64/idt/irq.h"

/* Longest line (including the newline) that can be queued. */
#define LOG_LINE_MAX    208U

/* Number of queued lines waiting for the idle loop. */
#define LOG_RING_SLOTS  256U

typedef struct
{
    uint8_t color;
    uint8_t is_log;     /* prefixed log line (vs raw printk text) */
    uint8_t length;
    char    text[LOG_LINE_MAX];
} log_slot_t;

static log_slot_t ring[LOG_RING_SLOTS];
static volatile uint32_t ring_head;
static volatile uint32_t ring_tail;
static volatile uint32_t dropped_lines;
static volatile bool draining;
static volatile bool emergency;

/* False while raw text (such as typing echo) left a line unfinished. */
static bool at_line_start = true;

static const char *const channel_names[ORIGIN_LOGCH_COUNT] =
{
    "BOOT", "MM", "CPU", "IRQ", "PIT", "PS2",
    "KBD", "MOUSE", "VIDEO", "CONSOLE", "SERIAL"
};

static const char *level_name(int level)
{
    switch (level)
    {
    case ORIGIN_LOG_ERROR: return "ERROR";
    case ORIGIN_LOG_WARN:  return "WARN";
    case ORIGIN_LOG_INFO:  return "INFO";
    case ORIGIN_LOG_DEBUG: return "DEBUG";
    default:               return "TRACE";
    }
}

static origin_color_t level_color(int level)
{
    switch (level)
    {
    case ORIGIN_LOG_ERROR: return ORIGIN_COLOR_RED;
    case ORIGIN_LOG_WARN:  return ORIGIN_COLOR_YELLOW;
    case ORIGIN_LOG_INFO:  return ORIGIN_COLOR_WHITE;
    case ORIGIN_LOG_DEBUG: return ORIGIN_COLOR_CYAN;
    default:               return ORIGIN_COLOR_GRAY;
    }
}

#if ORIGIN_LOG_ANSI
static const char *ansi_code(origin_color_t color)
{
    switch (color)
    {
    case ORIGIN_COLOR_RED:    return "\x1b[31m";
    case ORIGIN_COLOR_GREEN:  return "\x1b[32m";
    case ORIGIN_COLOR_YELLOW: return "\x1b[33m";
    case ORIGIN_COLOR_BLUE:   return "\x1b[34m";
    case ORIGIN_COLOR_CYAN:   return "\x1b[36m";
    case ORIGIN_COLOR_GRAY:   return "\x1b[90m";
    default:                  return "\x1b[37m";
    }
}
#endif

/*
 * Save RFLAGS and disable interrupts. Only the previous IF state is
 * restored, so these are safe to call from an IRQ handler.
 */
static uint64_t irq_save(void)
{
    uint64_t flags;
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static void irq_restore(uint64_t flags)
{
    if ((flags & (1ULL << 9)) != 0)
        __asm__ volatile ("sti" : : : "memory");
}

/*
 * The framebuffer console erases on '\b', but a terminal only moves the
 * cursor left. Send "\b \b" so deleting looks right on the host terminal.
 */
static void serial_write_text(const char *text)
{
    for (; *text != '\0'; ++text)
    {
        if (*text == '\b')
            serial_write("\b \b");
        else
            serial_write_char(*text);
    }
}

/* Sends one finished line or chunk to every enabled sink. */
static void emit(const char *text, origin_color_t color, bool is_log)
{
    /*
     * A log line must not glue onto half-typed text: if the previous
     * output did not end with a newline, finish that line first.
     */
    if (is_log && !at_line_start)
    {
        emit("\n", color, false);
    }

    if (*text != '\0')
    {
        char last = '\0';

        for (const char *c = text; *c != '\0'; ++c)
            last = *c;

        if (last == '\n')
            at_line_start = true;
        else if (last != '\b')
            at_line_start = false;
    }

    bool to_screen = ORIGIN_LOG_SCREEN || emergency;
    bool to_serial = ORIGIN_LOG_SERIAL || emergency;

    if (to_screen)
        console_writeLine(text, color);

    if (to_serial)
    {
#if ORIGIN_LOG_ANSI
        serial_write(ansi_code(color));
        serial_write_text(text);
        serial_write("\x1b[0m");
#else
        serial_write_text(text);
#endif
    }
}

/* Appends to the ring. Must be called with interrupts disabled. */
static void push(const char *text, size_t length, origin_color_t color,
                 bool is_log)
{
    uint32_t next = (ring_head + 1U) % LOG_RING_SLOTS;

    if (next == ring_tail)
    {
        ++dropped_lines;
        return;
    }

    log_slot_t *slot = &ring[ring_head];

    for (size_t i = 0; i < length; ++i)
        slot->text[i] = text[i];

    slot->text[length] = '\0';
    slot->length = (uint8_t)length;
    slot->color = (uint8_t)color;
    slot->is_log = is_log ? 1U : 0U;

    ring_head = next;
}

void origin_log_flush(void)
{
    if (irq_in_interrupt())
        return;

    uint64_t flags = irq_save();

    if (draining)
    {
        irq_restore(flags);
        return;
    }

    draining = true;

    while (ring_tail != ring_head)
    {
        log_slot_t slot = ring[ring_tail];

        ring_tail = (ring_tail + 1U) % LOG_RING_SLOTS;

        /*
         * Emit with the caller's interrupt state so a slow serial write
         * does not hold off the keyboard and mouse. Anything that
         * arrives meanwhile is queued and picked up by this loop.
         */
        irq_restore(flags);
        emit(slot.text, (origin_color_t)slot.color, slot.is_log != 0);
        (void)irq_save();
    }

    uint32_t lost = dropped_lines;
    dropped_lines = 0;
    draining = false;

    irq_restore(flags);

    if (lost != 0)
    {
        char line[64];

        origin_snprintf(line, sizeof(line),
                        "[LOG] %u line(s) dropped: queue was full\n",
                        (unsigned)lost);
        emit(line, ORIGIN_COLOR_YELLOW, true);
    }
}

/* Queues (or, in emergency mode, directly emits) one finished line. */
static void submit(const char *text, size_t length, origin_color_t color,
                   bool is_log)
{
    if (emergency)
    {
        emit(text, color, is_log);
        return;
    }

    uint64_t flags = irq_save();
    push(text, length, color, is_log);
    irq_restore(flags);

    origin_log_flush();
}

void origin_log_write(origin_log_channel_t channel, int level,
                      const char *format, ...)
{
    char line[LOG_LINE_MAX];
    uint64_t ticks = pit_ticks();
    uint32_t hz = pit_frequency();
    uint64_t millis = (hz != 0) ? (ticks * 1000U) / hz : 0;

    if ((unsigned)channel >= ORIGIN_LOGCH_COUNT)
        channel = ORIGIN_LOGCH_BOOT;

    size_t length = origin_snprintf(line, sizeof(line),
                                    "[%3lu.%03lu] %-5s %-7s ",
                                    (unsigned long)(millis / 1000U),
                                    (unsigned long)(millis % 1000U),
                                    level_name(level),
                                    channel_names[channel]);

    if (length >= sizeof(line) - 2U)
        length = sizeof(line) - 3U;

    va_list args;

    va_start(args, format);
    size_t body = origin_vsnprintf(line + length, sizeof(line) - length,
                                   format, args);
    va_end(args);

    length += body;

    /* Truncated lines still end with a visible marker and a newline. */
    if (length > sizeof(line) - 2U)
    {
        length = sizeof(line) - 2U;
        line[length - 1U] = '~';
    }

    /* Accept messages with or without a trailing newline. */
    if (length > 0 && line[length - 1U] == '\n')
        --length;

    line[length++] = '\n';
    line[length] = '\0';

    submit(line, length, level_color(level), true);
}

void origin_log_raw(const char *text, origin_color_t color)
{
    if (text == NULL)
        return;

    char chunk[LOG_LINE_MAX];
    size_t used = 0;

    for (; *text != '\0'; ++text)
    {
        chunk[used++] = *text;

        /* Split long text into slot-sized pieces, preferring line ends. */
        if (*text == '\n' || used == sizeof(chunk) - 1U)
        {
            chunk[used] = '\0';
            submit(chunk, used, color, false);
            used = 0;
        }
    }

    if (used != 0)
    {
        chunk[used] = '\0';
        submit(chunk, used, color, false);
    }
}

void origin_log_emergency(void)
{
    /* Anything already queued is written first, in order. */
    uint64_t flags = irq_save();

    while (ring_tail != ring_head)
    {
        log_slot_t slot = ring[ring_tail];

        ring_tail = (ring_tail + 1U) % LOG_RING_SLOTS;
        emit(slot.text, (origin_color_t)slot.color, slot.is_log != 0);
    }

    emergency = true;
    irq_restore(flags);
}

void origin_log_print_config(void)
{
    KLOG_INFO(BOOT, "log config: preset=%s level=%s sinks=%s",
              ORIGIN_LOG_PRESET_NAME, ORIGIN_LOG_LEVEL_NAME,
              ORIGIN_LOG_SINKS_NAME);
    KLOG_INFO(BOOT, "log channels: %s", ORIGIN_LOG_CHANNELS_NAME);
}
