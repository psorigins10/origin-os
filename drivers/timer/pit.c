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

#include <stdint.h>

#include "origin/arch/x86_64/idt/irq.h"
#include "origin/arch/x86_64/port_io.h"
#include "origin/drivers/serial/serial.h"
#include "origin/drivers/timer/pit.h"
#include "origin/lib/fmt.h"

/* Print "[PIT] uptime Ns" to the serial port once per second. */
#ifndef ORIGIN_PIT_HEARTBEAT
#define ORIGIN_PIT_HEARTBEAT 1
#endif

#define PIT_CHANNEL0_DATA   0x40
#define PIT_COMMAND         0x43
#define PIT_BASE_FREQUENCY  1193182U

/* Channel 0, access low then high byte, mode 3 (square wave), binary. */
#define PIT_CMD_CHANNEL0_SQUARE 0x36

#define PIT_IRQ_LINE        0U
#define PIT_MIN_HZ          19U
#define PIT_MAX_HZ          1000U

static volatile uint64_t tick_count;
static uint32_t tick_hz = 100U;

static void pit_irq(void)
{
    tick_count = tick_count + 1U;

#if ORIGIN_PIT_HEARTBEAT
    if ((tick_count % tick_hz) == 0)
    {
        char digits[21];

        serial_write("[PIT] uptime ");
        serial_write(origin_fmt_u64(digits, tick_count / tick_hz));
        serial_write("s\n");
    }
#endif
}

void pit_init(uint32_t hz)
{
    if (hz < PIT_MIN_HZ)
        hz = PIT_MIN_HZ;

    if (hz > PIT_MAX_HZ)
        hz = PIT_MAX_HZ;

    tick_hz = hz;
    tick_count = 0;

    uint32_t divisor = PIT_BASE_FREQUENCY / hz;

    outb(PIT_COMMAND, PIT_CMD_CHANNEL0_SQUARE);
    outb(PIT_CHANNEL0_DATA, (uint8_t)(divisor & 0xFFU));
    outb(PIT_CHANNEL0_DATA, (uint8_t)((divisor >> 8) & 0xFFU));

    irq_register((uint8_t)PIT_IRQ_LINE, pit_irq);
}

uint64_t pit_ticks(void)
{
    return tick_count;
}

uint32_t pit_frequency(void)
{
    return tick_hz;
}

void pit_sleep_ms(uint32_t milliseconds)
{
    uint64_t ticks = ((uint64_t)milliseconds * tick_hz + 999U) / 1000U;
    uint64_t target = pit_ticks() + ticks;

    while (pit_ticks() < target)
        __asm__ volatile ("hlt");
}
