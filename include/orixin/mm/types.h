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

#ifndef ORIXIN_MM_TYPES_H
#define ORIXIN_MM_TYPES_H

#include <stdint.h>

/*
 * Physical-memory types used by the architecture-independent
 * memory-management layer.
 *
 * Physical addresses are distinct from C pointers. A physical address
 * cannot necessarily be dereferenced until the kernel establishes
 * an appropriate virtual-memory mapping.
 */
typedef uint64_t orixin_phys_addr_t;
typedef uint64_t orixin_pfn_t;

/* Base-2 page geometry for 4 KiB physical pages. */
#define ORIXIN_PAGE_SHIFT 12U
#define ORIXIN_PAGE_SIZE  (1ULL << ORIXIN_PAGE_SHIFT)
#define ORIXIN_PAGE_MASK  (ORIXIN_PAGE_SIZE - 1ULL)

/* Sentinel representing an invalid physical address. */
#define ORIXIN_PHYS_ADDR_INVALID 0ULL

/*
 * Converts a physical address to its page-frame number.
 *
 * The lower page-offset bits are discarded.
 */
static inline orixin_pfn_t orixin_phys_to_pfn(orixin_phys_addr_t address)
{
    return address >> ORIXIN_PAGE_SHIFT;
}

/*
 * Converts a page-frame number to its physical address.
 *
 * The resulting address is aligned to the beginning of the page.
 */
static inline orixin_phys_addr_t orixin_pfn_to_phys(orixin_pfn_t pfn)
{
    return pfn << ORIXIN_PAGE_SHIFT;
}

/*
 * Rounds a physical address upward to the next page boundary.
 *
 * An already aligned address remains unchanged.
 */
static inline orixin_phys_addr_t orixin_page_align_up(orixin_phys_addr_t value)
{
    return (value + ORIXIN_PAGE_MASK) & ~ORIXIN_PAGE_MASK;
}

/*
 * Rounds a physical address downward to the preceding page boundary.
 *
 * An already aligned address remains unchanged.
 */
static inline orixin_phys_addr_t orixin_page_align_down(orixin_phys_addr_t value)
{
    return value & ~ORIXIN_PAGE_MASK;
}

#endif