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

#ifndef BOOT_DISCOVERY_H
#define BOOT_DISCOVERY_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>
#include <boot/boot_menu.h>

/*
 * Discover bootable applications and append their entries
 * to the supplied boot menu.
 *
 * SystemTable provides access to UEFI Boot Services.
 * Menu receives the discovered boot entries.
 */
EFI_STATUS BootDiscoveryScan(
    EFI_SYSTEM_TABLE *SystemTable,
    BOOT_MENU *Menu
);

#endif