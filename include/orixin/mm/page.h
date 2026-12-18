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

#ifndef ORIXIN_MM_PAGE_H
#define ORIXIN_MM_PAGE_H

#include <orixin/mm/types.h>

/*
 * Page-frame helpers shared by memory-management callers.
 *
 * This header intentionally provides no virtual-memory or page-table
 * interfaces. ORIXIN OS does not yet establish a kernel direct map
 * or manage virtual-memory mappings.
 */

/* Tests whether a physical address satisfies the page-alignment requirement. */
#define ORIXIN_PAGE_IS_ALIGNED(address) \
    ((((orixin_phys_addr_t)(address)) & ORIXIN_PAGE_MASK) == 0)

#endif