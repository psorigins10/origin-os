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

/*
 * Kernel memory-map diagnostic utility.
 *
 * Displays the UEFI memory descriptors supplied through ORIGIN_BOOT_INFO.
 * Output is produced through the MM log channel, so it is selected at
 * build time by the CMake log preset instead of by editing the code:
 *
 *   INFO  - header and per-type totals
 *   DEBUG - one line per descriptor (type, range, pages, size, attributes)
 *
 * With the channel or level disabled the whole function compiles away.
 */

#include <stdint.h>
#include <stddef.h>
#include <limits.h>

#include <origin/boot/boot_info.h>
#include <origin/lib/format.h>
#include <origin/log/log.h>
#include <origin/mm/memory_map.h>
#include <origin/tests/memory/memory_map_dump.h>

#if ORIGIN_LOG_ENABLED(MM, ORIGIN_LOG_INFO)

#define MM_TYPE_COUNT 16U

/*
 * Translate a UEFI memory type identifier into its descriptive name.
 * Unknown or unsupported identifiers receive a generic fallback name.
 */
static const char *memory_type_name(uint32_t type)
{
    static const char *const names[MM_TYPE_COUNT - 1U] = {
        "EfiReservedMemoryType",
        "EfiLoaderCode",
        "EfiLoaderData",
        "EfiBootServicesCode",
        "EfiBootServicesData",
        "EfiRuntimeServicesCode",
        "EfiRuntimeServicesData",
        "EfiConventionalMemory",
        "EfiUnusableMemory",
        "EfiACPIReclaimMemory",
        "EfiACPIMemoryNVS",
        "EfiMemoryMappedIO",
        "EfiMemoryMappedIOPortSpace",
        "EfiPalCode",
        "EfiPersistentMemory",
    };

    return type < MM_TYPE_COUNT - 1U ? names[type] : "UnknownMemoryType";
}

/* Format a byte count as "N GiB", "N MiB" or "N KiB". */
static void format_size(char *buffer, size_t capacity, uint64_t bytes)
{
    if (bytes >= (1ULL << 30))
        origin_snprintf(buffer, capacity, "%lu GiB",
                        (unsigned long)(bytes >> 30));
    else if (bytes >= (1ULL << 20))
        origin_snprintf(buffer, capacity, "%lu MiB",
                        (unsigned long)(bytes >> 20));
    else
        origin_snprintf(buffer, capacity, "%lu KiB",
                        (unsigned long)(bytes >> 10));
}

#endif /* ORIGIN_LOG_ENABLED(MM, ORIGIN_LOG_INFO) */

/*
 * Dump the UEFI memory map provided by the bootloader.
 *
 * Descriptor traversal uses the firmware-provided descriptor stride
 * rather than assuming that descriptors are tightly packed according
 * to sizeof(ORIGIN_EFI_MEMORY_DESCRIPTOR).
 *
 * Invalid map metadata is rejected before descriptor traversal.
 */
void origin_test_dump_memory_map(const ORIGIN_BOOT_INFO *boot_info)
{
#if ORIGIN_LOG_ENABLED(MM, ORIGIN_LOG_INFO)
    if (boot_info == NULL)
    {
        KLOG_ERROR(MM, "memory map dump: boot info is NULL");
        return;
    }

    if (boot_info->memory_map == 0 ||
        boot_info->memory_map_size == 0 ||
        boot_info->memory_descriptor_size <
            ORIGIN_EFI_MEMORY_DESCRIPTOR_MIN_SIZE ||
        boot_info->memory_descriptor_size >
            boot_info->memory_map_size ||
        boot_info->memory_map >
            UINTPTR_MAX - boot_info->memory_map_size ||
        boot_info->memory_map_size %
            boot_info->memory_descriptor_size != 0)
    {
        KLOG_ERROR(MM, "memory map dump: invalid memory map");
        return;
    }

    const uint8_t *map =
        (const uint8_t *)(uintptr_t)boot_info->memory_map;

    const uint64_t stride = boot_info->memory_descriptor_size;
    const uint64_t count = boot_info->memory_map_size / stride;

    uint64_t total_pages = 0;
    uint64_t total_bytes = 0;
    uint64_t type_pages[MM_TYPE_COUNT] = {0};
    uint64_t type_regions[MM_TYPE_COUNT] = {0};
    char size_text[24];

    KLOG_INFO(MM, "---- UEFI memory map: %lu descriptors, "
                  "%lu bytes, stride %lu ----",
              (unsigned long)count,
              (unsigned long)boot_info->memory_map_size,
              (unsigned long)stride);

    for (uint64_t i = 0; i < count; ++i)
    {
        const ORIGIN_EFI_MEMORY_DESCRIPTOR *desc =
            (const ORIGIN_EFI_MEMORY_DESCRIPTOR *)(const void *)
                (map + i * stride);

        /* Reject descriptors whose page count cannot be converted to bytes. */
        if (desc->number_of_pages > UINT64_MAX / ORIGIN_PAGE_SIZE)
        {
            KLOG_WARN(MM, "descriptor #%lu has an invalid page count; "
                          "skipped", (unsigned long)i);
            continue;
        }

        uint64_t size = desc->number_of_pages * ORIGIN_PAGE_SIZE;
        uint32_t bucket =
            desc->type < MM_TYPE_COUNT ? desc->type : MM_TYPE_COUNT - 1U;

        format_size(size_text, sizeof(size_text), size);

        KLOG_DEBUG(MM, "#%-3lu %-26s phys=0x%012lx pages=%-7lu %-8s "
                       "attr=0x%lx",
                   (unsigned long)i, memory_type_name(desc->type),
                   (unsigned long)desc->physical_start,
                   (unsigned long)desc->number_of_pages, size_text,
                   (unsigned long)desc->attribute);

        /*
         * Prevent aggregate statistics from wrapping around when
         * processing unusually large or malformed memory maps.
         */
        if (UINT64_MAX - total_pages >= desc->number_of_pages &&
            UINT64_MAX - total_bytes >= size)
        {
            total_pages += desc->number_of_pages;
            total_bytes += size;
            type_pages[bucket] += desc->number_of_pages;
            type_regions[bucket] += 1U;
        }
    }

    for (uint32_t type = 0; type < MM_TYPE_COUNT; ++type)
    {
        if (type_regions[type] == 0)
            continue;

        format_size(size_text, sizeof(size_text),
                    type_pages[type] * ORIGIN_PAGE_SIZE);

        KLOG_INFO(MM, "  %-26s %4lu region(s) %9lu pages  %s",
                  memory_type_name(type),
                  (unsigned long)type_regions[type],
                  (unsigned long)type_pages[type], size_text);
    }

    format_size(size_text, sizeof(size_text), total_bytes);

    KLOG_INFO(MM, "---- total described: %lu pages (%s) ----",
              (unsigned long)total_pages, size_text);
#else
    (void)boot_info;
#endif
}
