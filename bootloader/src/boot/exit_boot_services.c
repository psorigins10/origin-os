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

#include <boot/exit_boot_services.h>

#define MEMORY_MAP_EXTRA_DESCRIPTORS 16
#define MEMORY_MAP_MAX_ATTEMPTS      8
#define EFI_PAGE_SIZE                4096

/*
 * Retrieve the final UEFI memory map and exit Boot Services.
 *
 * The memory-map key returned by GetMemoryMap must remain valid
 * until ExitBootServices is called. Operations that modify the
 * memory map can invalidate the key.
 *
 * Additional descriptor capacity is reserved to reduce the
 * likelihood of requiring another allocation during retrieval.
 * If the map changes and ExitBootServices rejects the key, the
 * function retrieves a fresh map and retries.
 *
 * On success, the caller receives the allocated memory-map buffer
 * and its descriptor metadata.
 */
EFI_STATUS ExitBootServicesAndGetMemoryMap(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR **MemoryMap,
    UINTN *MemoryMapSize,
    UINTN *DescriptorSize,
    UINT32 *DescriptorVersion
)
{
    if (SystemTable == NULL || SystemTable->BootServices == NULL ||
        MemoryMap == NULL || MemoryMapSize == NULL || DescriptorSize == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    *MemoryMap = NULL;
    *MemoryMapSize = 0;
    *DescriptorSize = 0;

    if (DescriptorVersion != NULL) {
        *DescriptorVersion = 0;
    }

    EFI_BOOT_SERVICES *BS = SystemTable->BootServices;
    UINTN Capacity = 0;
    EFI_MEMORY_DESCRIPTOR *Buffer = NULL;

    /*
     * Query the required memory-map size.
     *
     * A NULL buffer is expected to produce EFI_BUFFER_TOO_SMALL
     * while returning the required size and descriptor size.
     */
    UINTN RequiredSize = 0;
    UINTN MapKey = 0;
    UINTN LocalDescriptorSize = 0;
    UINT32 LocalDescriptorVersion = 0;

    EFI_STATUS Status = BS->GetMemoryMap(
        &RequiredSize,
        NULL,
        &MapKey,
        &LocalDescriptorSize,
        &LocalDescriptorVersion
    );

    if (Status != EFI_BUFFER_TOO_SMALL || LocalDescriptorSize == 0) {
        return (Status == EFI_SUCCESS) ? EFI_LOAD_ERROR : Status;
    }

    /*
     * Reserve additional descriptor capacity to accommodate
     * memory-map growth during subsequent Boot Services activity.
     */
    Capacity = RequiredSize +
        MEMORY_MAP_EXTRA_DESCRIPTORS * LocalDescriptorSize;

    Status = BS->AllocatePool(
        EfiLoaderData,
        Capacity,
        (VOID **)&Buffer
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    /*
     * Retrieve the memory map and attempt to exit Boot Services.
     *
     * A buffer-too-small result requires a larger allocation.
     * An invalid map key requires a fresh memory-map retrieval.
     */
    for (UINTN Attempt = 0;
         Attempt < MEMORY_MAP_MAX_ATTEMPTS;
         ++Attempt) {
        UINTN ActualSize = Capacity;

        Status = BS->GetMemoryMap(
            &ActualSize,
            Buffer,
            &MapKey,
            &LocalDescriptorSize,
            &LocalDescriptorVersion
        );

        if (Status == EFI_BUFFER_TOO_SMALL) {
            /*
             * The required size has increased. Allocate a larger
             * buffer and retrieve the map again on the next attempt.
             *
             * The allocation may itself modify the memory map, so
             * the next GetMemoryMap call must obtain a fresh key.
             */
            UINTN NewCapacity = ActualSize +
                MEMORY_MAP_EXTRA_DESCRIPTORS * LocalDescriptorSize;

            EFI_MEMORY_DESCRIPTOR *NewBuffer = NULL;

            Status = BS->AllocatePool(
                EfiLoaderData,
                NewCapacity,
                (VOID **)&NewBuffer
            );

            if (Status != EFI_SUCCESS) {
                return Status;
            }

            Buffer = NewBuffer;
            Capacity = NewCapacity;

            continue;
        }

        if (Status != EFI_SUCCESS) {
            return Status;
        }

        /*
         * No Boot Services calls should occur between retrieving
         * this memory map and attempting ExitBootServices.
         */
        Status = BS->ExitBootServices(ImageHandle, MapKey);

        if (Status == EFI_SUCCESS) {
            /*
             * Boot Services have been terminated. Return the final
             * memory-map buffer and its descriptor metadata.
             */
            *MemoryMap = Buffer;
            *MemoryMapSize = ActualSize;
            *DescriptorSize = LocalDescriptorSize;

            if (DescriptorVersion != NULL) {
                *DescriptorVersion = LocalDescriptorVersion;
            }

            return EFI_SUCCESS;
        }

        if (Status != EFI_INVALID_PARAMETER) {
            return Status;
        }

        /*
         * The map key is stale. Retry with a newly retrieved map.
         */
    }

    return EFI_LOAD_ERROR;
}