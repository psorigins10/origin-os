#ifndef ORIGIN_MM_PAGE_H
#define ORIGIN_MM_PAGE_H

#include <origin/mm/types.h>

/*
 * Page-frame helpers shared by MM callers.
 *
 * This header deliberately contains no virtual-memory or page-table API:
 * ORIGIN OS does not yet establish a kernel direct map or manage mappings.
 */
#define ORIGIN_PAGE_IS_ALIGNED(address) \
    ((((origin_phys_addr_t)(address)) & ORIGIN_PAGE_MASK) == 0)

#endif /* ORIGIN_MM_PAGE_H */
