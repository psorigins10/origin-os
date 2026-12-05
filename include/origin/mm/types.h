#ifndef ORIGIN_MM_TYPES_H
#define ORIGIN_MM_TYPES_H

#include <stdint.h>

/*
 * Physical-memory types used by the architecture-independent MM layer.
 *
 * Keep physical addresses distinct from C pointers: a physical address is
 * not necessarily dereferenceable until the kernel establishes a mapping.
 */
typedef uint64_t origin_phys_addr_t;
typedef uint64_t origin_pfn_t;

#define ORIGIN_PAGE_SHIFT 12U
#define ORIGIN_PAGE_SIZE  (1ULL << ORIGIN_PAGE_SHIFT)
#define ORIGIN_PAGE_MASK  (ORIGIN_PAGE_SIZE - 1ULL)

#define ORIGIN_PHYS_ADDR_INVALID 0ULL

static inline origin_pfn_t origin_phys_to_pfn(origin_phys_addr_t address)
{
    return address >> ORIGIN_PAGE_SHIFT;
}

static inline origin_phys_addr_t origin_pfn_to_phys(origin_pfn_t pfn)
{
    return pfn << ORIGIN_PAGE_SHIFT;
}

static inline origin_phys_addr_t origin_page_align_up(origin_phys_addr_t value)
{
    return (value + ORIGIN_PAGE_MASK) & ~ORIGIN_PAGE_MASK;
}

static inline origin_phys_addr_t origin_page_align_down(origin_phys_addr_t value)
{
    return value & ~ORIGIN_PAGE_MASK;
}

#endif /* ORIGIN_MM_TYPES_H */
