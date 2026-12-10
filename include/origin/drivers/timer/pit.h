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

#ifndef ORIGIN_DRIVERS_TIMER_PIT_H
#define ORIGIN_DRIVERS_TIMER_PIT_H

#include <stdint.h>

/*
 * Programs PIT channel 0 to fire IRQ 0 at the requested frequency
 * and registers the tick handler.
 *
 * The frequency is clamped to 19-1000 Hz. The PIT's 16-bit divisor
 * cannot go below about 18.2 Hz, and rates above 1 kHz are rarely
 * useful for a scheduler tick.
 *
 * Interrupts must still be enabled (sti) for ticks to be counted.
 */
void pit_init(uint32_t hz);

/* Returns the number of timer ticks since pit_init(). */
uint64_t pit_ticks(void);

/* Returns the configured tick frequency in Hz. */
uint32_t pit_frequency(void);

/*
 * Sleeps for at least the requested number of milliseconds using hlt.
 * Requires interrupts to be enabled, otherwise it never returns.
 */
void pit_sleep_ms(uint32_t milliseconds);

#endif
