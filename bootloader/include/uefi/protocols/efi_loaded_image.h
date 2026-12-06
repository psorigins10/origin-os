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

#ifndef EFI_LOADED_IMAGE_H
#define EFI_LOADED_IMAGE_H

#include "uefi/efi_types.h"
#include "uefi/efi_system_table.h"

/*
 * Describes the UEFI image loaded into memory.
 *
 * The structure provides information about the image's parent,
 * source device, load options, memory location, and unload function.
 */
typedef struct
{
    UINT32                   Revision;
    EFI_HANDLE               ParentHandle;
    EFI_SYSTEM_TABLE         *SystemTable;

    /* Identifies the device and path from which the image was loaded. */
    EFI_HANDLE               DeviceHandle;
    EFI_DEVICE_PATH_PROTOCOL *FilePath;
    VOID                     *Reserved;

    /* Contains the options supplied when the image was loaded. */
    UINT32                   LoadOptionsSize;
    VOID                     *LoadOptions;

    /* Describes the image's loaded memory region and memory types. */
    VOID                     *ImageBase;
    UINT64                   ImageSize;
    EFI_MEMORY_TYPE          ImageCodeType;
    EFI_MEMORY_TYPE          ImageDataType;

    /* Unloads the image and releases its associated resources. */
    EFI_IMAGE_UNLOAD         Unload;

} EFI_LOADED_IMAGE_PROTOCOL;

#endif