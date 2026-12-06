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

#include "memory/memory_map.h"
#include "uefi/efi_system_table.h"
#include "uefi/efi_types.h"

/**
 * Retrieves the current UEFI memory map.
 *
 * Queries the firmware for the required memory-map size, allocates
 * a persistent buffer when necessary, and retrieves the current
 * memory descriptors into that buffer.
 *
 * The buffer is retained between invocations to avoid unnecessary
 * page allocations during repeated memory-map retrieval operations.
 *
 * @param SystemTable       Pointer to the UEFI system table.
 * @param MemoryMap         Receives the memory-map buffer address.
 * @param MemoryMapSize     Receives the allocated buffer capacity
 *                          and, on success, the actual map size.
 * @param MapKey            Receives the current UEFI memory-map key.
 * @param DescriptorSize    Receives the size of each memory descriptor.
 * @param DescriptorVersion Receives the descriptor structure version.
 *
 * @return EFI_SUCCESS          The memory map was retrieved successfully.
 * @return EFI_BUFFER_TOO_SMALL The initial size query requires handling.
 * @return Other EFI status     The corresponding UEFI operation failed.
 */
EFI_STATUS GetMemoryMap(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR **MemoryMap,
    UINTN *MemoryMapSize,
    UINTN *MapKey,
    UINTN *DescriptorSize,
    UINT32 *DescriptorVersion
)
{
    EFI_STATUS Status;

    /*
     * Retain the allocated memory-map buffer across function calls.
     *
     * AllocatePages() modifies the UEFI memory map. Reusing an
     * existing buffer avoids introducing additional allocations
     * during repeated retrieval operations.
     */
    static EFI_PHYSICAL_ADDRESS BufferAddress = 0;
    static UINTN BufferPages = 0;

    /*
     * Query the firmware for the current memory-map size.
     *
     * Passing a NULL buffer requests the required size without
     * retrieving the memory descriptors.
     */
    UINTN RequiredSize = 0;

    Status = SystemTable->BootServices->GetMemoryMap(
        &RequiredSize,
        NULL,
        MapKey,
        DescriptorSize,
        DescriptorVersion
    );

    if (Status != EFI_BUFFER_TOO_SMALL) {
        return Status;
    }

    /*
     * Reserve additional capacity for memory-map growth.
     *
     * Subsequent Boot Services operations may introduce additional
     * memory descriptors, so the initial size is increased by two
     * descriptor entries.
     */
    RequiredSize += 2 * (*DescriptorSize);

    /*
     * Convert the required buffer size into 4 KiB page units.
     *
     * Rounding upward ensures that the allocated region can hold
     * the complete memory map.
     */
    UINTN RequiredPages =
        (RequiredSize + 0xFFF) / 0x1000;

    /*
     * Allocate the memory-map buffer only when no buffer exists
     * or the currently tracked allocation is insufficient.
     */
    if (BufferAddress == 0 ||
        BufferPages < RequiredPages) {

        /*
         * Reset the tracked allocation before requesting a larger
         * buffer. The previous allocation, if present, remains
         * allocated under the current implementation.
         *
         * This avoids allocating a new buffer on every invocation,
         * although an undersized previous allocation is not reclaimed.
         */
        BufferAddress = 0;
        BufferPages = 0;

        Status = SystemTable->BootServices->AllocatePages(
            AllocateAnyPages,
            EfiLoaderData,
            RequiredPages,
            &BufferAddress
        );

        if (Status != EFI_SUCCESS) {
            return Status;
        }

        BufferPages = RequiredPages;
    }

    /*
     * Expose the allocated physical buffer through the caller's
     * memory-map pointer.
     */
    *MemoryMap =
        (EFI_MEMORY_DESCRIPTOR *)(UINTN)BufferAddress;

    /*
     * Initialize the size parameter with the total allocated
     * buffer capacity before retrieving the memory descriptors.
     */
    *MemoryMapSize =
        BufferPages * 0x1000;

    /*
     * Retrieve the current memory map into the allocated buffer.
     *
     * The firmware updates MemoryMapSize with the actual number
     * of bytes occupied by the returned memory descriptors.
     */
    Status = SystemTable->BootServices->GetMemoryMap(
        MemoryMapSize,
        *MemoryMap,
        MapKey,
        DescriptorSize,
        DescriptorVersion
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    return EFI_SUCCESS;
}