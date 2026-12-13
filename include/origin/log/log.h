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

#include <stdbool.h>
#include <stdint.h>

/*
 * ORIGIN OS kernel logging.
 *
 * Every kernel subsystem logs under a COMPONENT (memory, mouse, ...).
 * Lines are always recorded in a per-component ring buffer; nothing is
 * printed unless you ask. From the kernel shell:
 *
 *     log list                       what components exist
 *     log show memory --display      replay logs on the framebuffer
 *     log show memory --serial       replay logs on the COM1 serial port
 *     log show memory --both         replay logs to both destinations
 *     log watch mouse --serial      stream new mouse logs over serial
 *
 * Logging from kernel code:
 *
 *     KLOG_INFO(MM, "usable memory: %lu MiB", (unsigned long)mib);
 *     KLOG_DEBUG(MOUSE, "wheel up by %d", n);
 *     KLOG_TRACE(KBD, "raw scancode 0x%02x", (unsigned)byte);
 *
 * Recording is IRQ-safe: it only formats into a local buffer and copies
 * it into the ring with interrupts disabled. Slow output (framebuffer,
 * serial port) only ever happens from the kernel main loop, so logging
 * can never delay or corrupt keyboard and mouse interrupt handling.
 */

#define ORIGIN_LOG_ERROR    1
#define ORIGIN_LOG_WARN     2
#define ORIGIN_LOG_INFO     3
#define ORIGIN_LOG_DEBUG    4
#define ORIGIN_LOG_TRACE    5

/* Components. The short names are what KLOG_*() takes. */
typedef enum
{
    ORIGIN_LOGCH_BOOT,      /* boot             */
    ORIGIN_LOGCH_MM,        /* memory           */
    ORIGIN_LOGCH_CPU,       /* cpu (GDT/IDT)    */
    ORIGIN_LOGCH_IRQ,       /* irq (PIC)        */
    ORIGIN_LOGCH_PIT,       /* timer            */
    ORIGIN_LOGCH_PS2,       /* ps2              */
    ORIGIN_LOGCH_KBD,       /* keyboard         */
    ORIGIN_LOGCH_MOUSE,     /* mouse            */
    ORIGIN_LOGCH_VIDEO,     /* video            */
    ORIGIN_LOGCH_CONSOLE,   /* console          */
    ORIGIN_LOGCH_SERIAL,    /* serial           */
    ORIGIN_LOGCH_USB,       /* usb              */
    ORIGIN_LOGCH_COUNT
} origin_log_channel_t;

/* Where log lines are written. Values can be OR-ed. */
#define ORIGIN_LOG_SINK_DISPLAY  1U  /* framebuffer console */
#define ORIGIN_LOG_SINK_SERIAL   2U  /* COM1 UART */
#define ORIGIN_LOG_SINK_BOTH     (ORIGIN_LOG_SINK_DISPLAY | ORIGIN_LOG_SINK_SERIAL)

#define KLOG(channel, level, ...) \
    origin_log_write(ORIGIN_LOGCH_##channel, (level), __VA_ARGS__)

#define KLOG_ERROR(channel, ...) KLOG(channel, ORIGIN_LOG_ERROR, __VA_ARGS__)
#define KLOG_WARN(channel, ...)  KLOG(channel, ORIGIN_LOG_WARN,  __VA_ARGS__)
#define KLOG_INFO(channel, ...)  KLOG(channel, ORIGIN_LOG_INFO,  __VA_ARGS__)
#define KLOG_DEBUG(channel, ...) KLOG(channel, ORIGIN_LOG_DEBUG, __VA_ARGS__)
#define KLOG_TRACE(channel, ...) KLOG(channel, ORIGIN_LOG_TRACE, __VA_ARGS__)

/*
 * Records one formatted line:  [  12.345] INFO  mouse    message
 * Never prints. Safe from interrupt handlers.
 */
void origin_log_write(origin_log_channel_t channel, int level,
                      const char *format, ...)
    __attribute__((format(printf, 3, 4)));

/* ---- Query and display API (used by the kernel shell) ------------- */

/* Pseudo-component meaning "every component". */
#define ORIGIN_LOG_ALL  ((int)ORIGIN_LOGCH_COUNT)

const char *origin_log_name(int component);
const char *origin_log_description(int component);

/* Looks a component up by name or alias; "all" gives ORIGIN_LOG_ALL.
 * Returns -1 if unknown. Case-insensitive. */
int origin_log_find(const char *name);

/* Number of lines currently stored for a component. */
uint32_t origin_log_count(int component);

/* Sinks a component is being streamed to (0 = not watched). */
uint32_t origin_log_watching(int component);

/*
 * Prints stored lines, oldest first, merged in time order when the
 * component is ORIGIN_LOG_ALL.
 *
 *   sinks      ORIGIN_LOG_SINK_* bits
 *   max_level  only lines at this level or quieter (ORIGIN_LOG_TRACE = all)
 *   last_n     only the newest N matching lines; 0 = everything stored
 *
 * @return the number of lines written.
 */
uint32_t origin_log_show(int component, uint32_t sinks,
                         int max_level, uint32_t last_n);

/* Streams new lines of a component to the given sinks; 0 stops. */
void origin_log_watch(int component, uint32_t sinks);

/* Forgets the stored lines of a component. */
void origin_log_clear(int component);

/*
 * Writes lines produced since the last call for watched components.
 * Call from the kernel main loop, never from an interrupt handler.
 */
void origin_log_flush(void);

/*
 * The shell registers these so that live (watched) output can erase
 * the prompt line first and redraw it afterwards.
 */
void origin_log_set_live_hooks(void (*begin)(void), void (*end)(void));

#endif
