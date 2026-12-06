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

#include <origin/arch/x86_64/idt/exception.h>
#include <origin/printk/printk.h>

/*
 * Formats a 64-bit value as a fixed-width hexadecimal string.
 *
 * Output format: 0x0123456789ABCDEF
 *
 * The destination must contain at least 19 bytes:
 * 2 prefix characters, 16 hexadecimal digits, and a null terminator.
 */
static void format_hex64(char buffer[19], uint64_t value)
{
    static const char digits[] = "0123456789ABCDEF";

    buffer[0] = '0';
    buffer[1] = 'x';

    for (unsigned int i = 0; i < 16; ++i)
    {
        unsigned int shift = (15U - i) * 4U;
        unsigned int digit = (unsigned int)((value >> shift) & 0xF);

        buffer[2 + i] = digits[digit];
    }

    buffer[18] = '\0';
}

/*
 * Dispatches a CPU exception.
 *
 * Receives the register frame constructed by the assembly exception
 * entry stubs through the x86-64 calling convention.
 *
 * Reports essential diagnostic information and halts execution.
 */
void exception_dispatcher(ORIGIN_EXCEPTION_FRAME *frame)
{
    char vector_text[19];
    char error_text[19];
    char rip_text[19];

    /*
     * A null frame indicates an invalid exception-entry state.
     * Avoid dereferencing it and halt without further diagnostics.
     */
    if (frame == NULL)
    {
        for (;;)
        {
            __asm__ volatile ("cli; hlt");
        }
    }

    /* Convert the exception fields into fixed-width hexadecimal strings. */
    format_hex64(vector_text, frame->vector);
    format_hex64(error_text, frame->error_code);
    format_hex64(rip_text, frame->rip);

    /* Report the exception and its associated processor state. */
    printk("ORIGIN OS: FATAL EXCEPTION\n");
    printk("Vector: ");
    printk(vector_text);
    printk("\nError code: ");
    printk(error_text);
    printk("\nRIP: ");
    printk(rip_text);
    printk("\n");

    /* Fatal exceptions terminate normal kernel execution. */
    for (;;)
    {
        __asm__ volatile ("cli; hlt");
    }
}