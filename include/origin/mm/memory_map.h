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

#ifndef ORIGIN_MM_MEMORY_MAP_H
#define ORIGIN_MM_MEMORY_MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <origin/boot/boot_info.h>
#include <origin/mm/types.h>

/*
 * UEFI conventional memory type.
 *
 * Only EfiConventionalMemory regions are eligible for inclusion in the
 * initial physical page allocator's free-page pool. Other firmware memory
 * types remain reserved.
 */
#define ORIGIN_EFI_CONVENTIONAL_MEMORY 7U

/*
 * Standard UEFI memory descriptor.
 *
 * The defined fields occupy 40 bytes. Firmware may provide a larger
 * descriptor stride, so memory-map iteration must use the descriptor
 * size supplied through ORIGIN_BOOT_INFO rather than sizeof this type.
 */
typedef struct {
    uint32_t type;
    uint32_t padding;
    uint64_t physical_start;
    uint64_t virtual_start;
    uint64_t number_of_pages;
    uint64_t attribute;
} ORIGIN_EFI_MEMORY_DESCRIPTOR;

/* Minimum supported size of a UEFI memory descriptor. */
#define ORIGIN_EFI_MEMORY_DESCRIPTOR_MIN_SIZE \
    ((uint64_t)sizeof(ORIGIN_EFI_MEMORY_DESCRIPTOR))

/*
 * Summary information collected while validating the memory map.
 */
typedef struct {
    uint64_t descriptor_count;
    uint64_t conventional_region_count;
    uint64_t conventional_bytes;
} ORIGIN_MEMORY_MAP_INFO;

/*
 * Validates and imports the final UEFI memory map.
 *
 * The memory-map buffer remains owned by the bootloader and is not
 * copied, modified, or released by this function.
 *
 * @param boot_info Boot information containing the memory-map address,
 *                  buffer size, and descriptor stride.
 * @param info      Optional destination for memory-map summary information.
 * @return true if the memory map is valid and successfully initialized;
 *         false otherwise.
 */
bool origin_memory_map_init(
    const ORIGIN_BOOT_INFO *boot_info,
    ORIGIN_MEMORY_MAP_INFO *info
);

#endif