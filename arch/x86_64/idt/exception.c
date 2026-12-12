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
#include <origin/arch/x86_64/idt/irq.h>
#include <origin/console/console.h>
#include <origin/log/log.h>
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
 * Writes a fatal-exception message. origin_log_emergency() is called
 * before the first report, which makes printk write synchronously to
 * BOTH the framebuffer console and the serial port regardless of the
 * build's log sinks, so the failure is never hidden.
 */
static void report(const char *text)
{
    printk_color(text, ORIGIN_COLOR_RED);
}

/* Writes "label" followed by a formatted 64-bit value. */
static void report_value(const char *label, uint64_t value)
{
    char text[19];

    format_hex64(text, value);

    report(label);
    report(text);
}

/*
 * Dispatches an interrupt or CPU exception.
 *
 * Receives the register frame constructed by the assembly entry
 * stubs through the x86-64 calling convention.
 *
 * Hardware IRQs (vectors 32-47) are routed to their registered
 * handlers and then return to the interrupted code. Anything else
 * is a fatal CPU exception: the state is reported and the kernel
 * halts.
 */
void exception_dispatcher(ORIGIN_EXCEPTION_FRAME *frame)
{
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

    /* Hardware interrupts are handled and resumed, not fatal. */
    if (irq_dispatch(frame))
        return;

    /* Report the exception and its associated processor state. */
    origin_log_emergency();
    report("\nORIGIN OS: FATAL EXCEPTION\n");
    report_value("Vector: ", frame->vector);
    report_value("\nError code: ", frame->error_code);
    report_value("\nRIP: ", frame->rip);
    report_value("\nRSP: ", frame->rsp);

    /* A page fault also reports the address that was accessed. */
    if (frame->vector == 14)
    {
        uint64_t faulting_address;

        __asm__ volatile ("mov %%cr2, %0" : "=r"(faulting_address));
        report_value("\nCR2: ", faulting_address);
    }

    report("\n");

    /* Make sure the final lines are actually painted before halting. */
    console_flush();

    /* Fatal exceptions terminate normal kernel execution. */
    for (;;)
    {
        __asm__ volatile ("cli; hlt");
    }
}
