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

/* Upper bound on bytes drained per poll. */
#define PS2_DRAIN_LIMIT         32U

static bool controller_present;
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

    controller_present = false;
    aux_present = false;

    /* 0xFF means the bus floats: there is no i8042 on this machine. */
    if (inb(PS2_STATUS_PORT) == 0xFF)
    {
        KLOG_WARN(PS2, "status port floats (0xFF): no i8042 controller");
        return false;
    }

    controller_present = true;

    /*
     * Laptop embedded controllers only emulate an i8042, and some are
     * slow or ignore commands. The firmware already had the keyboard
     * working, so no failure below is fatal: polling still reads it.
     */
    (void)write_command(PS2_CMD_DISABLE_KBD);
    (void)write_command(PS2_CMD_DISABLE_AUX);
    ps2_flush();

    if (read_config(&config))
    {
        /*
         * Input is polled, so the device IRQs stay off. Translation
         * makes the keyboard report scancode set 1 for keyboard.c.
         */
        config &= (uint8_t)~(PS2_CFG_KBD_IRQ | PS2_CFG_AUX_IRQ |
                             PS2_CFG_KBD_CLOCK_OFF);
        config |= PS2_CFG_TRANSLATION;
        (void)write_config(config);
    }
    else
    {
        KLOG_WARN(PS2, "no configuration byte; keeping firmware settings");
    }

    if (write_command(PS2_CMD_ENABLE_AUX) && read_config(&config))
        aux_present = (config & PS2_CFG_AUX_CLOCK_OFF) == 0;

    (void)write_command(PS2_CMD_ENABLE_KBD);
    ps2_flush();

    KLOG_INFO(PS2, "i8042 ready, mouse port %s",
              aux_present ? "present" : "absent");

    return true;
}

/*
 * Keyboard and mouse deliver bytes through the same output buffer, so
 * one routine drains it and routes each byte by its source bit.
 */
void ps2_poll(void)
{
    if (!controller_present)
        return;

    for (uint32_t i = 0; i < PS2_DRAIN_LIMIT; ++i)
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
