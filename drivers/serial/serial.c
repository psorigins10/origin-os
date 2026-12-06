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

#include "origin/drivers/serial/serial.h"
#include "origin/arch/x86_64/port_io.h"

/*
 * COM1 is the conventional first PC UART.
 *
 * Polling is used during early boot and panic handling so serial
 * output does not depend on interrupt availability.
 */
#define COM1_BASE 0x3F8

/*
 * Bounds transmitter polling when firmware or virtual hardware
 * does not provide a usable UART.
 */
#define SERIAL_TX_POLL_LIMIT 1000000U

/*
 * Initializes the COM1 UART with a baud rate of 115200
 * and an 8-N-1 serial configuration.
 */
void serial_init(void)
{
    /* Disable UART interrupts during initialization. */
    outb(COM1_BASE + 1, 0);

    /* Enable DLAB to access the baud-rate divisor registers. */
    outb(COM1_BASE + 3, 0x80);

    /* Configure the baud-rate divisor for 115200 baud. */
    outb(COM1_BASE + 0, 1);
    outb(COM1_BASE + 1, 0);

    /*
     * Configure 8 data bits, no parity, and one stop bit.
     * Clearing DLAB restores normal register access.
     */
    outb(COM1_BASE + 3, 0x03);

    /* Enable the FIFO and clear its transmit and receive buffers. */
    outb(COM1_BASE + 2, 0xC7);

    /* Enable DTR, RTS, and OUT2 in the modem-control register. */
    outb(COM1_BASE + 4, 0x0B);
}

/*
 * Transmits one character through COM1.
 *
 * Transmission is best-effort. The polling limit prevents an
 * unavailable or unresponsive UART from blocking indefinitely.
 */
void serial_write_char(const char character)
{
    for (uint32_t attempt = 0; attempt < SERIAL_TX_POLL_LIMIT; ++attempt)
    {
        /* Check the transmitter holding register status. */
        if ((inb(COM1_BASE + 5) & 0x20) != 0)
        {
            outb(COM1_BASE, (uint8_t)character);
            return;
        }
    }
}

/*
 * Transmits a null-terminated string through COM1.
 */
void serial_write(const char *message)
{
    if (message == 0)
    {
        return;
    }

    while (*message != '\0')
    {
        serial_write_char(*message);
        ++message;
    }
}