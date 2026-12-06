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

#include <stdint.h>

#include "origin/kernel/panic/format.h"
#include "origin/drivers/serial/serial.h"

/**
 * Write a label and a 64-bit value in hexadecimal to the serial port.
 *
 * The value is represented using exactly 16 uppercase hexadecimal
 * digits, including leading zeroes, preceded by the "0x" prefix.
 *
 * Example output:
 *     label0x0123456789ABCDEF
 *
 * Serial output keeps panic diagnostics independent of the
 * graphical framebuffer and console.
 *
 * @param label Text written before the hexadecimal value.
 * @param value 64-bit value to format.
 */
void panic_write_hex64(const char *label, uint64_t value)
{
    static const char hex_digits[] = "0123456789ABCDEF";

    /* Prefix, 16 hexadecimal digits, and terminating null byte. */
    char buffer[19];

    buffer[0] = '0';
    buffer[1] = 'x';

    /*
     * Extract hexadecimal digits from most significant to least
     * significant, processing four bits per output character.
     */
    for (unsigned int i = 0; i < 16; ++i)
    {
        unsigned int shift = 60 - (i * 4);
        unsigned int digit = (unsigned int)((value >> shift) & 0xF);

        buffer[i + 2] = hex_digits[digit];
    }

    buffer[18] = '\0';

    /* Emit the label, fixed-width value, and trailing newline. */
    serial_write(label);
    serial_write(buffer);
    serial_write("\n");
}