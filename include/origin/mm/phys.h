#ifndef ORIGIN_MM_PHYS_H
#define ORIGIN_MM_PHYS_H

#include <stdbool.h>
#include <stdint.h>

#include <origin/mm/types.h>

/*
 * Initial allocator limit: 4 GiB of physical address space.
 *
 * This is an intentional bootstrap limit, not a statement about the
 * maximum RAM supported by x86-64. A later implementation can replace the
 * fixed bitmap with metadata sized from the firmware memory map.
 */
#define ORIGIN_PHYS_MAX_ADDRESS (4ULL * 1024ULL * 1024ULL * 1024ULL)
#define ORIGIN_PHYS_MIN_ADDRESS (1ULL * 1024ULL * 1024ULL)

typedef struct {
    uint64_t total_usable_pages;
    uint64_t free_pages;
    uint64_t allocated_pages;
} ORIGIN_PHYS_STATS;

/* Reset the early allocator to a state where every frame is unavailable. */
void origin_phys_reset(void);

/* Add a page-aligned portion of conventional RAM to the allocatable pool. */
void origin_phys_add_usable_region(
    origin_phys_addr_t base,
    uint64_t length
);

/* Allocate or release one 4 KiB physical page. Zero means allocation failed. */
origin_phys_addr_t origin_phys_alloc_page(void);
bool origin_phys_free_page(origin_phys_addr_t address);

/* Copy allocator counters into caller-provided storage. */
void origin_phys_get_stats(ORIGIN_PHYS_STATS *stats);

#endif /* ORIGIN_MM_PHYS_H */
