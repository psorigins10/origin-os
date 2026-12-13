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
#include <stddef.h>

/* Boot information structure identification value. */
#define ORIGIN_BOOT_MAGIC 0x4F524947494E424FULL

/*
 * Boot information protocol version.
 *
 * The major number changes when an existing field changes meaning or
 * position. The minor number changes when fields are appended. A kernel
 * must accept any minor version of its own major version and read an
 * appended field only when boot_protocol_minor and struct_size show
 * that the field is present.
 *
 * 0.1  magic, versions, memory map, framebuffer, ACPI, command line.
 * 0.2  struct_size, flags, boot mode, firmware and kernel-image details,
 *      framebuffer masks, SMBIOS, EFI tables, RTC time, entropy.
 */
#define ORIGIN_BOOT_PROTOCOL_MAJOR 0
#define ORIGIN_BOOT_PROTOCOL_MINOR 2

/* ORIGIN OS bootloader version. */
#define ORIGIN_BOOTLOADER_MAJOR 0
#define ORIGIN_BOOTLOADER_MINOR 2

/* Define NULL when it is not already provided by the environment. */
#ifndef NULL
#define NULL ((void *)0)
#endif

/*
 * Boot mode selected in the boot menu.
 *
 * NORMAL starts the regular ORIGIN OS user interface.
 * DEBUG starts the developer terminal with verbose kernel logging.
 */
#define ORIGIN_BOOT_MODE_NORMAL 0u
#define ORIGIN_BOOT_MODE_DEBUG  1u

/*
 * Bits of ORIGIN_BOOT_INFO.flags.
 *
 * A set bit means the matching information is valid. A clear bit means
 * the firmware did not provide it and the kernel must not rely on it.
 */
#define ORIGIN_BOOT_FLAG_UEFI          (1u << 0) /* booted through UEFI.      */
#define ORIGIN_BOOT_FLAG_FRAMEBUFFER   (1u << 1) /* fb_* fields are valid.    */
#define ORIGIN_BOOT_FLAG_ACPI          (1u << 2) /* acpi_rsdp is valid.       */
#define ORIGIN_BOOT_FLAG_ACPI_XSDT     (1u << 3) /* RSDP is ACPI 2.0 or newer.*/
#define ORIGIN_BOOT_FLAG_SMBIOS        (1u << 4) /* smbios_entry is valid.    */
#define ORIGIN_BOOT_FLAG_SECURE_BOOT   (1u << 5) /* Secure Boot was enabled.  */
#define ORIGIN_BOOT_FLAG_RNG           (1u << 6) /* rng_seed came from the
                                                    firmware RNG protocol.   */
#define ORIGIN_BOOT_FLAG_RTC           (1u << 7) /* boot_time_* are valid.    */
#define ORIGIN_BOOT_FLAG_RUNTIME       (1u << 8) /* efi_runtime_services and
                                                    efi_system_table valid.  */
#define ORIGIN_BOOT_FLAG_DEBUG         (1u << 9) /* debug boot mode.          */

/* Size of the fixed text fields. */
#define ORIGIN_BOOT_NAME_SIZE      32
#define ORIGIN_BOOT_VENDOR_SIZE    64
#define ORIGIN_BOOT_RNG_SEED_SIZE  32

/*
 * Boot information passed from the bootloader to the kernel.
 *
 * Address fields are 64-bit values so the layout is identical on both
 * sides of the bootloader/kernel boundary. Every field is naturally
 * aligned and the explicit padding below keeps it that way.
 *
 * Fields up to and including cmdline_size form the 0.1 layout and never
 * move. Everything after them was appended in 0.2.
 */
typedef struct {

    /* ---- Protocol 0.1 -------------------------------------------- */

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
    uint32_t fb_pixel_format;   /* 0 = RGB, 1 = BGR, 2 = bit mask. */

    /* Firmware-provided ACPI Root System Description Pointer. */
    uint64_t acpi_rsdp;

    /* Boot command line: NUL-terminated ASCII, size includes the NUL. */
    uint64_t cmdline;
    uint64_t cmdline_size;

    /* ---- Protocol 0.2 -------------------------------------------- */

    /* Size of this structure as built by the bootloader. */
    uint32_t struct_size;

    /* ORIGIN_BOOT_FLAG_* bits. */
    uint32_t flags;

    /* ORIGIN_BOOT_MODE_*. */
    uint32_t boot_mode;

    /* EFI_MEMORY_DESCRIPTOR version reported with the memory map. */
    uint32_t memory_descriptor_version;

    /* Channel bit masks for fb_pixel_format 2. Zero for other formats. */
    uint32_t fb_red_mask;
    uint32_t fb_green_mask;
    uint32_t fb_blue_mask;
    uint32_t fb_reserved_mask;

    /*
     * Kernel image as loaded in physical memory. kernel_entry is the
     * address the bootloader jumped to.
     */
    uint64_t kernel_phys_base;
    uint64_t kernel_phys_size;
    uint64_t kernel_entry;

    /*
     * The UEFI system table and runtime services, as physical addresses.
     * Runtime services stay usable after ExitBootServices (time, reset,
     * variables) once the kernel has a mapping for them.
     */
    uint64_t efi_system_table;
    uint64_t efi_runtime_services;

    /* Firmware configuration tables, for anything not extracted below. */
    uint64_t efi_config_tables;         /* EFI_CONFIGURATION_TABLE array. */
    uint64_t efi_config_table_count;

    /* SMBIOS 3.x entry point if present, otherwise the 2.x one. */
    uint64_t smbios_entry;

    uint32_t efi_revision;              /* EFI system table revision.    */
    uint32_t firmware_revision;         /* Vendor firmware revision.     */

    /* Wall-clock time read from the RTC when the bootloader started. */
    uint16_t boot_time_year;
    uint8_t  boot_time_month;
    uint8_t  boot_time_day;
    uint8_t  boot_time_hour;
    uint8_t  boot_time_minute;
    uint8_t  boot_time_second;
    uint8_t  reserved0;

    /* Entropy for address randomization or hash seeds. */
    uint8_t  rng_seed[ORIGIN_BOOT_RNG_SEED_SIZE];

    /* NUL-terminated ASCII names. */
    char     bootloader_name[ORIGIN_BOOT_NAME_SIZE];
    char     firmware_vendor[ORIGIN_BOOT_VENDOR_SIZE];

} ORIGIN_BOOT_INFO;

/*
 * Offsets of the end of each protocol revision. A kernel compares
 * struct_size against these before reading appended fields.
 */
#define ORIGIN_BOOT_INFO_SIZE_V0_1  (offsetof(ORIGIN_BOOT_INFO, struct_size))
#define ORIGIN_BOOT_INFO_SIZE_V0_2  (sizeof(ORIGIN_BOOT_INFO))

/*
 * Layout guards. The bootloader (MinGW) and the kernel (ELF) are built
 * by different compilers, so any drift in this structure must fail the
 * build and not show up as a wrong value at run time.
 */
_Static_assert(offsetof(ORIGIN_BOOT_INFO, memory_map) == 16,
               "boot info: memory_map moved");
_Static_assert(offsetof(ORIGIN_BOOT_INFO, fb_base) == 40,
               "boot info: fb_base moved");
_Static_assert(offsetof(ORIGIN_BOOT_INFO, acpi_rsdp) == 72,
               "boot info: acpi_rsdp moved");
_Static_assert(offsetof(ORIGIN_BOOT_INFO, cmdline_size) == 88,
               "boot info: cmdline_size moved");
_Static_assert(offsetof(ORIGIN_BOOT_INFO, struct_size) == 96,
               "boot info: 0.2 extension must start at offset 96");
_Static_assert(offsetof(ORIGIN_BOOT_INFO, kernel_phys_base) % 8 == 0,
               "boot info: 64-bit field misaligned");
_Static_assert(offsetof(ORIGIN_BOOT_INFO, rng_seed) % 8 == 0,
               "boot info: rng_seed misaligned");
_Static_assert(sizeof(ORIGIN_BOOT_INFO) % 8 == 0,
               "boot info: size must be a multiple of 8");

#endif
