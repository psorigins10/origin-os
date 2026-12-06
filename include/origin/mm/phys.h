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

#ifndef ORIGIN_MM_PHYS_H
#define ORIGIN_MM_PHYS_H

#include <stdbool.h>
#include <stdint.h>

#include <origin/mm/types.h>

/*
 * Initial physical allocator address limits.
 *
 * The 4 GiB upper limit is an intentional bootstrap restriction,
 * not a limitation of the x86-64 architecture. A future implementation
 * may replace the fixed bitmap with metadata sized from the firmware
 * memory map.
 */
#define ORIGIN_PHYS_MAX_ADDRESS (4ULL * 1024ULL * 1024ULL * 1024ULL)
#define ORIGIN_PHYS_MIN_ADDRESS (1ULL * 1024ULL * 1024ULL)

/*
 * Physical page allocator statistics.
 *
 * All counters represent quantities of 4 KiB physical pages.
 */
typedef struct {
    uint64_t total_usable_pages;
    uint64_t free_pages;
    uint64_t allocated_pages;
} ORIGIN_PHYS_STATS;

/*
 * Resets the early physical allocator.
 *
 * All physical frames are marked unavailable until usable regions
 * are explicitly registered.
 */
void origin_phys_reset(void);

/*
 * Adds a page-aligned conventional memory region to the allocator.
 *
 * @param base   Physical starting address of the region.
 * @param length Size of the region in bytes.
 */
void origin_phys_add_usable_region(
    origin_phys_addr_t base,
    uint64_t length
);

/*
 * Allocates one 4 KiB physical page.
 *
 * @return Physical address of the allocated page, or zero on failure.
 */
origin_phys_addr_t origin_phys_alloc_page(void);

/*
 * Releases a previously allocated physical page.
 *
 * @param address Physical address of the page to release.
 * @return true if the page was successfully released; false otherwise.
 */
bool origin_phys_free_page(origin_phys_addr_t address);

/*
 * Copies physical allocator statistics into caller-provided storage.
 *
 * @param stats Destination for the allocator counters.
 */
void origin_phys_get_stats(ORIGIN_PHYS_STATS *stats);

#endif