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

#ifndef EXIT_BOOT_SERVICES_H
#define EXIT_BOOT_SERVICES_H

#include <uefi/efi_memory.h>
#include <uefi/efi_system_table.h>

/*
 * Retrieve the final UEFI memory map and terminate Boot Services.
 *
 * ImageHandle identifies the currently executing UEFI image.
 * SystemTable provides access to UEFI Boot Services.
 * MemoryMap receives the final memory-map buffer.
 * MemoryMapSize receives the size of the returned memory map.
 * DescriptorSize receives the size of each memory descriptor.
 * DescriptorVersion receives the descriptor version reported by
 * GetMemoryMap (may be NULL).
 *
 * The returned memory map is intended for use after the firmware
 * Boot Services environment has been terminated.
 */
EFI_STATUS ExitBootServicesAndGetMemoryMap(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR **MemoryMap,
    UINTN *MemoryMapSize,
    UINTN *DescriptorSize,
    UINT32 *DescriptorVersion
);

#endif