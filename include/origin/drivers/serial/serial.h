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

#ifndef SERIAL_H
#define SERIAL_H

/*
 * Initializes the COM1 serial port.
 *
 * Configures the UART for polling-based transmission without requiring
 * interrupt handling. Transmission uses a bounded wait so an unavailable
 * UART cannot indefinitely stall early boot or fatal-error reporting.
 */
void serial_init(void);

/*
 * Transmits a single character through the serial port.
 *
 * Waits for the UART transmit-holding register to become ready, subject
 * to an implementation-defined polling limit. The character is dropped
 * if the UART does not become ready within that limit.
 *
 * @param character Character to transmit.
 */
void serial_write_char(const char character);

/*
 * Transmits a null-terminated string through the serial port.
 *
 * Sends characters sequentially until the null terminator is reached.
 *
 * @param message Pointer to the string to transmit.
 */
void serial_write(const char *message);

#endif