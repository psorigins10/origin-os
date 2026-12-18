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

#ifndef ORIXIN_MM_MEMORY_MAP_H
#define ORIXIN_MM_MEMORY_MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <orixin/boot/boot_info.h>
#include <orixin/mm/types.h>

/*
 * UEFI conventional memory type.
 *
 * Only EfiConventionalMemory regions are eligible for inclusion in the
 * physical page allocator's free-page pool. Other firmware memory
 * types remain reserved.
 */
#define ORIXIN_EFI_CONVENTIONAL_MEMORY 7U

/*
 * Standard UEFI memory descriptor.
 *
 * The defined fields occupy 40 bytes. Firmware may provide a larger
 * descriptor stride, so memory-map iteration must use the descriptor
 * size supplied through ORIXIN_BOOT_INFO rather than sizeof this type.
 */
typedef struct {
    uint32_t type;
    uint32_t padding;
    uint64_t physical_start;
    uint64_t virtual_start;
    uint64_t number_of_pages;
    uint64_t attribute;
} ORIXIN_EFI_MEMORY_DESCRIPTOR;

/* Minimum supported size of a UEFI memory descriptor. */
#define ORIXIN_EFI_MEMORY_DESCRIPTOR_MIN_SIZE \
    ((uint64_t)sizeof(ORIXIN_EFI_MEMORY_DESCRIPTOR))

/*
 * Summary information collected while importing the memory map.
 * See orixin_memory_init() in <orixin/mm/memory_init.h>.
 */
typedef struct {
    uint64_t descriptor_count;
    uint64_t conventional_region_count;
    uint64_t conventional_bytes;
} ORIXIN_MEMORY_MAP_INFO;

#endif