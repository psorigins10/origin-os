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

#ifndef ORIGIN_DRIVERS_INPUT_MOUSE_H
#define ORIGIN_DRIVERS_INPUT_MOUSE_H

#include <stdbool.h>
#include <stdint.h>

#define ORIGIN_MOUSE_BUTTON_LEFT    0x01
#define ORIGIN_MOUSE_BUTTON_RIGHT   0x02
#define ORIGIN_MOUSE_BUTTON_MIDDLE  0x04
#define ORIGIN_MOUSE_BUTTON_BACK    0x08
#define ORIGIN_MOUSE_BUTTON_FORWARD 0x10

/* Snapshot of the mouse position and button state. */
typedef struct {
    int32_t x;          /* Pixel column, clamped to the screen. */
    int32_t y;          /* Pixel row, clamped to the screen. */
    int32_t wheel;      /* Accumulated scroll steps (+ = wheel up, away from user). */
    uint8_t buttons;    /* ORIGIN_MOUSE_BUTTON_* bit mask. */
} ORIGIN_MOUSE_STATE;

/*
 * Initializes a PS/2 mouse. Call after ps2_init().
 *
 * Detects scroll-wheel (IntelliMouse) support, enables data reporting
 * and starts the pointer at the center of the screen.
 *
 * @param screen_width  Framebuffer width in pixels.
 * @param screen_height Framebuffer height in pixels.
 *
 * @return true if a PS/2 mouse answered. A USB mouse will not.
 */
bool mouse_init(uint32_t screen_width, uint32_t screen_height);

/* Feeds one raw mouse byte to the packet decoder. IRQ context. */
void mouse_handle_byte(uint8_t byte);

/*
 * Applies one decoded movement from any mouse driver. +dx is right,
 * +dy is down and +wheel is up.
 */
void mouse_apply(int32_t dx, int32_t dy, int32_t wheel, uint8_t buttons);

/* Copies the current pointer state. */
void mouse_get_state(ORIGIN_MOUSE_STATE *state);

#endif
