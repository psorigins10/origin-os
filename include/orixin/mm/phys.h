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

#ifndef ORIXIN_MM_PHYS_H
#define ORIXIN_MM_PHYS_H

#include <stdbool.h>
#include <stdint.h>

#include <orixin/mm/types.h>

/*
 * Initial physical allocator address limits.
 *
 * The 4 GiB upper limit is an intentional bootstrap restriction,
 * not a limitation of the x86-64 architecture. A future implementation
 * may replace the fixed bitmap with metadata sized from the firmware
 * memory map.
 */
#define ORIXIN_PHYS_MAX_ADDRESS (4ULL * 1024ULL * 1024ULL * 1024ULL)
#define ORIXIN_PHYS_MIN_ADDRESS (1ULL * 1024ULL * 1024ULL)

/*
 * Physical page allocator statistics.
 *
 * All counters represent quantities of 4 KiB physical pages.
 */
typedef struct {
    uint64_t total_usable_pages;
    uint64_t free_pages;
    uint64_t allocated_pages;
} ORIXIN_PHYS_STATS;

/*
 * Resets the early physical allocator.
 *
 * All physical frames are marked unavailable until usable regions
 * are explicitly registered.
 */
void orixin_phys_reset(void);

/*
 * Adds a page-aligned conventional memory region to the allocator.
 *
 * @param base   Physical starting address of the region.
 * @param length Size of the region in bytes.
 */
void orixin_phys_add_usable_region(
    orixin_phys_addr_t base,
    uint64_t length
);

/*
 * Allocates one 4 KiB physical page.
 *
 * @return Physical address of the allocated page, or zero on failure.
 */
orixin_phys_addr_t orixin_phys_alloc_page(void);

/*
 * Releases a previously allocated physical page.
 *
 * @param address Physical address of the page to release.
 * @return true if the page was successfully released; false otherwise.
 */
bool orixin_phys_free_page(orixin_phys_addr_t address);

/*
 * Copies physical allocator statistics into caller-provided storage.
 *
 * @param stats Destination for the allocator counters.
 */
void orixin_phys_get_stats(ORIXIN_PHYS_STATS *stats);

#endif