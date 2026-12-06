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

#ifndef ORIGIN_MM_TYPES_H
#define ORIGIN_MM_TYPES_H

#include <stdint.h>

/*
 * Physical-memory types used by the architecture-independent
 * memory-management layer.
 *
 * Physical addresses are distinct from C pointers. A physical address
 * cannot necessarily be dereferenced until the kernel establishes
 * an appropriate virtual-memory mapping.
 */
typedef uint64_t origin_phys_addr_t;
typedef uint64_t origin_pfn_t;

/* Base-2 page geometry for 4 KiB physical pages. */
#define ORIGIN_PAGE_SHIFT 12U
#define ORIGIN_PAGE_SIZE  (1ULL << ORIGIN_PAGE_SHIFT)
#define ORIGIN_PAGE_MASK  (ORIGIN_PAGE_SIZE - 1ULL)

/* Sentinel representing an invalid physical address. */
#define ORIGIN_PHYS_ADDR_INVALID 0ULL

/*
 * Converts a physical address to its page-frame number.
 *
 * The lower page-offset bits are discarded.
 */
static inline origin_pfn_t origin_phys_to_pfn(origin_phys_addr_t address)
{
    return address >> ORIGIN_PAGE_SHIFT;
}

/*
 * Converts a page-frame number to its physical address.
 *
 * The resulting address is aligned to the beginning of the page.
 */
static inline origin_phys_addr_t origin_pfn_to_phys(origin_pfn_t pfn)
{
    return pfn << ORIGIN_PAGE_SHIFT;
}

/*
 * Rounds a physical address upward to the next page boundary.
 *
 * An already aligned address remains unchanged.
 */
static inline origin_phys_addr_t origin_page_align_up(origin_phys_addr_t value)
{
    return (value + ORIGIN_PAGE_MASK) & ~ORIGIN_PAGE_MASK;
}

/*
 * Rounds a physical address downward to the preceding page boundary.
 *
 * An already aligned address remains unchanged.
 */
static inline origin_phys_addr_t origin_page_align_down(origin_phys_addr_t value)
{
    return value & ~ORIGIN_PAGE_MASK;
}

#endif