/*
 * ORIXIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIXIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrixins)
 * Contact:    psorixins@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stddef.h>

#include "orixin/boot/boot_info.h"
#include "orixin/mm/memory_init.h"
#include "orixin/mm/memory_map.h"
#include "orixin/mm/pmm/buddy.h"
#include "orixin/video/framebuffer.h"
#include "orixin/printk/printk.h"
#include "orixin/console/console.h"
#include "orixin/video/color/framebuffer_color.h"
#include "orixin/drivers/serial/serial.h"
#include "orixin/arch/x86_64/gdt/gdt.h"
#include "orixin/arch/x86_64/idt/idt.h"
#include "orixin/drivers/pic/pic.h"
#include "orixin/drivers/timer/pit.h"
#include "orixin/drivers/input/ps2.h"
#include "orixin/drivers/input/keyboard.h"
#include "orixin/drivers/input/mouse.h"
#include "orixin/drivers/usb/xhci.h"
#include "orixin/tests/memory/memory_map_dump.h"
#include "orixin/log/log.h"
#include "orixin/shell/shell.h"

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
    printk_color("BOOT ERROR: ", ORIXIN_COLOR_RED);
    printk_color(message, ORIXIN_COLOR_RED);
    printk_color("\n", ORIXIN_COLOR_RED);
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
void kernel_main(ORIXIN_BOOT_INFO *BootInfo)
{
    /* Initialize serial output for early kernel diagnostics. */
    serial_init();

    /* Reject a missing boot information structure. */
    if (BootInfo == NULL)
        boot_error_early("BootInfo is NULL");

    /* Validate the boot information structure's identification magic. */
    if (BootInfo->magic != ORIXIN_BOOT_MAGIC)
        boot_error_early("Invalid boot information magic");

    /* Ensure that the bootloader uses a supported protocol version. */
    if (BootInfo->boot_protocol_major != ORIXIN_BOOT_PROTOCOL_MAJOR)
        boot_error_early("Unsupported boot protocol version");

    /*
     * Fields appended in protocol 0.2 exist only when the bootloader
     * reports a new enough minor version and a structure large enough
     * to hold them. Older bootloaders keep working, without them.
     */
    const bool boot_v02 =
        BootInfo->boot_protocol_minor >= 2 &&
        BootInfo->struct_size >= ORIXIN_BOOT_INFO_SIZE_V0_2;

    const bool debug_boot =
        boot_v02 && BootInfo->boot_mode == ORIXIN_BOOT_MODE_DEBUG;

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
        "Welcome to ORIXIN OS",
        40,
        40,
        3,
        ORIXIN_COLOR_WHITE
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

    if (boot_v02)
    {
        KLOG_INFO(BOOT, "%s %u.%u, boot protocol %u.%u, mode %s",
                  BootInfo->bootloader_name,
                  (unsigned)BootInfo->bootloader_major,
                  (unsigned)BootInfo->bootloader_minor,
                  (unsigned)BootInfo->boot_protocol_major,
                  (unsigned)BootInfo->boot_protocol_minor,
                  debug_boot ? "debug" : "normal");

        KLOG_INFO(BOOT, "firmware \"%s\", revision 0x%x, UEFI table 0x%x, "
                        "secure boot %s",
                  BootInfo->firmware_vendor,
                  (unsigned)BootInfo->firmware_revision,
                  (unsigned)BootInfo->efi_revision,
                  (BootInfo->flags & ORIXIN_BOOT_FLAG_SECURE_BOOT)
                      ? "on" : "off");

        KLOG_INFO(BOOT, "kernel image 0x%lx, %lu KiB, entry 0x%lx",
                  (unsigned long)BootInfo->kernel_phys_base,
                  (unsigned long)(BootInfo->kernel_phys_size / 1024U),
                  (unsigned long)BootInfo->kernel_entry);

        if (BootInfo->flags & ORIXIN_BOOT_FLAG_ACPI)
            KLOG_INFO(BOOT, "ACPI RSDP 0x%lx (%s)",
                      (unsigned long)BootInfo->acpi_rsdp,
                      (BootInfo->flags & ORIXIN_BOOT_FLAG_ACPI_XSDT)
                          ? "ACPI 2.0 or newer, XSDT" : "ACPI 1.0, RSDT");
        else
            KLOG_WARN(BOOT, "firmware did not provide an ACPI table");

        if (BootInfo->flags & ORIXIN_BOOT_FLAG_SMBIOS)
            KLOG_INFO(BOOT, "SMBIOS entry point 0x%lx",
                      (unsigned long)BootInfo->smbios_entry);

        if (BootInfo->flags & ORIXIN_BOOT_FLAG_RTC)
            KLOG_INFO(BOOT, "RTC at boot: %u-%u-%u %u:%u:%u",
                      (unsigned)BootInfo->boot_time_year,
                      (unsigned)BootInfo->boot_time_month,
                      (unsigned)BootInfo->boot_time_day,
                      (unsigned)BootInfo->boot_time_hour,
                      (unsigned)BootInfo->boot_time_minute,
                      (unsigned)BootInfo->boot_time_second);

        KLOG_INFO(BOOT, "entropy: %s",
                  (BootInfo->flags & ORIXIN_BOOT_FLAG_RNG)
                      ? "32 bytes from the firmware RNG"
                      : "not provided by the firmware");

        if (BootInfo->cmdline != 0)
            KLOG_INFO(BOOT, "command line: %s",
                      (const char *)(uintptr_t)BootInfo->cmdline);
    }
    else
    {
        KLOG_WARN(BOOT, "bootloader speaks protocol %u.%u: no extended "
                        "boot information",
                  (unsigned)BootInfo->boot_protocol_major,
                  (unsigned)BootInfo->boot_protocol_minor);
    }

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
    ORIXIN_MEMORY_MAP_INFO memory_map_info = {0};

    if (!orixin_memory_init(BootInfo, &memory_map_info))
        boot_error("Invalid or unavailable memory map");

    KLOG_INFO(MM, "memory map initialized: %lu descriptors, "
                  "%lu conventional regions, %lu MiB usable",
              (unsigned long)memory_map_info.descriptor_count,
              (unsigned long)memory_map_info.conventional_region_count,
              (unsigned long)(memory_map_info.conventional_bytes >> 20));

    ORIXIN_BUDDY_STATS buddy_stats;
    orixin_buddy_get_stats(&buddy_stats);

    KLOG_INFO(MM, "buddy allocator initialized: %lu pages managed, "
                  "%lu pages free",
              (unsigned long)buddy_stats.total_pages,
              (unsigned long)buddy_stats.free_pages);

    /* Record the imported memory map (view: "log show memory"). */
    orixin_test_dump_memory_map(BootInfo);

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
    printk("\nORIXIN OS\n");
    printk_color("Status: ", ORIXIN_COLOR_GREEN);
    printk("READY\n");
    printk("Kernel initialized successfully.\n");
    printk_color("System ready.\n", ORIXIN_COLOR_GREEN);
    printk_color("Type 'help' for commands or 'log list' to inspect "
                 "kernel logs.\n\n", ORIXIN_COLOR_GRAY);

    KLOG_INFO(BOOT, "ORIXIN OS: READY to launch");

    if (debug_boot)
    {
        /*
         * Debug boot: show everything the kernel recorded so far on the
         * screen and on COM1, and keep streaming new lines as they are
         * logged. The terminal below is the developer console.
         */
        printk_color("DEBUG MODE: developer terminal, verbose kernel log.\n",
                     ORIXIN_COLOR_YELLOW);
        orixin_log_show(ORIXIN_LOG_ALL, ORIXIN_LOG_SINK_BOTH,
                        ORIXIN_LOG_TRACE, 0);
        orixin_log_watch(ORIXIN_LOG_ALL, ORIXIN_LOG_SINK_BOTH);
        printk("\n");
    }
    else if (boot_v02)
    {
        /*
         * Normal boot is meant to start the graphical shell. It does not
         * exist yet, so the developer terminal is used until it does.
         */
        printk_color("The ORIXIN OS desktop is not installed yet; "
                     "starting the terminal.\n", ORIXIN_COLOR_GRAY);
    }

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
        orixin_log_flush();
        shell_service();
        console_service();
    }
}
