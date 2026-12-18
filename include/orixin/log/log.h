/*
 * ORIXIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIXIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrixins)
 * Contact:    psorixins@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ORIXIN_LOG_LOG_H
#define ORIXIN_LOG_LOG_H

#include <stdbool.h>
#include <stdint.h>

/*
 * ORIXIN OS kernel logging.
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

#define ORIXIN_LOG_ERROR    1
#define ORIXIN_LOG_WARN     2
#define ORIXIN_LOG_INFO     3
#define ORIXIN_LOG_DEBUG    4
#define ORIXIN_LOG_TRACE    5

/* Components. The short names are what KLOG_*() takes. */
typedef enum
{
    ORIXIN_LOGCH_BOOT,      /* boot             */
    ORIXIN_LOGCH_MM,        /* memory           */
    ORIXIN_LOGCH_CPU,       /* cpu (GDT/IDT)    */
    ORIXIN_LOGCH_IRQ,       /* irq (PIC)        */
    ORIXIN_LOGCH_PIT,       /* timer            */
    ORIXIN_LOGCH_PS2,       /* ps2              */
    ORIXIN_LOGCH_KBD,       /* keyboard         */
    ORIXIN_LOGCH_MOUSE,     /* mouse            */
    ORIXIN_LOGCH_VIDEO,     /* video            */
    ORIXIN_LOGCH_CONSOLE,   /* console          */
    ORIXIN_LOGCH_SERIAL,    /* serial           */
    ORIXIN_LOGCH_USB,       /* usb              */
    ORIXIN_LOGCH_COUNT
} orixin_log_channel_t;

/* Where log lines are written. Values can be OR-ed. */
#define ORIXIN_LOG_SINK_DISPLAY  1U  /* framebuffer console */
#define ORIXIN_LOG_SINK_SERIAL   2U  /* COM1 UART */
#define ORIXIN_LOG_SINK_BOTH     (ORIXIN_LOG_SINK_DISPLAY | ORIXIN_LOG_SINK_SERIAL)

#define KLOG(channel, level, ...) \
    orixin_log_write(ORIXIN_LOGCH_##channel, (level), __VA_ARGS__)

#define KLOG_ERROR(channel, ...) KLOG(channel, ORIXIN_LOG_ERROR, __VA_ARGS__)
#define KLOG_WARN(channel, ...)  KLOG(channel, ORIXIN_LOG_WARN,  __VA_ARGS__)
#define KLOG_INFO(channel, ...)  KLOG(channel, ORIXIN_LOG_INFO,  __VA_ARGS__)
#define KLOG_DEBUG(channel, ...) KLOG(channel, ORIXIN_LOG_DEBUG, __VA_ARGS__)
#define KLOG_TRACE(channel, ...) KLOG(channel, ORIXIN_LOG_TRACE, __VA_ARGS__)

/*
 * Records one formatted line:  [  12.345] INFO  mouse    message
 * Never prints. Safe from interrupt handlers.
 */
void orixin_log_write(orixin_log_channel_t channel, int level,
                      const char *format, ...)
    __attribute__((format(printf, 3, 4)));

/* ---- Query and display API (used by the kernel shell) ------------- */

/* Pseudo-component meaning "every component". */
#define ORIXIN_LOG_ALL  ((int)ORIXIN_LOGCH_COUNT)

const char *orixin_log_name(int component);
const char *orixin_log_description(int component);

/* Looks a component up by name or alias; "all" gives ORIXIN_LOG_ALL.
 * Returns -1 if unknown. Case-insensitive. */
int orixin_log_find(const char *name);

/* Number of lines currently stored for a component. */
uint32_t orixin_log_count(int component);

/* Sinks a component is being streamed to (0 = not watched). */
uint32_t orixin_log_watching(int component);

/*
 * Prints stored lines, oldest first, merged in time order when the
 * component is ORIXIN_LOG_ALL.
 *
 *   sinks      ORIXIN_LOG_SINK_* bits
 *   max_level  only lines at this level or quieter (ORIXIN_LOG_TRACE = all)
 *   last_n     only the newest N matching lines; 0 = everything stored
 *
 * @return the number of lines written.
 */
uint32_t orixin_log_show(int component, uint32_t sinks,
                         int max_level, uint32_t last_n);

/* Streams new lines of a component to the given sinks; 0 stops. */
void orixin_log_watch(int component, uint32_t sinks);

/* Forgets the stored lines of a component. */
void orixin_log_clear(int component);

/*
 * Writes lines produced since the last call for watched components.
 * Call from the kernel main loop, never from an interrupt handler.
 */
void orixin_log_flush(void);

/*
 * The shell registers these so that live (watched) output can erase
 * the prompt line first and redraw it afterwards.
 */
void orixin_log_set_live_hooks(void (*begin)(void), void (*end)(void));

#endif
