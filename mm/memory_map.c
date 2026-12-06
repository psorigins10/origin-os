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
#include <stdint.h>

#include <origin/boot/boot_info.h>
#include <origin/mm/memory_map.h>
#include <origin/mm/phys.h>

/* The UEFI memory descriptor must retain its expected ABI layout. */
_Static_assert(
    sizeof(ORIGIN_EFI_MEMORY_DESCRIPTOR) == 40,
    "UEFI memory descriptor layout must remain 40 bytes"
);

/**
 * Import the final UEFI memory map into the physical memory allocator.
 *
 * The descriptor stride supplied by the bootloader is used when
 * iterating through the memory map. Only conventional memory regions
 * are exposed to the bootstrap physical allocator.
 *
 * Invalid map metadata or buffer boundaries cause initialization
 * to fail.
 *
 * @param boot_info Boot information containing the final memory map.
 * @param info      Optional structure receiving import statistics.
 *
 * @return true if at least one memory descriptor was processed.
 * @return false if the memory map is invalid or contains no descriptors.
 */
bool origin_memory_map_init(
    const ORIGIN_BOOT_INFO *boot_info,
    ORIGIN_MEMORY_MAP_INFO *info
)
{
    /* Validate the memory-map buffer and descriptor metadata. */
    if (boot_info == NULL ||
        boot_info->memory_map == 0 ||
        boot_info->memory_map_size == 0 ||
        boot_info->memory_descriptor_size <
            ORIGIN_EFI_MEMORY_DESCRIPTOR_MIN_SIZE ||
        boot_info->memory_descriptor_size > boot_info->memory_map_size ||
        boot_info->memory_map > UINTPTR_MAX - boot_info->memory_map_size ||
        (boot_info->memory_map_size % boot_info->memory_descriptor_size) != 0)
    {
        return false;
    }

    /* Reset the allocator before importing the available regions. */
    origin_phys_reset();

    ORIGIN_MEMORY_MAP_INFO local_info = {0};

    const uint8_t *map =
        (const uint8_t *)(uintptr_t)boot_info->memory_map;

    const uint64_t stride = boot_info->memory_descriptor_size;
    const uint64_t count = boot_info->memory_map_size / stride;

    /* Process descriptors using the firmware-provided descriptor stride. */
    for (uint64_t index = 0; index < count; ++index)
    {
        const ORIGIN_EFI_MEMORY_DESCRIPTOR *descriptor =
            (const ORIGIN_EFI_MEMORY_DESCRIPTOR *)(const void *)
                (map + (index * stride));

        ++local_info.descriptor_count;

        /* Ignore firmware and loader regions that are not conventional RAM. */
        if (descriptor->type != ORIGIN_EFI_CONVENTIONAL_MEMORY ||
            descriptor->number_of_pages == 0)
        {
            continue;
        }

        /* Reject page-count multiplication overflow. */
        if (descriptor->number_of_pages >
            UINT64_MAX / ORIGIN_PAGE_SIZE)
        {
            continue;
        }

        const uint64_t region_size =
            descriptor->number_of_pages * ORIGIN_PAGE_SIZE;

        /* Reject physical regions whose end address would overflow. */
        if (region_size > UINT64_MAX - descriptor->physical_start)
            continue;

        /* Register the validated conventional memory region. */
        origin_phys_add_usable_region(
            descriptor->physical_start,
            region_size
        );

        ++local_info.conventional_region_count;
        local_info.conventional_bytes += region_size;
    }

    /* Return import statistics when the caller requests them. */
    if (info != NULL)
        *info = local_info;

    return local_info.descriptor_count != 0;
}