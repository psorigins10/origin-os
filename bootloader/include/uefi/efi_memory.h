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

#ifndef MEMORY_H
#define MEMORY_H

#include "efi_types.h"

/*
 * Describes a region of memory in the UEFI memory map.
 *
 * Type identifies the memory region's classification.
 * PhysicalStart specifies the starting physical address.
 * VirtualStart specifies the virtual address mapping, if applicable.
 * NumberOfPages specifies the region size in 4 KiB pages.
 * Attribute contains the memory-region attributes.
 */
typedef struct {
    UINT32 Type;
    EFI_PHYSICAL_ADDRESS PhysicalStart;
    EFI_VIRTUAL_ADDRESS VirtualStart;
    UINT64 NumberOfPages;
    UINT64 Attribute;
} EFI_MEMORY_DESCRIPTOR;

/*
 * Specifies the allocation strategy used by UEFI memory services.
 */
typedef enum {
    AllocateAnyPages,
    AllocateMaxAddress,
    AllocateAddress,
    MaxAllocateType
} EFI_ALLOCATE_TYPE;

/*
 * Identifies the classification of a UEFI memory region.
 *
 * These values are used by memory descriptors and memory-allocation
 * services to distinguish loader, firmware, conventional, and
 * hardware-reserved memory.
 */
typedef enum {
    EfiReservedMemoryType,
    EfiLoaderCode,
    EfiLoaderData,
    EfiBootServicesCode,
    EfiBootServicesData,
    EfiRuntimeServicesCode,
    EfiRuntimeServicesData,
    EfiConventionalMemory,
    EfiUnusableMemory,
    EfiACPIReclaimMemory,
    EfiACPIMemoryNVS,
    EfiMemoryMappedIO,
    EfiMemoryMappedIOPortSpace,
    EfiPalCode,
    EfiPersistentMemory,
    EfiMaxMemoryType
} EFI_MEMORY_TYPE;

#endif