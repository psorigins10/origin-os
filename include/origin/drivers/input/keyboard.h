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

#ifndef ORIGIN_DRIVERS_INPUT_KEYBOARD_H
#define ORIGIN_DRIVERS_INPUT_KEYBOARD_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Enables keyboard scanning. Call after ps2_init().
 *
 * @return true if the keyboard acknowledged the command.
 */
bool keyboard_init(void);

/* Feeds one raw scancode byte (set 1) to the decoder. IRQ context. */
void keyboard_handle_byte(uint8_t byte);

/*
 * Removes one decoded character from the input buffer.
 *
 * @return true and stores the character if one was available,
 *         false if the buffer is empty. Never blocks.
 */
bool keyboard_read_char(char *character);

#endif
