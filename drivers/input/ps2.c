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
#include <stdint.h>

#include "origin/arch/x86_64/idt/irq.h"
#include "origin/arch/x86_64/port_io.h"
#include "origin/drivers/input/keyboard.h"
#include "origin/drivers/input/mouse.h"
#include "origin/drivers/input/ps2.h"
#include "origin/log/log.h"

#define PS2_DATA_PORT       0x60
#define PS2_STATUS_PORT     0x64
#define PS2_COMMAND_PORT    0x64

/* Status register bits. */
#define PS2_STATUS_OUTPUT_FULL  0x01
#define PS2_STATUS_INPUT_FULL   0x02
#define PS2_STATUS_AUX_DATA     0x20
#define PS2_STATUS_ERROR_MASK   0xC0   /* parity and timeout errors */

/* Controller commands. */
#define PS2_CMD_READ_CONFIG     0x20
#define PS2_CMD_WRITE_CONFIG    0x60
#define PS2_CMD_DISABLE_AUX     0xA7
#define PS2_CMD_ENABLE_AUX      0xA8
#define PS2_CMD_DISABLE_KBD     0xAD
#define PS2_CMD_ENABLE_KBD      0xAE
#define PS2_CMD_WRITE_AUX       0xD4

/* Controller configuration byte bits. */
#define PS2_CFG_KBD_IRQ         0x01
#define PS2_CFG_AUX_IRQ         0x02
#define PS2_CFG_KBD_CLOCK_OFF   0x10
#define PS2_CFG_AUX_CLOCK_OFF   0x20
#define PS2_CFG_TRANSLATION     0x40

#define PS2_IRQ_KEYBOARD        1U
#define PS2_IRQ_MOUSE           12U

/* Upper bound on bytes drained per interrupt. */
#define PS2_IRQ_DRAIN_LIMIT     32U

static bool aux_present;

static bool wait_input_clear(void)
{
    for (uint32_t i = 0; i < ORIGIN_PS2_TIMEOUT_NORMAL; ++i)
    {
        if ((inb(PS2_STATUS_PORT) & PS2_STATUS_INPUT_FULL) == 0)
            return true;
    }

    return false;
}

static bool write_command(uint8_t command)
{
    if (!wait_input_clear())
        return false;

    outb(PS2_COMMAND_PORT, command);
    return true;
}

static bool write_data(uint8_t data)
{
    if (!wait_input_clear())
        return false;

    outb(PS2_DATA_PORT, data);
    return true;
}

static bool read_config(uint8_t *config)
{
    return write_command(PS2_CMD_READ_CONFIG) &&
           ps2_read_data(config, ORIGIN_PS2_TIMEOUT_NORMAL);
}

static bool write_config(uint8_t config)
{
    return write_command(PS2_CMD_WRITE_CONFIG) && write_data(config);
}

bool ps2_read_data(uint8_t *byte, uint32_t spin_limit)
{
    for (uint32_t i = 0; i < spin_limit; ++i)
    {
        if ((inb(PS2_STATUS_PORT) & PS2_STATUS_OUTPUT_FULL) != 0)
        {
            *byte = inb(PS2_DATA_PORT);
            return true;
        }
    }

    return false;
}

void ps2_flush(void)
{
    /* Bounded so a stuck status bit cannot hang the kernel. */
    for (uint32_t i = 0; i < 64U; ++i)
    {
        if ((inb(PS2_STATUS_PORT) & PS2_STATUS_OUTPUT_FULL) == 0)
            return;

        (void)inb(PS2_DATA_PORT);
    }
}

bool ps2_write_kbd(uint8_t byte)
{
    return write_data(byte);
}

bool ps2_write_aux(uint8_t byte)
{
    return write_command(PS2_CMD_WRITE_AUX) && write_data(byte);
}

bool ps2_aux_available(void)
{
    return aux_present;
}

bool ps2_init(void)
{
    uint8_t config;

    /* 0xFF means the bus floats: there is no i8042 on this machine. */
    if (inb(PS2_STATUS_PORT) == 0xFF)
    {
        KLOG_WARN(PS2, "status port floats (0xFF): no i8042 controller");
        return false;
    }

    /* Quiet both channels while the controller is configured. */
    if (!write_command(PS2_CMD_DISABLE_KBD) ||
        !write_command(PS2_CMD_DISABLE_AUX))
    {
        return false;
    }

    ps2_flush();

    if (!read_config(&config))
        return false;

    /*
     * Keep both IRQs off for now. Translation is forced on so the
     * keyboard always reports scancode set 1, which keyboard.c decodes.
     */
    config &= (uint8_t)~(PS2_CFG_KBD_IRQ | PS2_CFG_AUX_IRQ);
    config |= PS2_CFG_TRANSLATION;

    if (!write_config(config))
        return false;

    /*
     * Enabling the second channel clears its clock-disable bit only
     * on dual-channel controllers, which tells us a mouse port exists.
     */
    aux_present = false;

    if (write_command(PS2_CMD_ENABLE_AUX) && read_config(&config))
        aux_present = (config & PS2_CFG_AUX_CLOCK_OFF) == 0;

    if (!write_command(PS2_CMD_ENABLE_KBD))
        return false;

    ps2_flush();

    KLOG_INFO(PS2, "i8042 ready, mouse port %s",
              aux_present ? "present" : "absent");

    return true;
}

/*
 * Shared handler for IRQ 1 and IRQ 12.
 *
 * Both devices deliver bytes through the same output buffer, so one
 * routine drains it and routes each byte by its source bit.
 */
static void ps2_irq(void)
{
    for (uint32_t i = 0; i < PS2_IRQ_DRAIN_LIMIT; ++i)
    {
        uint8_t status = inb(PS2_STATUS_PORT);

        if ((status & PS2_STATUS_OUTPUT_FULL) == 0)
            return;

        /* The byte must always be read, or the controller stalls. */
        uint8_t data = inb(PS2_DATA_PORT);

        if ((status & PS2_STATUS_ERROR_MASK) != 0)
        {
            KLOG_WARN(PS2, "byte 0x%02x discarded: status 0x%02x "
                           "reports a parity/timeout error",
                      (unsigned)data, (unsigned)status);
            continue;
        }

        KLOG_TRACE(PS2, "%s byte 0x%02x",
                   (status & PS2_STATUS_AUX_DATA) ? "mouse" : "keyboard",
                   (unsigned)data);

        if ((status & PS2_STATUS_AUX_DATA) != 0)
            mouse_handle_byte(data);
        else
            keyboard_handle_byte(data);
    }
}

void ps2_start(bool keyboard_ok, bool mouse_ok)
{
    uint8_t config;

    ps2_flush();

    if (!read_config(&config))
    {
        KLOG_ERROR(PS2, "could not read controller configuration; input IRQs remain disabled");
        return;
    }

    /* Register handlers before enabling device IRQ generation. */
    if (keyboard_ok && !irq_register((uint8_t)PS2_IRQ_KEYBOARD, ps2_irq))
    {
        KLOG_ERROR(PS2, "could not register keyboard IRQ 1");
        keyboard_ok = false;
    }

    if (mouse_ok && !irq_register((uint8_t)PS2_IRQ_MOUSE, ps2_irq))
    {
        KLOG_ERROR(PS2, "could not register mouse IRQ 12");
        mouse_ok = false;
    }

    config &= (uint8_t)~(PS2_CFG_KBD_IRQ | PS2_CFG_AUX_IRQ);
    if (keyboard_ok)
        config |= PS2_CFG_KBD_IRQ;
    if (mouse_ok)
        config |= PS2_CFG_AUX_IRQ;

    /* Keep an unavailable device's clock disabled. */
    if (keyboard_ok)
        config &= (uint8_t)~PS2_CFG_KBD_CLOCK_OFF;
    else
        config |= PS2_CFG_KBD_CLOCK_OFF;

    if (mouse_ok)
        config &= (uint8_t)~PS2_CFG_AUX_CLOCK_OFF;
    else
        config |= PS2_CFG_AUX_CLOCK_OFF;

    if (!write_config(config))
    {
        KLOG_ERROR(PS2, "could not enable controller IRQs; keyboard=%s mouse=%s",
                   keyboard_ok ? "ready" : "off",
                   mouse_ok ? "ready" : "off");
        return;
    }

    KLOG_INFO(PS2, "interrupts enabled: keyboard=%s mouse=%s",
              keyboard_ok ? "yes" : "no", mouse_ok ? "yes" : "no");
}
