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
 * Buddy allocator: initialization.
 *
 * State is kept in bitmaps rather than in the free memory itself, so the
 * allocator never dereferences a physical address and needs no virtual
 * mapping of managed RAM.
 *
 *   present_map   one bit per frame: the frame was registered as usable.
 *   free_map[n]   one bit per order-n block: the block is free.
 *
 * Registered regions are broken into the largest naturally aligned
 * power-of-two blocks that fit, and each block is marked free at its
 * order. Allocation and freeing (split and merge) are not implemented yet.
 *
 * There is no SMP synchronization.
 */

#include <stddef.h>
#include <stdint.h>

#include <orixin/mm/page.h>
#include <orixin/mm/pmm/buddy.h>

#define BUDDY_FRAME_COUNT \
    (ORIXIN_PMM_MAX_ADDRESS / ORIXIN_PAGE_SIZE)

/* Bytes needed for a bitmap holding one bit per order-N block. */
#define BUDDY_MAP_BYTES(order) \
    (((BUDDY_FRAME_COUNT >> (order)) + 7ULL) / 8ULL)

static uint8_t present_map[BUDDY_MAP_BYTES(0)];

static uint8_t free_map_0[BUDDY_MAP_BYTES(0)];
static uint8_t free_map_1[BUDDY_MAP_BYTES(1)];
static uint8_t free_map_2[BUDDY_MAP_BYTES(2)];
static uint8_t free_map_3[BUDDY_MAP_BYTES(3)];
static uint8_t free_map_4[BUDDY_MAP_BYTES(4)];
static uint8_t free_map_5[BUDDY_MAP_BYTES(5)];
static uint8_t free_map_6[BUDDY_MAP_BYTES(6)];
static uint8_t free_map_7[BUDDY_MAP_BYTES(7)];
static uint8_t free_map_8[BUDDY_MAP_BYTES(8)];
static uint8_t free_map_9[BUDDY_MAP_BYTES(9)];
static uint8_t free_map_10[BUDDY_MAP_BYTES(10)];

_Static_assert(ORIXIN_BUDDY_MAX_ORDER == 10U,
               "free_map table must cover every buddy order");

static uint8_t *const free_map[ORIXIN_BUDDY_ORDER_COUNT] = {
    free_map_0, free_map_1, free_map_2, free_map_3,
    free_map_4, free_map_5, free_map_6, free_map_7,
    free_map_8, free_map_9, free_map_10,
};

static const uint64_t free_map_bytes[ORIXIN_BUDDY_ORDER_COUNT] = {
    BUDDY_MAP_BYTES(0), BUDDY_MAP_BYTES(1), BUDDY_MAP_BYTES(2),
    BUDDY_MAP_BYTES(3), BUDDY_MAP_BYTES(4), BUDDY_MAP_BYTES(5),
    BUDDY_MAP_BYTES(6), BUDDY_MAP_BYTES(7), BUDDY_MAP_BYTES(8),
    BUDDY_MAP_BYTES(9), BUDDY_MAP_BYTES(10),
};

static uint64_t total_pages;
static uint64_t free_pages;
static uint64_t free_blocks[ORIXIN_BUDDY_ORDER_COUNT];

static bool bit_test(const uint8_t *map, uint64_t index)
{
    return (map[index >> 3] & (uint8_t)(1U << (index & 7U))) != 0;
}

static void bit_set(uint8_t *map, uint64_t index)
{
    map[index >> 3] |= (uint8_t)(1U << (index & 7U));
}

/*
 * Mark a run of frames free, splitting it into the largest aligned
 * blocks that fit. A block of order n must start on a multiple of 2^n
 * frames so that its buddy is well defined.
 */
static void buddy_free_run(uint64_t frame, uint64_t count)
{
    while (count != 0)
    {
        unsigned int order = ORIXIN_BUDDY_MAX_ORDER;

        while (order > 0 &&
               (((frame & ((1ULL << order) - 1ULL)) != 0) ||
                (1ULL << order) > count))
        {
            --order;
        }

        bit_set(free_map[order], frame >> order);
        ++free_blocks[order];

        free_pages += 1ULL << order;
        frame += 1ULL << order;
        count -= 1ULL << order;
    }
}

void orixin_buddy_reset(void)
{
    for (uint64_t i = 0; i < BUDDY_MAP_BYTES(0); ++i)
        present_map[i] = 0;

    for (unsigned int order = 0; order < ORIXIN_BUDDY_ORDER_COUNT; ++order)
    {
        for (uint64_t i = 0; i < free_map_bytes[order]; ++i)
            free_map[order][i] = 0;

        free_blocks[order] = 0;
    }

    total_pages = 0;
    free_pages = 0;
}

void orixin_buddy_add_region(
    orixin_phys_addr_t base,
    uint64_t length
)
{
    if (length == 0 || base >= ORIXIN_PMM_MAX_ADDRESS)
        return;

    /* Reject overflow before computing the region end or aligning. */
    if (length > UINT64_MAX - base)
        return;

    if (base > UINT64_MAX - ORIXIN_PAGE_MASK)
        return;

    orixin_phys_addr_t start = orixin_page_align_up(base);
    orixin_phys_addr_t end = orixin_page_align_down(base + length);

    /* Keep low memory reserved for firmware and legacy structures. */
    if (start < ORIXIN_PMM_MIN_ADDRESS)
        start = ORIXIN_PMM_MIN_ADDRESS;

    if (end > ORIXIN_PMM_MAX_ADDRESS)
        end = ORIXIN_PMM_MAX_ADDRESS;

    if (start >= end)
        return;

    const uint64_t first = orixin_phys_to_pfn(start);
    const uint64_t last = orixin_phys_to_pfn(end);

    /*
     * Collect runs of frames that are not yet registered so overlapping
     * memory-map descriptors cannot be counted twice, then hand each run
     * to the block splitter.
     */
    uint64_t run_start = 0;
    uint64_t run_length = 0;

    for (uint64_t frame = first; frame < last; ++frame)
    {
        if (bit_test(present_map, frame))
        {
            if (run_length != 0)
            {
                buddy_free_run(run_start, run_length);
                run_length = 0;
            }

            continue;
        }

        bit_set(present_map, frame);
        ++total_pages;

        if (run_length == 0)
            run_start = frame;

        ++run_length;
    }

    if (run_length != 0)
        buddy_free_run(run_start, run_length);
}

void orixin_buddy_get_stats(ORIXIN_BUDDY_STATS *stats)
{
    if (stats == NULL)
        return;

    stats->total_pages = total_pages;
    stats->free_pages = free_pages;

    for (unsigned int order = 0; order < ORIXIN_BUDDY_ORDER_COUNT; ++order)
        stats->free_blocks[order] = free_blocks[order];
}
