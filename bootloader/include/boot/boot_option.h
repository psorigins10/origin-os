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

#ifndef BOOT_OPTION_H
#define BOOT_OPTION_H

#include <uefi/efi_system_table.h>
#include <boot/boot_menu.h>

/*
 * Enumerate the firmware boot options using the BootOrder and
 * corresponding Boot#### variables.
 *
 * SystemTable provides access to UEFI Runtime Services and
 * Boot Services.
 * Menu receives the discovered firmware boot entries.
 *
 * This operation reads firmware variables without modifying them.
 */
EFI_STATUS BootOptionDiscover(
    EFI_SYSTEM_TABLE *SystemTable,
    BOOT_MENU *Menu
);

#endif