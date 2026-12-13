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
#include "origin/video/color/framebuffer_color.h"

/* Lines kept per component, and the longest stored line. */
#define LOG_CAPACITY    256U
#define LOG_TEXT_MAX    120U

typedef struct
{
    uint64_t seq;               /* global order across components */
    uint8_t  level;
    char     text[LOG_TEXT_MAX];
} log_entry_t;

typedef struct
{
    log_entry_t entries[LOG_CAPACITY];
    volatile uint64_t head;     /* lines ever written (next index) */
    uint64_t base;              /* lines before this were cleared  */
    uint32_t watch_sinks;
    uint64_t watch_cursor;
} log_component_t;

static log_component_t components[ORIGIN_LOGCH_COUNT];
static volatile uint64_t next_seq = 1;

static void (*live_begin)(void);
static void (*live_end)(void);

static const struct
{
    const char *name;
    const char *alias;
    const char *description;
} info[ORIGIN_LOGCH_COUNT] =
{
    { "boot",     "",    "Kernel startup and status" },
    { "memory",   "mm",  "UEFI memory map and memory manager" },
    { "cpu",      "",    "GDT, TSS and IDT setup" },
    { "irq",      "pic", "PIC remap and interrupt dispatch" },
    { "timer",    "pit", "PIT system timer" },
    { "ps2",      "",    "i8042 PS/2 controller" },
    { "keyboard", "kbd", "Keyboard driver (keys, scancodes)" },
    { "mouse",    "",    "Mouse driver (buttons, wheel, motion)" },
    { "video",    "fb",  "Framebuffer" },
    { "console",  "",    "Text console" },
    { "serial",   "com1","Serial port (COM1)" },
    { "usb",      "xhci", "USB controller and HID devices" },
};

/* ---- helpers ------------------------------------------------------- */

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

static char lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static bool equals_ci(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0')
    {
        if (lower(*a) != lower(*b))
            return false;
        ++a;
        ++b;
    }

    return *a == *b;
}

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

/* Valid index range [first, head) of a component. Interrupts disabled. */
static uint64_t first_index(const log_component_t *c)
{
    uint64_t first = (c->head > LOG_CAPACITY) ? c->head - LOG_CAPACITY : 0;

    return (c->base > first) ? c->base : first;
}

/* ---- recording (IRQ-safe) ----------------------------------------- */

void origin_log_write(origin_log_channel_t channel, int level,
                      const char *format, ...)
{
    char line[LOG_TEXT_MAX];
    uint64_t ticks = pit_ticks();
    uint32_t hz = pit_frequency();
    uint64_t millis = (hz != 0) ? (ticks * 1000U) / hz : 0;

    if ((unsigned)channel >= ORIGIN_LOGCH_COUNT)
        channel = ORIGIN_LOGCH_BOOT;

    size_t length = origin_snprintf(line, sizeof(line),
                                    "[%3lu.%03lu] %-5s %-8s ",
                                    (unsigned long)(millis / 1000U),
                                    (unsigned long)(millis % 1000U),
                                    level_name(level),
                                    info[channel].name);

    va_list args;

    va_start(args, format);
    length += origin_vsnprintf(line + length, sizeof(line) - length,
                               format, args);
    va_end(args);

    if (length >= sizeof(line))
    {
        length = sizeof(line) - 1U;
        line[length - 1U] = '~';        /* visible truncation marker */
    }

    while (length > 0 && line[length - 1U] == '\n')
        line[--length] = '\0';

    log_component_t *c = &components[channel];
    uint64_t flags = irq_save();
    log_entry_t *entry = &c->entries[c->head % LOG_CAPACITY];

    for (size_t i = 0; i <= length; ++i)
        entry->text[i] = line[i];

    entry->level = (uint8_t)level;
    entry->seq = next_seq++;
    c->head = c->head + 1U;

    irq_restore(flags);
}

/* ---- reading ------------------------------------------------------- */

/* Walks one or more components in global time order. */
typedef struct
{
    uint32_t mask;                          /* components included */
    uint64_t cursor[ORIGIN_LOGCH_COUNT];
    uint64_t end[ORIGIN_LOGCH_COUNT];
    uint32_t overwritten;                   /* lines lost to ring wrap */
} walker_t;

static void walker_start(walker_t *w, int component, bool from_watch)
{
    w->mask = 0;
    w->overwritten = 0;

    for (int i = 0; i < ORIGIN_LOGCH_COUNT; ++i)
    {
        if (component != ORIGIN_LOG_ALL && component != i)
            continue;

        if (from_watch && components[i].watch_sinks == 0)
            continue;

        uint64_t flags = irq_save();

        w->mask |= 1U << i;
        w->end[i] = components[i].head;
        w->cursor[i] = from_watch ? components[i].watch_cursor
                                  : first_index(&components[i]);

        irq_restore(flags);
    }
}

/*
 * Returns the next line (oldest first) with its level and component, or
 * false when every included component is exhausted. Lines above
 * max_level are skipped.
 */
static bool walker_next(walker_t *w, int max_level, log_entry_t *out,
                        int *component)
{
    for (;;)
    {
        int best = -1;
        log_entry_t candidate;

        for (int i = 0; i < ORIGIN_LOGCH_COUNT; ++i)
        {
            if ((w->mask & (1U << i)) == 0)
                continue;

            uint64_t flags = irq_save();
            log_component_t *c = &components[i];
            uint64_t first = first_index(c);

            if (w->cursor[i] < first)
            {
                w->overwritten += (uint32_t)(first - w->cursor[i]);
                w->cursor[i] = first;
            }

            bool available = w->cursor[i] < w->end[i];

            if (available)
            {
                const log_entry_t *entry =
                    &c->entries[w->cursor[i] % LOG_CAPACITY];

                if (best < 0 || entry->seq < candidate.seq)
                {
                    candidate = *entry;
                    best = i;
                }
            }

            irq_restore(flags);
        }

        if (best < 0)
            return false;

        ++w->cursor[best];

        if (candidate.level > max_level)
            continue;

        *out = candidate;
        *component = best;
        return true;
    }
}

static void emit(const log_entry_t *entry, uint32_t sinks)
{
    char line[LOG_TEXT_MAX + 2U];
    size_t length = 0;

    while (entry->text[length] != '\0' && length < LOG_TEXT_MAX)
    {
        line[length] = entry->text[length];
        ++length;
    }

    line[length++] = '\n';
    line[length] = '\0';

    if ((sinks & ORIGIN_LOG_SINK_DISPLAY) != 0)
        console_writeLine(line, level_color(entry->level));

    if ((sinks & ORIGIN_LOG_SINK_SERIAL) != 0)
        serial_write(line);
}

uint32_t origin_log_show(int component, uint32_t sinks,
                         int max_level, uint32_t last_n)
{
    walker_t w;
    log_entry_t entry;
    int which;
    uint32_t skip = 0;
    uint32_t shown = 0;

    if (component < 0 || component > ORIGIN_LOG_ALL)
        return 0;

    walker_start(&w, component, false);

    if (last_n != 0)
    {
        /* First pass: count matching lines so only the newest N print. */
        walker_t counter = w;
        uint32_t total = 0;

        while (walker_next(&counter, max_level, &entry, &which))
            ++total;

        skip = (total > last_n) ? total - last_n : 0;
    }

    while (walker_next(&w, max_level, &entry, &which))
    {
        if (skip != 0)
        {
            --skip;
            continue;
        }

        emit(&entry, sinks);
        ++shown;
    }

    return shown;
}

/* ---- live watching -------------------------------------------------- */

void origin_log_watch(int component, uint32_t sinks)
{
    for (int i = 0; i < ORIGIN_LOGCH_COUNT; ++i)
    {
        if (component != ORIGIN_LOG_ALL && component != i)
            continue;

        uint64_t flags = irq_save();

        components[i].watch_sinks = sinks;
        components[i].watch_cursor = components[i].head;    /* from now on */

        irq_restore(flags);
    }
}

void origin_log_flush(void)
{
    bool pending = false;

    for (int i = 0; i < ORIGIN_LOGCH_COUNT; ++i)
    {
        if (components[i].watch_sinks != 0 &&
            components[i].watch_cursor < components[i].head)
            pending = true;
    }

    if (!pending)
        return;

    walker_t w;
    log_entry_t entry;
    int which;
    bool erased_prompt = false;

    walker_start(&w, ORIGIN_LOG_ALL, true);

    while (walker_next(&w, ORIGIN_LOG_TRACE, &entry, &which))
    {
        uint32_t sinks = components[which].watch_sinks;

        if ((sinks & ORIGIN_LOG_SINK_DISPLAY) != 0 && !erased_prompt)
        {
            if (live_begin != NULL)
                live_begin();
            erased_prompt = true;
        }

        emit(&entry, sinks);
    }

    for (int i = 0; i < ORIGIN_LOGCH_COUNT; ++i)
    {
        if ((w.mask & (1U << i)) != 0)
            components[i].watch_cursor = w.cursor[i];
    }

    if (erased_prompt && live_end != NULL)
        live_end();
}

void origin_log_set_live_hooks(void (*begin)(void), void (*end)(void))
{
    live_begin = begin;
    live_end = end;
}

/* ---- queries --------------------------------------------------------- */

const char *origin_log_name(int component)
{
    if (component == ORIGIN_LOG_ALL)
        return "all";

    return (component >= 0 && component < ORIGIN_LOGCH_COUNT)
        ? info[component].name : "?";
}

const char *origin_log_description(int component)
{
    if (component == ORIGIN_LOG_ALL)
        return "Every component, merged in time order";

    return (component >= 0 && component < ORIGIN_LOGCH_COUNT)
        ? info[component].description : "";
}

int origin_log_find(const char *name)
{
    if (name == NULL)
        return -1;

    if (equals_ci(name, "all"))
        return ORIGIN_LOG_ALL;

    for (int i = 0; i < ORIGIN_LOGCH_COUNT; ++i)
    {
        if (equals_ci(name, info[i].name) ||
            (info[i].alias[0] != '\0' && equals_ci(name, info[i].alias)))
            return i;
    }

    return -1;
}

uint32_t origin_log_count(int component)
{
    uint32_t total = 0;

    for (int i = 0; i < ORIGIN_LOGCH_COUNT; ++i)
    {
        if (component != ORIGIN_LOG_ALL && component != i)
            continue;

        uint64_t flags = irq_save();
        total += (uint32_t)(components[i].head - first_index(&components[i]));
        irq_restore(flags);
    }

    return total;
}

uint32_t origin_log_watching(int component)
{
    if (component < 0 || component >= ORIGIN_LOGCH_COUNT)
        return 0;

    return components[component].watch_sinks;
}

void origin_log_clear(int component)
{
    for (int i = 0; i < ORIGIN_LOGCH_COUNT; ++i)
    {
        if (component != ORIGIN_LOG_ALL && component != i)
            continue;

        uint64_t flags = irq_save();

        components[i].base = components[i].head;
        components[i].watch_cursor = components[i].head;

        irq_restore(flags);
    }
}
