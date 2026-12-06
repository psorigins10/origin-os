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

#ifndef BOOT_MANAGER_H
#define BOOT_MANAGER_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>
#include <uefi/protocols/efi_graphics_output.h>

/*
 * Initialize the Graphics Output Protocol and execute the boot menu.
 *
 * ImageHandle identifies the currently executing UEFI image.
 * SystemTable provides access to UEFI firmware services.
 * Gop receives the initialized graphics output protocol interface.
 */
EFI_STATUS BootManagerRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
);

#endif