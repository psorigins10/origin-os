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

#ifndef MEMORY_MAP_H
#define MEMORY_MAP_H

#include "../uefi/efi_types.h"
#include "../uefi/efi_memory.h"

/*
 * Forward declaration of the UEFI system table.
 *
 * The full definition is provided by the implementation file.
 */
typedef struct _EFI_SYSTEM_TABLE EFI_SYSTEM_TABLE;

/*
 * Retrieve the current UEFI memory map.
 *
 * SystemTable provides access to UEFI Boot Services.
 * MemoryMap receives the address of the memory-map buffer.
 * MemoryMapSize receives the size of the returned buffer in bytes.
 * MapKey receives the memory map key associated with the returned map.
 * DescriptorSize receives the size of each memory descriptor.
 * DescriptorVersion receives the version of the memory descriptor format.
 *
 * The map key is used when requesting termination of UEFI Boot Services.
 */
EFI_STATUS GetMemoryMap(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR **MemoryMap,
    UINTN *MemoryMapSize,
    UINTN *MapKey,
    UINTN *DescriptorSize,
    UINT32 *DescriptorVersion
);

#endif