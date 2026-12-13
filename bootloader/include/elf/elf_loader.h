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

#ifndef ELF_LOADER_H
#define ELF_LOADER_H

#include "uefi/efi_system_table.h"
#include "elf64.h"

/*
 * Load an ELF64 kernel image into memory and retrieve its entry point.
 *
 * SystemTable provides access to UEFI memory-allocation services.
 * KernelFile points to the in-memory ELF image.
 * KernelFileSize specifies the size of the ELF image in bytes.
 * EntryPoint receives the kernel's loaded entry-point address.
 *
 * Returns an EFI status describing the result of the loading operation.
 */
EFI_STATUS LoadKernel(
    EFI_SYSTEM_TABLE *SystemTable,
    VOID *KernelFile,
    UINTN KernelFileSize,
    UINT64 *EntryPoint
);

/*
 * Same as LoadKernel(), and additionally reports where the image was
 * placed in physical memory.
 *
 * PhysBase receives the page-aligned base address (may be NULL).
 * PhysSize receives the page-aligned size in bytes (may be NULL).
 */
EFI_STATUS LoadKernelImage(
    EFI_SYSTEM_TABLE *SystemTable,
    VOID *KernelFile,
    UINTN KernelFileSize,
    UINT64 *EntryPoint,
    UINT64 *PhysBase,
    UINT64 *PhysSize
);

#endif