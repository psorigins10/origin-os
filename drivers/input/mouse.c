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

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "origin/console/console.h"
#include "origin/drivers/input/mouse.h"
#include "origin/drivers/input/ps2.h"
#include "origin/log/log.h"

/*
 * Mouse logging goes to the "mouse" log component: button changes are INFO, wheel steps are DEBUG, and pointer
 * motion plus raw packets are TRACE.
 */

#define ORIGIN_MOUSE_SCROLL_LINES 3

/* Mouse commands. */
#define MOUSE_CMD_RESET         0xFF
#define MOUSE_CMD_SET_DEFAULTS  0xF6
#define MOUSE_CMD_ENABLE_REPORT 0xF4
#define MOUSE_CMD_SAMPLE_RATE   0xF3
#define MOUSE_CMD_GET_ID        0xF2

#define MOUSE_RESPONSE_ACK      0xFA
#define MOUSE_RESPONSE_RESEND   0xFE

/* First packet byte bits. */
#define MOUSE_PACKET_ALWAYS_ONE 0x08
#define MOUSE_PACKET_OVERFLOW   0xC0

/* Device IDs reported after the IntelliMouse handshakes. */
#define MOUSE_ID_WHEEL          3
#define MOUSE_ID_FIVE_BUTTON    4

static ORIGIN_MOUSE_STATE state;
static uint32_t bound_width;
static uint32_t bound_height;

static uint8_t packet[4];
static uint8_t packet_index;
static uint8_t packet_size = 3;
static uint8_t device_id;
static volatile bool active;

/* Sends a command byte and waits for ACK, retrying on resend. */
static bool aux_command(uint8_t command)
{
    for (uint32_t attempt = 0; attempt < 3U; ++attempt)
    {
        uint8_t response;

        if (!ps2_write_aux(command))
            return false;

        if (!ps2_read_data(&response, ORIGIN_PS2_TIMEOUT_NORMAL))
            return false;

        if (response == MOUSE_RESPONSE_ACK)
            return true;

        if (response != MOUSE_RESPONSE_RESEND)
            return false;
    }

    return false;
}

static bool set_sample_rate(uint8_t rate)
{
    return aux_command(MOUSE_CMD_SAMPLE_RATE) && aux_command(rate);
}

static bool read_device_id(uint8_t *id)
{
    return aux_command(MOUSE_CMD_GET_ID) &&
           ps2_read_data(id, ORIGIN_PS2_TIMEOUT_NORMAL);
}

/*
 * IntelliMouse handshake: setting the sample rate to 200, 100, 80
 * unlocks the scroll wheel (ID 3); 200, 200, 80 then unlocks buttons
 * 4 and 5 (ID 4). Mice without these features keep reporting ID 0.
 */
static void detect_extensions(void)
{
    uint8_t id = 0;

    if (set_sample_rate(200) && set_sample_rate(100) &&
        set_sample_rate(80) && read_device_id(&id) &&
        id == MOUSE_ID_WHEEL)
    {
        device_id = MOUSE_ID_WHEEL;

        if (set_sample_rate(200) && set_sample_rate(200) &&
            set_sample_rate(80) && read_device_id(&id) &&
            id == MOUSE_ID_FIVE_BUTTON)
        {
            device_id = MOUSE_ID_FIVE_BUTTON;
        }
    }

    packet_size = (device_id >= MOUSE_ID_WHEEL) ? 4 : 3;
}

bool mouse_init(uint32_t screen_width, uint32_t screen_height)
{
    uint8_t scratch;

    active = false;
    packet_index = 0;
    device_id = 0;
    packet_size = 3;

    bound_width = screen_width;
    bound_height = screen_height;

    state.x = (int32_t)(screen_width / 2U);
    state.y = (int32_t)(screen_height / 2U);
    state.wheel = 0;
    state.buttons = 0;

    if (!ps2_aux_available())
    {
        KLOG_WARN(MOUSE, "controller has no mouse port");
        return false;
    }

    ps2_flush();

    /* A missing PS/2 mouse never acknowledges the reset command. */
    if (!aux_command(MOUSE_CMD_RESET))
    {
        KLOG_WARN(MOUSE, "no PS/2 mouse detected "
                         "(USB mice are handled separately)");
        return false;
    }

    /* Self-test result (0xAA) and device ID (0x00) follow the ACK. */
    (void)ps2_read_data(&scratch, ORIGIN_PS2_TIMEOUT_RESET);
    (void)ps2_read_data(&scratch, ORIGIN_PS2_TIMEOUT_NORMAL);

    if (!aux_command(MOUSE_CMD_SET_DEFAULTS))
        return false;

    detect_extensions();

    if (!aux_command(MOUSE_CMD_ENABLE_REPORT))
        return false;

    ps2_flush();
    active = true;

    KLOG_INFO(MOUSE, "PS/2 mouse ready, device id %u (%s)",
              (unsigned)device_id,
              device_id >= MOUSE_ID_WHEEL ? "scroll wheel supported"
                                          : "no scroll wheel reported");

    return true;
}

static int32_t clamp(int32_t value, uint32_t limit)
{
    if (value < 0)
        return 0;

    if (limit != 0 && value > (int32_t)limit - 1)
        return (int32_t)limit - 1;

    return value;
}

static void log_buttons(void)
{
    KLOG_INFO(MOUSE, "buttons %c%c%c x=%d y=%d",
              (state.buttons & ORIGIN_MOUSE_BUTTON_LEFT)   ? 'L' : '-',
              (state.buttons & ORIGIN_MOUSE_BUTTON_MIDDLE) ? 'M' : '-',
              (state.buttons & ORIGIN_MOUSE_BUTTON_RIGHT)  ? 'R' : '-',
              (int)state.x, (int)state.y);
}

void mouse_apply(int32_t dx, int32_t dy, int32_t wheel, uint8_t buttons)
{
    uint8_t previous_buttons = state.buttons;

    /* Screen coordinates: +x is right, +y is down. */
    state.x = clamp(state.x + dx, bound_width);
    state.y = clamp(state.y + dy, bound_height);
    state.buttons = buttons;

    /*
     * The wheel counter is positive for wheel-up. Queue scrolling
     * only; console_service() performs framebuffer rendering later.
     */
    if (wheel != 0)
    {
        state.wheel += wheel;
        console_scroll(wheel * ORIGIN_MOUSE_SCROLL_LINES);

        KLOG_DEBUG(MOUSE, "wheel %s by %d (total %d)",
                   wheel > 0 ? "up" : "down",
                   (int)(wheel > 0 ? wheel : -wheel),
                   (int)state.wheel);
    }

    if (buttons != previous_buttons)
        log_buttons();

    if (dx != 0 || dy != 0)
        KLOG_TRACE(MOUSE, "move dx=%d dy=%d -> x=%d y=%d",
                   (int)dx, (int)dy, (int)state.x, (int)state.y);
}

static void process_packet(void)
{
    uint8_t flags = packet[0];

    /* Discard packets where the hardware reports counter overflow. */
    if ((flags & MOUSE_PACKET_OVERFLOW) != 0)
    {
        KLOG_DEBUG(MOUSE, "dropped packet with overflow flags 0x%x",
                   (unsigned)flags);
        return;
    }

    KLOG_TRACE(MOUSE, "packet %02x %02x %02x %02x",
               (unsigned)packet[0], (unsigned)packet[1],
               (unsigned)packet[2], (unsigned)packet[3]);

    /* 9-bit two's complement: the sign bits live in the flags byte. */
    int32_t dx = (int32_t)packet[1] - (int32_t)(((uint32_t)flags << 4) & 0x100U);
    int32_t dy = (int32_t)packet[2] - (int32_t)(((uint32_t)flags << 3) & 0x100U);

    int32_t wheel_delta = 0;
    uint8_t buttons = flags & 0x07U;

    if (packet_size == 4)
    {
        if (device_id == MOUSE_ID_FIVE_BUTTON)
        {
            /* Low nibble is a signed 4-bit wheel delta. */
            int32_t wheel = packet[3] & 0x0F;

            if ((wheel & 0x08) != 0)
                wheel -= 16;

            /*
             * The PS/2 wheel axis is "Z": positive means the wheel was
             * rolled toward the user (down), negative away (up). The
             * driver's public convention is the opposite (+ = up), so
             * the hardware value is negated.
             */
            wheel_delta = -wheel;

            if ((packet[3] & 0x10U) != 0)
                buttons |= ORIGIN_MOUSE_BUTTON_BACK;

            if ((packet[3] & 0x20U) != 0)
                buttons |= ORIGIN_MOUSE_BUTTON_FORWARD;
        }
        else
        {
            /* Signed 8-bit Z axis; negated as explained above. */
            wheel_delta = -(int32_t)(int8_t)packet[3];
        }
    }

    /* PS/2 reports "up" as positive Y; screen coordinates grow downward. */
    mouse_apply(dx, -dy, wheel_delta, buttons);
}

void mouse_handle_byte(uint8_t byte)
{
    if (!active)
        return;

    /* The first byte of every packet has bit 3 set; use it to resync. */
    if (packet_index == 0 && (byte & MOUSE_PACKET_ALWAYS_ONE) == 0)
    {
        KLOG_TRACE(MOUSE, "resync: discarded byte 0x%02x", (unsigned)byte);
        return;
    }

    packet[packet_index++] = byte;

    if (packet_index < packet_size)
        return;

    packet_index = 0;
    process_packet();
}

void mouse_get_state(ORIGIN_MOUSE_STATE *out)
{
    if (out == NULL)
        return;

    uint64_t flags;

    /*
     * Interrupt-safe snapshot: the state is never read half-updated.
     * The previous interrupt flag is restored rather than forced on,
     * so this is safe to call before the first sti.
     */
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    *out = state;

    if ((flags & 0x200U) != 0)
        __asm__ volatile ("sti" : : : "memory");
}