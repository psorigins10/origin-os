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
#include "origin/drivers/serial/serial.h"
#include "origin/lib/fmt.h"
#include "origin/printk/printk.h"

/* Report button presses and releases to serial and the screen. */
#ifndef ORIGIN_MOUSE_REPORT_BUTTONS
#define ORIGIN_MOUSE_REPORT_BUTTONS 1
#endif

/* Wheel packets are consumed by the console; logging each one is noisy. */
#ifndef ORIGIN_MOUSE_REPORT_WHEEL
#define ORIGIN_MOUSE_REPORT_WHEEL 0
#endif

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
        serial_write("[MOUSE] controller has no mouse port\n");
        return false;
    }

    ps2_flush();

    /* A missing PS/2 mouse never acknowledges the reset command. */
    if (!aux_command(MOUSE_CMD_RESET))
    {
        serial_write("[MOUSE] no PS/2 mouse detected "
                     "(a USB mouse needs a USB driver)\n");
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

    {
        char digits[21];

        serial_write("[MOUSE] PS/2 mouse ready, device id ");
        serial_write(origin_fmt_u64(digits, device_id));
        serial_write(device_id >= MOUSE_ID_WHEEL
                         ? " (scroll wheel supported)\n"
                         : " (no scroll wheel reported)\n");
    }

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

#if ORIGIN_MOUSE_REPORT_BUTTONS || ORIGIN_MOUSE_REPORT_WHEEL
static void append(char *destination, size_t capacity,
                   size_t *length, const char *text)
{
    while (*text != '\0' && *length + 1U < capacity)
        destination[(*length)++] = *text++;

    destination[*length] = '\0';
}

static void report_event(const char *label)
{
    char line[112];
    char digits[22];
    size_t length = 0;

    line[0] = '\0';

    append(line, sizeof(line), &length, "[MOUSE] ");
    append(line, sizeof(line), &length, label);
    append(line, sizeof(line), &length, " buttons=");
    append(line, sizeof(line), &length,
           (state.buttons & ORIGIN_MOUSE_BUTTON_LEFT) ? "L" : "-");
    append(line, sizeof(line), &length,
           (state.buttons & ORIGIN_MOUSE_BUTTON_MIDDLE) ? "M" : "-");
    append(line, sizeof(line), &length,
           (state.buttons & ORIGIN_MOUSE_BUTTON_RIGHT) ? "R" : "-");
    append(line, sizeof(line), &length, " wheel=");
    append(line, sizeof(line), &length, origin_fmt_i64(digits, state.wheel));
    append(line, sizeof(line), &length, " x=");
    append(line, sizeof(line), &length, origin_fmt_i64(digits, state.x));
    append(line, sizeof(line), &length, " y=");
    append(line, sizeof(line), &length, origin_fmt_i64(digits, state.y));
    append(line, sizeof(line), &length, "\n");

    serial_write(line);
    printk(line);
}
#endif

static void process_packet(void)
{
    uint8_t flags = packet[0];

    /* Discard packets where the hardware reports counter overflow. */
    if ((flags & MOUSE_PACKET_OVERFLOW) != 0)
        return;

    /* 9-bit two's complement: the sign bits live in the flags byte. */
    int32_t dx = (int32_t)packet[1] - (int32_t)(((uint32_t)flags << 4) & 0x100U);
    int32_t dy = (int32_t)packet[2] - (int32_t)(((uint32_t)flags << 3) & 0x100U);

    uint8_t previous_buttons = state.buttons;
    int32_t previous_wheel = state.wheel;
    uint8_t buttons = flags & 0x07U;

    if (packet_size == 4)
    {
        if (device_id == MOUSE_ID_FIVE_BUTTON)
        {
            /* Low nibble is a signed 4-bit wheel delta. */
            int32_t wheel = packet[3] & 0x0F;

            if ((wheel & 0x08) != 0)
                wheel -= 16;

            state.wheel += wheel;

            if ((packet[3] & 0x10U) != 0)
                buttons |= ORIGIN_MOUSE_BUTTON_BACK;

            if ((packet[3] & 0x20U) != 0)
                buttons |= ORIGIN_MOUSE_BUTTON_FORWARD;
        }
        else
        {
            state.wheel += (int8_t)packet[3];
        }
    }

    /* PS/2 reports "up" as positive Y; screen coordinates grow downward. */
    state.x = clamp(state.x + dx, bound_width);
    state.y = clamp(state.y - dy, bound_height);
    state.buttons = buttons;

    /*
     * The public wheel counter is positive for wheel-up. Queue scrolling
     * only; console_service() performs framebuffer rendering later.
     */
    int32_t wheel_delta = state.wheel - previous_wheel;
    if (wheel_delta != 0)
        console_scroll(wheel_delta * ORIGIN_MOUSE_SCROLL_LINES);

#if ORIGIN_MOUSE_REPORT_BUTTONS
    if (buttons != previous_buttons)
        report_event("buttons");
#endif

#if ORIGIN_MOUSE_REPORT_WHEEL
    if (wheel_delta != 0 && buttons == previous_buttons)
        report_event("wheel");
#else
    (void)previous_buttons;
#endif
}

void mouse_handle_byte(uint8_t byte)
{
    if (!active)
        return;

    /* The first byte of every packet has bit 3 set; use it to resync. */
    if (packet_index == 0 && (byte & MOUSE_PACKET_ALWAYS_ONE) == 0)
        return;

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
     * Interrupt-safe snapshot: the decoder only runs in IRQ context.
     * The previous interrupt flag is restored rather than forced on,
     * so this is safe to call before the first sti.
     */
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    *out = state;

    if ((flags & 0x200U) != 0)
        __asm__ volatile ("sti" : : : "memory");
}