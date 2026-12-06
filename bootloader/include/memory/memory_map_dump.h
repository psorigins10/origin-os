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

#ifndef MEMORY_MAP_DUMP_H
#define MEMORY_MAP_DUMP_H

#include "../uefi/efi_types.h"
#include "../uefi/efi_memory.h"

/*
 * Forward declaration of the UEFI system table.
 *
 * The full definition is provided by the implementation file.
 */
typedef struct _EFI_SYSTEM_TABLE EFI_SYSTEM_TABLE;

/*
 * Print the contents of a UEFI memory map for diagnostic purposes.
 *
 * SystemTable provides access to the UEFI console output services.
 * MemoryMap points to the memory-map buffer.
 * MemoryMapSize specifies the total buffer size in bytes.
 * DescriptorSize specifies the size of each memory descriptor.
 *
 * DescriptorSize is used to traverse the memory map because the
 * descriptor size may differ from the size expected by the caller.
 */
void DumpMemoryMap(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR *MemoryMap,
    UINTN MemoryMapSize,
    UINTN DescriptorSize
);

#endif