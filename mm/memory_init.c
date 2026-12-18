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

/*
 * Memory-management initialization.
 *
 * Entry point that brings up physical memory management: it validates
 * the firmware memory map and feeds usable regions to the buddy
 * allocator in mm/pmm/.
 */

#include <stdbool.h>
#include <stdint.h>

#include <orixin/boot/boot_info.h>
#include <orixin/mm/memory_init.h>
#include <orixin/mm/memory_map.h>
#include <orixin/mm/pmm/buddy.h>

/* The UEFI memory descriptor must retain its expected ABI layout. */
_Static_assert(
    sizeof(ORIXIN_EFI_MEMORY_DESCRIPTOR) == 40,
    "UEFI memory descriptor layout must remain 40 bytes"
);

bool orixin_memory_init(
    const ORIXIN_BOOT_INFO *boot_info,
    ORIXIN_MEMORY_MAP_INFO *info
)
{
    /* Validate the memory-map buffer and descriptor metadata. */
    if (boot_info == NULL ||
        boot_info->memory_map == 0 ||
        boot_info->memory_map_size == 0 ||
        boot_info->memory_descriptor_size <
            ORIXIN_EFI_MEMORY_DESCRIPTOR_MIN_SIZE ||
        boot_info->memory_descriptor_size > boot_info->memory_map_size ||
        boot_info->memory_map > UINTPTR_MAX - boot_info->memory_map_size ||
        (boot_info->memory_map_size % boot_info->memory_descriptor_size) != 0)
    {
        return false;
    }

    /* Start from a clean allocator before importing regions. */
    orixin_buddy_reset();

    ORIXIN_MEMORY_MAP_INFO local_info = {0};

    const uint8_t *map =
        (const uint8_t *)(uintptr_t)boot_info->memory_map;

    const uint64_t stride = boot_info->memory_descriptor_size;
    const uint64_t count = boot_info->memory_map_size / stride;

    /* Walk descriptors using the firmware-provided stride. */
    for (uint64_t index = 0; index < count; ++index)
    {
        const ORIXIN_EFI_MEMORY_DESCRIPTOR *descriptor =
            (const ORIXIN_EFI_MEMORY_DESCRIPTOR *)(const void *)
                (map + (index * stride));

        ++local_info.descriptor_count;

        /* Only conventional RAM is handed to the allocator. */
        if (descriptor->type != ORIXIN_EFI_CONVENTIONAL_MEMORY ||
            descriptor->number_of_pages == 0)
        {
            continue;
        }

        /* Reject page-count multiplication overflow. */
        if (descriptor->number_of_pages > UINT64_MAX / ORIXIN_PAGE_SIZE)
            continue;

        const uint64_t region_size =
            descriptor->number_of_pages * ORIXIN_PAGE_SIZE;

        /* Reject regions whose end address would overflow. */
        if (region_size > UINT64_MAX - descriptor->physical_start)
            continue;

        orixin_buddy_add_region(descriptor->physical_start, region_size);

        ++local_info.conventional_region_count;
        local_info.conventional_bytes += region_size;
    }

    if (info != NULL)
        *info = local_info;

    return local_info.descriptor_count != 0;
}
