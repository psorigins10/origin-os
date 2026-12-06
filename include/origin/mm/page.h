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

#ifndef ORIGIN_MM_PAGE_H
#define ORIGIN_MM_PAGE_H

#include <origin/mm/types.h>

/*
 * Page-frame helpers shared by memory-management callers.
 *
 * This header intentionally provides no virtual-memory or page-table
 * interfaces. ORIGIN OS does not yet establish a kernel direct map
 * or manage virtual-memory mappings.
 */

/* Tests whether a physical address satisfies the page-alignment requirement. */
#define ORIGIN_PAGE_IS_ALIGNED(address) \
    ((((origin_phys_addr_t)(address)) & ORIGIN_PAGE_MASK) == 0)

#endif