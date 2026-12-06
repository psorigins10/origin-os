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

#ifndef ORIGIN_BOOT_INFO_H
#define ORIGIN_BOOT_INFO_H

#include <stdint.h>

/* Boot information structure identification value. */
#define ORIGIN_BOOT_MAGIC 0x4F524947494E424FULL

/* Boot information protocol version. */
#define ORIGIN_BOOT_PROTOCOL_MAJOR 0
#define ORIGIN_BOOT_PROTOCOL_MINOR 1

/* ORIGIN OS bootloader version. */
#define ORIGIN_BOOTLOADER_MAJOR 0
#define ORIGIN_BOOTLOADER_MINOR 1

/* Define NULL when it is not already provided by the environment. */
#ifndef NULL
#define NULL ((void *)0)
#endif

/*
 * Boot information passed from the bootloader to the kernel.
 *
 * Contains protocol metadata, memory map information, framebuffer
 * details, firmware configuration, and optional boot parameters.
 *
 * Address fields are represented as 64-bit values so the structure
 * has a consistent layout across the bootloader/kernel boundary.
 */
typedef struct {
    /* Protocol and bootloader metadata. */
    uint64_t magic;

    uint16_t boot_protocol_major;
    uint16_t boot_protocol_minor;

    uint16_t bootloader_major;
    uint16_t bootloader_minor;

    /* UEFI memory map information. */
    uint64_t memory_map;
    uint64_t memory_map_size;
    uint64_t memory_descriptor_size;

    /* Framebuffer information provided by the firmware. */
    uint64_t fb_base;
    uint64_t fb_size;
    uint32_t fb_width;
    uint32_t fb_height;
    uint32_t fb_pixels_per_scanline;
    uint32_t fb_pixel_format;   /* 0 = RGB, 1 = BGR. */

    /* Firmware-provided ACPI Root System Description Pointer. */
    uint64_t acpi_rsdp;

    /* Optional boot command-line information. */
    uint64_t cmdline;
    uint64_t cmdline_size;
} ORIGIN_BOOT_INFO;

#endif