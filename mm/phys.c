/*
 * ORIGIN OS — Initial physical page-frame allocator.
 *
 * This small bitmap allocator tracks 4 KiB frames below 4 GiB. It is a
 * bootstrap component: it does not create virtual mappings, zero returned
 * pages, or provide SMP synchronization. Callers must not dereference a
 * returned physical address until an appropriate virtual mapping exists.
 */

#include <stddef.h>
#include <stdint.h>

#include <origin/mm/page.h>
#include <origin/mm/phys.h>

#define ORIGIN_PHYS_FRAME_COUNT \
    (ORIGIN_PHYS_MAX_ADDRESS / ORIGIN_PAGE_SIZE)
#define ORIGIN_BITMAP_BYTES \
    ((ORIGIN_PHYS_FRAME_COUNT + 7ULL) / 8ULL)

/*
 * usable_bitmap distinguishes real conventional RAM from reserved memory.
 * allocated_bitmap records frames currently unavailable to callers.
 *
 * Static storage lives in the kernel image (EfiLoaderData), so it is never
 * accidentally offered back to the allocator as conventional RAM.
 */
static uint8_t usable_bitmap[ORIGIN_BITMAP_BYTES];
static uint8_t allocated_bitmap[ORIGIN_BITMAP_BYTES];

static uint64_t total_usable_pages;
static uint64_t free_pages;
static uint64_t allocated_pages;

static bool bitmap_test(const uint8_t *bitmap, uint64_t index)
{
    return (bitmap[index >> 3] & (uint8_t)(1U << (index & 7U))) != 0;
}

static void bitmap_set(uint8_t *bitmap, uint64_t index)
{
    bitmap[index >> 3] |= (uint8_t)(1U << (index & 7U));
}

static void bitmap_clear(uint8_t *bitmap, uint64_t index)
{
    bitmap[index >> 3] &= (uint8_t)~(1U << (index & 7U));
}

void origin_phys_reset(void)
{
    for (uint64_t i = 0; i < ORIGIN_BITMAP_BYTES; ++i)
    {
        usable_bitmap[i] = 0;
        allocated_bitmap[i] = 0xFFU;
    }

    total_usable_pages = 0;
    free_pages = 0;
    allocated_pages = 0;
}

void origin_phys_add_usable_region(
    origin_phys_addr_t base,
    uint64_t length
)
{
    if (length == 0 || base >= ORIGIN_PHYS_MAX_ADDRESS)
        return;

    /* Reject wraparound before computing the exclusive region end. */
    if (length > UINT64_MAX - base)
        return;

    if (base > UINT64_MAX - ORIGIN_PAGE_MASK)
        return;

    origin_phys_addr_t start = origin_page_align_up(base);
    origin_phys_addr_t end = origin_page_align_down(base + length);

    /* Keep low memory reserved for firmware and legacy platform structures. */
    if (start < ORIGIN_PHYS_MIN_ADDRESS)
        start = ORIGIN_PHYS_MIN_ADDRESS;

    if (end > ORIGIN_PHYS_MAX_ADDRESS)
        end = ORIGIN_PHYS_MAX_ADDRESS;

    if (start >= end)
        return;

    for (origin_phys_addr_t address = start; address < end;
         address += ORIGIN_PAGE_SIZE)
    {
        uint64_t frame = origin_phys_to_pfn(address);

        if (!bitmap_test(usable_bitmap, frame))
        {
            bitmap_set(usable_bitmap, frame);
            bitmap_clear(allocated_bitmap, frame);
            ++total_usable_pages;
            ++free_pages;
        }
    }
}

origin_phys_addr_t origin_phys_alloc_page(void)
{
    if (free_pages == 0)
        return ORIGIN_PHYS_ADDR_INVALID;

    for (uint64_t frame = 0; frame < ORIGIN_PHYS_FRAME_COUNT; ++frame)
    {
        if (bitmap_test(usable_bitmap, frame) &&
            !bitmap_test(allocated_bitmap, frame))
        {
            bitmap_set(allocated_bitmap, frame);
            --free_pages;
            ++allocated_pages;
            return origin_pfn_to_phys(frame);
        }
    }

    /* Counters and bitmap should agree; fail closed if they do not. */
    return ORIGIN_PHYS_ADDR_INVALID;
}

bool origin_phys_free_page(origin_phys_addr_t address)
{
    if (!ORIGIN_PAGE_IS_ALIGNED(address) ||
        address < ORIGIN_PHYS_MIN_ADDRESS ||
        address >= ORIGIN_PHYS_MAX_ADDRESS)
    {
        return false;
    }

    uint64_t frame = origin_phys_to_pfn(address);

    /* Never free firmware, kernel, bootloader, MMIO or otherwise reserved RAM. */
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

void origin_phys_get_stats(ORIGIN_PHYS_STATS *stats)
{
    if (stats == NULL)
        return;

    stats->total_usable_pages = total_usable_pages;
    stats->free_pages = free_pages;
    stats->allocated_pages = allocated_pages;
}
