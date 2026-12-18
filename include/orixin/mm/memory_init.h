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

#ifndef ORIXIN_MM_MEMORY_INIT_H
#define ORIXIN_MM_MEMORY_INIT_H

#include <stdbool.h>

#include <orixin/boot/boot_info.h>
#include <orixin/mm/memory_map.h>

/*
 * Initializes kernel memory management.
 *
 * Validates the final UEFI memory map, resets the buddy allocator and
 * registers every EfiConventionalMemory region with it. All other
 * firmware memory types stay reserved. The memory-map buffer remains
 * owned by the bootloader and is neither copied nor modified.
 *
 * @param boot_info Boot information with the memory-map address, size
 *                  and descriptor stride.
 * @param info      Optional destination for import statistics.
 * @return true if the map was valid and contained descriptors;
 *         false otherwise.
 */
bool orixin_memory_init(
    const ORIXIN_BOOT_INFO *boot_info,
    ORIXIN_MEMORY_MAP_INFO *info
);

#endif
