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

#ifndef ORIGIN_DRIVERS_INPUT_PS2_H
#define ORIGIN_DRIVERS_INPUT_PS2_H

#include <stdbool.h>
#include <stdint.h>

/* Polling limits, measured in status-port reads. */
#define ORIGIN_PS2_TIMEOUT_NORMAL 100000U
#define ORIGIN_PS2_TIMEOUT_RESET  50000000U

/*
 * Initializes the i8042 PS/2 controller. Its IRQs stay disabled;
 * input is read by ps2_poll().
 *
 * @return false if no controller is present (common on newer PCs).
 */
bool ps2_init(void);

/* Returns true if the controller has a second (mouse) channel. */
bool ps2_aux_available(void);

/* Discards any bytes waiting in the controller output buffer. */
void ps2_flush(void);

/* Sends a byte to the keyboard (first channel). */
bool ps2_write_kbd(uint8_t byte);

/* Sends a byte to the mouse (second channel). */
bool ps2_write_aux(uint8_t byte);

/* Reads one byte, waiting up to spin_limit status polls. */
bool ps2_read_data(uint8_t *byte, uint32_t spin_limit);

/* Reads and decodes all waiting bytes. Call from the main loop. */
void ps2_poll(void);

#endif
