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

/* Specify the kernel entry symbol. */
ENTRY(kernel_entry)

SECTIONS
{
    /*
     * Set the initial kernel load address.
     * The kernel image begins at physical/virtual address 1 MiB.
     */
    . = 0x100000;

    /*
     * Executable code.
     * Collect all matching text input sections.
     */
    .text ALIGN(0x1000) :
    {
        *(.text*)
    }

    /*
     * Read-only data.
     * Contains constants and other immutable program data.
     */
    .rodata ALIGN(0x1000) :
    {
        *(.rodata*)
    }

    /*
     * Initialized writable data.
     * Contains global and static objects with initial values.
     */
    .data ALIGN(0x1000) :
    {
        *(.data*)
    }

    /*
     * Zero-initialized data.
     * Includes common symbols and uninitialized global/static objects.
     */
    .bss ALIGN(0x1000) :
    {
        *(COMMON)
        *(.bss*)
    }

    /*
     * Discard metadata sections not required by the early kernel image.
     */
    /DISCARD/ :
    {
        *(.eh_frame*)
        *(.note*)
        *(.comment*)
    }
}