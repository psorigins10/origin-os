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
 * Initial physical page-frame allocator.
 *
 * This bootstrap allocator manages 4 KiB physical frames below 4 GiB
 * using separate bitmaps for usable and allocated frames.
 *
 * It does not create virtual mappings, zero allocated pages, or provide
 * SMP synchronization. Callers must establish an appropriate virtual
 * mapping before accessing an allocated physical address.
 */

#include <stddef.h>
#include <stdint.h>

#include <orixin/mm/page.h>
#include <orixin/mm/phys.h>

/*
 * Number of physical frames addressable by the allocator and the
 * corresponding bitmap storage requirement.
 */
#define ORIXIN_PHYS_FRAME_COUNT \
    (ORIXIN_PHYS_MAX_ADDRESS / ORIXIN_PAGE_SIZE)

#define ORIXIN_BITMAP_BYTES \
    ((ORIXIN_PHYS_FRAME_COUNT + 7ULL) / 8ULL)

/*
 * The usable bitmap identifies frames backed by conventional RAM.
 *
 * The allocated bitmap identifies frames unavailable for allocation.
 * Frames begin allocated so that unregistered physical memory remains
 * reserved by default.
 *
 * These arrays reside in the kernel image and are not part of the
 * conventional memory regions registered with the allocator.
 */
static uint8_t usable_bitmap[ORIXIN_BITMAP_BYTES];
static uint8_t allocated_bitmap[ORIXIN_BITMAP_BYTES];

/* Aggregate allocator statistics. */
static uint64_t total_usable_pages;
static uint64_t free_pages;
static uint64_t allocated_pages;

/*
 * Return whether the specified bitmap entry is set.
 *
 * Each bitmap byte tracks eight physical frames.
 */
static bool bitmap_test(const uint8_t *bitmap, uint64_t index)
{
    return (bitmap[index >> 3] &
            (uint8_t)(1U << (index & 7U))) != 0;
}

/* Mark the specified bitmap entry as set. */
static void bitmap_set(uint8_t *bitmap, uint64_t index)
{
    bitmap[index >> 3] |= (uint8_t)(1U << (index & 7U));
}

/* Clear the specified bitmap entry. */
static void bitmap_clear(uint8_t *bitmap, uint64_t index)
{
    bitmap[index >> 3] &= (uint8_t)~(1U << (index & 7U));
}

/*
 * Reset allocator state.
 *
 * All frames are initially unavailable. Usable regions must be
 * registered separately before frames can be allocated.
 */
void orixin_phys_reset(void)
{
    for (uint64_t i = 0; i < ORIXIN_BITMAP_BYTES; ++i)
    {
        usable_bitmap[i] = 0;
        allocated_bitmap[i] = 0xFFU;
    }

    total_usable_pages = 0;
    free_pages = 0;
    allocated_pages = 0;
}

/*
 * Register a physical memory region as usable.
 *
 * Only complete pages contained within the supplied region are
 * registered. Frames below ORIXIN_PHYS_MIN_ADDRESS remain reserved.
 *
 * Previously registered frames are not counted twice.
 */
void orixin_phys_add_usable_region(
    orixin_phys_addr_t base,
    uint64_t length
)
{
    if (length == 0 || base >= ORIXIN_PHYS_MAX_ADDRESS)
        return;

    /* Reject arithmetic overflow before calculating the region end. */
    if (length > UINT64_MAX - base)
        return;

    if (base > UINT64_MAX - ORIXIN_PAGE_MASK)
        return;

    orixin_phys_addr_t start = orixin_page_align_up(base);
    orixin_phys_addr_t end = orixin_page_align_down(base + length);

    /* Preserve low memory for firmware and legacy platform structures. */
    if (start < ORIXIN_PHYS_MIN_ADDRESS)
        start = ORIXIN_PHYS_MIN_ADDRESS;

    if (end > ORIXIN_PHYS_MAX_ADDRESS)
        end = ORIXIN_PHYS_MAX_ADDRESS;

    if (start >= end)
        return;

    for (orixin_phys_addr_t address = start;
         address < end;
         address += ORIXIN_PAGE_SIZE)
    {
        uint64_t frame = orixin_phys_to_pfn(address);

        /*
         * Register each frame only once. This also prevents overlapping
         * memory-map regions from inflating allocator statistics.
         */
        if (!bitmap_test(usable_bitmap, frame))
        {
            bitmap_set(usable_bitmap, frame);
            bitmap_clear(allocated_bitmap, frame);

            ++total_usable_pages;
            ++free_pages;
        }
    }
}

/*
 * Allocate one physical page frame.
 *
 * Returns the physical base address of the allocated frame, or
 * ORIXIN_PHYS_ADDR_INVALID when no frame is available.
 */
orixin_phys_addr_t orixin_phys_alloc_page(void)
{
    if (free_pages == 0)
        return ORIXIN_PHYS_ADDR_INVALID;

    /*
     * Scan physical frames in ascending address order and select the
     * first frame registered as usable and currently unallocated.
     */
    for (uint64_t frame = 0;
         frame < ORIXIN_PHYS_FRAME_COUNT;
         ++frame)
    {
        if (bitmap_test(usable_bitmap, frame) &&
            !bitmap_test(allocated_bitmap, frame))
        {
            bitmap_set(allocated_bitmap, frame);

            --free_pages;
            ++allocated_pages;

            return orixin_pfn_to_phys(frame);
        }
    }

    /*
     * A nonzero free-page counter with no matching bitmap entry
     * indicates inconsistent allocator state.
     */
    return ORIXIN_PHYS_ADDR_INVALID;
}

/*
 * Release a previously allocated physical page frame.
 *
 * Only aligned frames within the allocator's managed range that are
 * both usable and currently allocated can be released.
 */
bool orixin_phys_free_page(orixin_phys_addr_t address)
{
    if (!ORIXIN_PAGE_IS_ALIGNED(address) ||
        address < ORIXIN_PHYS_MIN_ADDRESS ||
        address >= ORIXIN_PHYS_MAX_ADDRESS)
    {
        return false;
    }

    uint64_t frame = orixin_phys_to_pfn(address);

    /*
     * Reject frames that are reserved, were never registered as usable,
     * or are not currently allocated.
     */
    if (!bitmap_test(usable_bitmap, frame) ||
        !bitmap_test(allocated_bitmap, frame))
    {
        return false;
    }

    bitmap_clear(allocated_bitmap, frame);

    ++free_pages;
    --allocated_pages;

    return true;
}

/*
 * Retrieve current physical allocator statistics.
 *
 * A NULL output pointer is ignored.
 */
void orixin_phys_get_stats(ORIXIN_PHYS_STATS *stats)
{
    if (stats == NULL)
        return;

    stats->total_usable_pages = total_usable_pages;
    stats->free_pages = free_pages;
    stats->allocated_pages = allocated_pages;
}