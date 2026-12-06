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

#include "origin/kernel/panic/panic.h"
#include "origin/kernel/panic/format.h"
#include "origin/kernel/panic/register_context.h"
#include "origin/drivers/serial/serial.h"

/* Assembly routine that captures the processor's register context. */
extern void register_capture(ORIGIN_REGISTER_CONTEXT *context);

/**
 * Halt the processor permanently.
 *
 * Maskable interrupts are disabled before the processor enters
 * the halt loop. This function never returns.
 */
static ORIGIN_NORETURN void panic_halt(void)
{
    for (;;)
        __asm__ volatile ("cli; hlt");
}

/**
 * Report a fatal kernel error and halt the system.
 *
 * Panic diagnostics are written directly to the serial port so that
 * reporting remains independent of framebuffer and console state.
 *
 * The processor's register context is captured before the diagnostic
 * register dump is generated.
 *
 * @param message Description of the fatal error, or NULL if unavailable.
 */
ORIGIN_NORETURN void panic(const char *message)
{
    /* Prevent maskable interrupts from interrupting panic reporting. */
    __asm__ volatile ("cli" ::: "memory");

    /* Print the panic banner. */
    serial_write("\n");
    serial_write("========================================\n");
    serial_write("       ORIGIN OS - KERNEL PANIC\n");
    serial_write("========================================\n\n");

    /* Report the panic reason when one is available. */
    serial_write("Reason: ");

    if (message != NULL)
    {
        serial_write(message);
    }
    else
    {
        serial_write("(no reason provided)");
    }

    serial_write("\n\n");

    /*
     * Capture the processor context before performing the register
     * dump. The assembly implementation must match the structure
     * layout defined by ORIGIN_REGISTER_CONTEXT.
     */
    ORIGIN_REGISTER_CONTEXT context;
    register_capture(&context);

    serial_write("Register snapshot:\n");

    /* Dump general-purpose registers. */
    panic_write_hex64("RAX:    ", context.general_purpose_registers.RAX);
    panic_write_hex64("RBX:    ", context.general_purpose_registers.RBX);
    panic_write_hex64("RCX:    ", context.general_purpose_registers.RCX);
    panic_write_hex64("RDX:    ", context.general_purpose_registers.RDX);
    panic_write_hex64("RSI:    ", context.general_purpose_registers.RSI);
    panic_write_hex64("RDI:    ", context.general_purpose_registers.RDI);
    panic_write_hex64("RBP:    ", context.general_purpose_registers.RBP);
    panic_write_hex64("R8:     ", context.general_purpose_registers.R8);
    panic_write_hex64("R9:     ", context.general_purpose_registers.R9);
    panic_write_hex64("R10:    ", context.general_purpose_registers.R10);
    panic_write_hex64("R11:    ", context.general_purpose_registers.R11);
    panic_write_hex64("R12:    ", context.general_purpose_registers.R12);
    panic_write_hex64("R13:    ", context.general_purpose_registers.R13);
    panic_write_hex64("R14:    ", context.general_purpose_registers.R14);
    panic_write_hex64("R15:    ", context.general_purpose_registers.R15);

    /* Dump stack and execution state. */
    panic_write_hex64("RSP:    ", context.stack_and_execution.RSP);
    panic_write_hex64("RIP:    ", context.stack_and_execution.RIP);
    panic_write_hex64("RFLAGS: ", context.stack_and_execution.RFLAGS);

    /*
     * UINT64_MAX indicates that exception metadata is unavailable.
     * Otherwise, report the captured exception vector and error code.
     */
    if (context.exception_vector != UINT64_MAX)
    {
        panic_write_hex64(
            "Exception vector: ",
            context.exception_vector
        );

        panic_write_hex64(
            "Error code:       ",
            context.error_code
        );
    }
    else
    {
        serial_write("Exception metadata: unavailable\n");
    }

    /* Indicate that panic handling has completed. */
    serial_write("\nSystem halted.\n");

    panic_halt();
}