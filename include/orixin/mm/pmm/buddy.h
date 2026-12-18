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

#ifndef ORIXIN_MM_PMM_BUDDY_H
#define ORIXIN_MM_PMM_BUDDY_H

#include <stdbool.h>
#include <stdint.h>

#include <orixin/mm/types.h>

/*
 * Physical memory manager: buddy allocator.
 *
 * The allocator manages 4 KiB frames in power-of-two blocks. A block of
 * order N spans 2^N contiguous frames and is aligned to its own size.
 *
 * Address limits are intentional bootstrap restrictions, not limits of
 * x86-64. A future implementation may size its metadata from the
 * firmware memory map instead of using fixed tables.
 */
#define ORIXIN_PMM_MAX_ADDRESS (4ULL * 1024ULL * 1024ULL * 1024ULL)
#define ORIXIN_PMM_MIN_ADDRESS (1ULL * 1024ULL * 1024ULL)

/* Largest block order: 2^10 frames = 4 MiB. */
#define ORIXIN_BUDDY_MAX_ORDER 10U
#define ORIXIN_BUDDY_ORDER_COUNT (ORIXIN_BUDDY_MAX_ORDER + 1U)

/*
 * Buddy allocator statistics.
 *
 * Page counters are in units of 4 KiB frames. free_blocks[n] is the
 * number of free blocks of order n.
 */
typedef struct {
    uint64_t total_pages;
    uint64_t free_pages;
    uint64_t free_blocks[ORIXIN_BUDDY_ORDER_COUNT];
} ORIXIN_BUDDY_STATS;

/*
 * Resets the buddy allocator.
 *
 * Every frame becomes unavailable until usable regions are registered.
 */
void orixin_buddy_reset(void);

/*
 * Registers a physical region as free memory.
 *
 * Only whole pages inside the region are used. Memory below
 * ORIXIN_PMM_MIN_ADDRESS or at or above ORIXIN_PMM_MAX_ADDRESS is
 * ignored. Frames that were already registered are not counted twice.
 * The region is split into the largest naturally aligned blocks that fit.
 *
 * @param base   Physical starting address of the region.
 * @param length Size of the region in bytes.
 */
void orixin_buddy_add_region(
    orixin_phys_addr_t base,
    uint64_t length
);

/*
 * Copies allocator statistics into caller-provided storage.
 * A NULL pointer is ignored.
 */
void orixin_buddy_get_stats(ORIXIN_BUDDY_STATS *stats);

#endif
