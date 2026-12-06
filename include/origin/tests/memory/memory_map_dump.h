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

#ifndef ORIGIN_TEST_MEMORY_MAP_DUMP_H
#define ORIGIN_TEST_MEMORY_MAP_DUMP_H

#include <origin/boot/boot_info.h>

/*
 * Dumps the UEFI memory map for diagnostic and testing purposes.
 *
 * @param boot_info Boot information containing the memory-map metadata.
 */
void origin_test_dump_memory_map(const ORIGIN_BOOT_INFO *boot_info);

#endif