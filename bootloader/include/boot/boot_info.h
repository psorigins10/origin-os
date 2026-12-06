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

#ifndef BOOT_INFO_MODULE_H
#define BOOT_INFO_MODULE_H

#include <origin/boot/boot_info.h>
#include <uefi/efi_system_table.h>
#include <uefi/protocols/efi_graphics_output.h>

/*
 * Allocate and initialize the boot information structure.
 *
 * Initializes fields available before ExitBootServices.
 * Memory-map fields that require the final firmware memory map
 * are populated later in the boot flow.
 *
 * SystemTable provides access to UEFI services.
 * Gop supplies the graphics output configuration.
 * BootInfo receives the allocated boot information structure.
 */
EFI_STATUS BootInfoCreate(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    ORIGIN_BOOT_INFO **BootInfo
);

#endif