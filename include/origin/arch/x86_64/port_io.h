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

#ifndef ORIGIN_ARCH_X86_64_PORT_IO_H
#define ORIGIN_ARCH_X86_64_PORT_IO_H

#include <stdint.h>

/*
 * Writes an 8-bit value to an x86 I/O port.
 *
 * @param port  The 16-bit I/O port address.
 * @param value The byte to write.
 */
void outb(uint16_t port, uint8_t value);

/*
 * Reads an 8-bit value from an x86 I/O port.
 *
 * @param port The 16-bit I/O port address.
 * @return The byte read from the specified port.
 */
uint8_t inb(uint16_t port);

#endif