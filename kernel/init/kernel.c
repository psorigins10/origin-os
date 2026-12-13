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
#include "origin/drivers/pic/pic.h"
#include "origin/drivers/timer/pit.h"
#include "origin/drivers/input/ps2.h"
#include "origin/drivers/input/keyboard.h"
#include "origin/drivers/input/mouse.h"
#include "origin/drivers/usb/xhci.h"
#include "origin/tests/memory/memory_map_dump.h"
#include "origin/log/log.h"
#include "origin/shell/shell.h"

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

/*
 * Report a boot failure before the framebuffer console exists. Only the
 * serial port is usable at this point.
 */
static _Noreturn void boot_error_early(const char *message)
{
    serial_write("BOOT ERROR: ");
    serial_write(message);
    serial_write("\n");
    kernel_halt();
}

/* Report a boot failure once the console is up: screen and serial. */
static _Noreturn void boot_error(const char *message)
{
    printk_color("BOOT ERROR: ", ORIGIN_COLOR_RED);
    printk_color(message, ORIGIN_COLOR_RED);
    printk_color("\n", ORIGIN_COLOR_RED);
    serial_write("BOOT ERROR: ");
    serial_write(message);
    serial_write("\n");
    console_flush();
    kernel_halt();
}

/**
 * Kernel entry point.
 *
 * Receives the boot information structure from the bootloader and
 * initializes the kernel's early memory, display, and interrupt
 * infrastructure.
 *
 * Every step is recorded with KLOG_* in a per-component log. Nothing
 * is printed during boot; inspect the logs from the kernel shell with
 * "log list" and "log show <component> --display|--serial|--both".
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
        boot_error_early("BootInfo is NULL");

    /* Validate the boot information structure's identification magic. */
    if (BootInfo->magic != ORIGIN_BOOT_MAGIC)
        boot_error_early("Invalid boot information magic");

    /* Ensure that the bootloader uses a supported protocol version. */
    if (BootInfo->boot_protocol_major != ORIGIN_BOOT_PROTOCOL_MAJOR)
        boot_error_early("Unsupported boot protocol version");

    /*
     * Bring up the framebuffer console before anything else so that
     * the shell and early diagnostics can reach the screen. The screen is
     * cleared exactly once, here, and never again: clearing later would
     * erase the boot log.
     */
    framebuffer_init(BootInfo);
    console_init(BootInfo);
    console_clear();

    console_headLine(
        "Welcome to ORIGIN OS",
        40,
        40,
        3,
        ORIGIN_COLOR_WHITE
    );

    {
        uint32_t columns;
        uint32_t rows;

        console_get_size(&columns, &rows);

        KLOG_INFO(VIDEO, "framebuffer %ux%u, %u pixels per scanline, "
                         "base 0x%lx, %lu KiB",
                  (unsigned)BootInfo->fb_width,
                  (unsigned)BootInfo->fb_height,
                  (unsigned)BootInfo->fb_pixels_per_scanline,
                  (unsigned long)BootInfo->fb_base,
                  (unsigned long)(BootInfo->fb_size / 1024U));
        KLOG_INFO(CONSOLE, "text console %ux%u cells (8x16 font)",
                  (unsigned)columns, (unsigned)rows);
    }

    KLOG_INFO(SERIAL, "COM1 initialized (115200 8N1)");

    /*
     * Initialize the GDT and TSS before loading the IDT.
     *
     * The double-fault interrupt gate uses IST1, whose stack pointer
     * is configured through the TSS.
     */
    gdt_init();
    KLOG_INFO(CPU, "GDT and TSS loaded");

    idt_init();
    KLOG_INFO(CPU, "IDT loaded (exceptions and IRQ stubs installed)");

    /*
     * Import the final UEFI memory map before initializing subsystems
     * that may eventually depend on physical memory allocation.
     *
     * The memory manager exposes conventional RAM while keeping
     * firmware-owned and loader-owned regions reserved.
     */
    ORIGIN_MEMORY_MAP_INFO memory_map_info = {0};

    if (!origin_memory_map_init(BootInfo, &memory_map_info))
        boot_error("Invalid or unavailable memory map");

    KLOG_INFO(MM, "memory map initialized: %lu descriptors, "
                  "%lu conventional regions, %lu MiB usable",
              (unsigned long)memory_map_info.descriptor_count,
              (unsigned long)memory_map_info.conventional_region_count,
              (unsigned long)(memory_map_info.conventional_bytes >> 20));

    /* Record the imported memory map (view: "log show memory"). */
    origin_test_dump_memory_map(BootInfo);

    /*
     * Hardware interrupts.
     *
     * The PIC is remapped away from the CPU exception vectors and
     * every line is masked; each driver unmasks only its own line
     * when it registers a handler.
     */
    pic_remap();
    pit_init(100);

    /*
     * Input is polled from the idle loop, so it does not depend on how
     * the firmware left interrupt routing. PS/2 covers most built-in
     * laptop keyboards; the xHCI driver covers USB keyboards and mice.
     */
    bool ps2_ok = ps2_init();
    bool keyboard_ack = ps2_ok && keyboard_init();

    /* Also sets the pointer bounds used by the USB mouse. */
    (void)mouse_init(BootInfo->fb_width, BootInfo->fb_height);

    usb_init();

    printkf("Input: PS/2 %s%s\n",
            ps2_ok ? "controller found" : "controller not found",
            !ps2_ok ? "" : keyboard_ack ? ", keyboard answered"
                                        : ", keyboard silent");
    printkf("Input: USB %u controller(s), %u keyboard(s), %u mouse/mice\n",
            (unsigned)usb_controller_count(),
            (unsigned)usb_keyboard_count(),
            (unsigned)usb_mouse_count());

    /* Report the kernel initialization status. */
    printk("\nORIGIN OS\n");
    printk_color("Status: ", ORIGIN_COLOR_GREEN);
    printk("READY\n");
    printk("Kernel initialized successfully.\n");
    printk_color("System ready.\n", ORIGIN_COLOR_GREEN);
    printk_color("Type 'help' for commands or 'log list' to inspect "
                 "kernel logs.\n\n", ORIGIN_COLOR_GRAY);

    KLOG_INFO(BOOT, "ORIGIN OS: READY to launch");

    /* Start the command line and paint everything before interrupts. */
    shell_init();
    console_flush();

    /*
     * Every console write above has finished, so it is now safe to
     * let interrupt handlers log. Interrupts stay off until here.
     */
    __asm__ volatile ("sti");

    /*
     * Poll the input devices until another kernel subsystem, such as
     * the scheduler, takes control.
     */
    for (;;)
    {
        /* "hlt" would sleep until an interrupt that may never come. */
        __asm__ volatile ("pause");

        ps2_poll();
        usb_poll();

        /*
         * Input decoding only records log lines and queues keys and
         * scroll requests. Here, stream watched
         * logs, run the shell on typed characters, then apply scrolling
         * and repaint the console.
         */
        origin_log_flush();
        shell_service();
        console_service();
    }
}
