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

#include <stddef.h>

#include "origin/boot/boot_info.h"
#include "origin/mm/memory_map.h"
#include "origin/video/framebuffer.h"
#include "origin/printk/printk.h"
#include "origin/console/console.h"
#include "origin/video/color/framebuffer_color.h"
#include "origin/drivers/serial/serial.h"
#include "origin/arch/x86_64/gdt/gdt.h"
#include "origin/arch/x86_64/idt/idt.h"
#include "origin/tests/memory/memory_map_dump.h"

/**
 * Halt the processor when early kernel initialization fails.
 *
 * Interrupts are disabled before halting because the kernel may not
 * have established a complete interrupt-handling environment.
 *
 * This function never returns.
 */
static _Noreturn void kernel_halt(void)
{
    for (;;)
        __asm__ volatile ("cli; hlt");
}

/**
 * Kernel entry point.
 *
 * Receives the boot information structure from the bootloader and
 * initializes the kernel's early memory, display, and interrupt
 * infrastructure.
 *
 * @param BootInfo Boot information describing the resources provided
 *                 by the bootloader.
 */
void kernel_main(ORIGIN_BOOT_INFO *BootInfo)
{
    /* Initialize serial output for early kernel diagnostics. */
    serial_init();

    /* Reject a missing boot information structure. */
    if (BootInfo == NULL)
    {
        serial_write("BOOT ERROR: BootInfo is NULL\n");
        kernel_halt();
    }

    /* Validate the boot information structure's identification magic. */
    if (BootInfo->magic != ORIGIN_BOOT_MAGIC)
    {
        serial_write("BOOT ERROR: Invalid boot information magic\n");
        kernel_halt();
    }

    /* Ensure that the bootloader uses a supported protocol version. */
    if (BootInfo->boot_protocol_major != ORIGIN_BOOT_PROTOCOL_MAJOR)
    {
        serial_write("BOOT ERROR: Unsupported boot protocol version\n");
        kernel_halt();
    }

    /*
     * Import the final UEFI memory map before initializing subsystems
     * that may eventually depend on physical memory allocation.
     *
     * The memory manager exposes conventional RAM while keeping
     * firmware-owned and loader-owned regions reserved.
     */
    ORIGIN_MEMORY_MAP_INFO memory_map_info = {0};

    if (!origin_memory_map_init(BootInfo, &memory_map_info))
    {
        serial_write("BOOT ERROR: Invalid or unavailable memory map\n");
        kernel_halt();
    }

    /*
     * Initialize framebuffer output and the text console after
     * validating the boot information and importing the memory map.
     */
    framebuffer_init(BootInfo);
    console_init(BootInfo);

    /*
     * Initialize the GDT and TSS before loading the IDT.
     *
     * The double-fault interrupt gate uses IST1, whose stack pointer
     * is configured through the TSS.
     */
    gdt_init();
    idt_init();

    printk("[MM] Memory map initialized successfully.\n");

    /* Prepare the initial kernel display. */
    console_clear();

    console_headLine(
        "Welcome to ORIGIN OS",
        40,
        40,
        3,
        ORIGIN_COLOR_WHITE
    );

    /* Report the kernel initialization status. */
    printk("\nORIGIN OS\n");
    printk_color("Status: ", ORIGIN_COLOR_GREEN);
    printk("READY\n");
    printk("Kernel initialized successfully.\n");
    printk_color("System ready.\n", ORIGIN_COLOR_GREEN);

    /* Print the imported memory map for early debugging. */
    origin_test_dump_memory_map(BootInfo);

    /* Report successful initialization through the serial port. */
    serial_write("ORIGIN OS: READY to launch\n");

    /*
     * Keep the processor idle until another kernel subsystem,
     * such as the scheduler, takes control.
     */
    for (;;)
        __asm__ volatile ("hlt");
}