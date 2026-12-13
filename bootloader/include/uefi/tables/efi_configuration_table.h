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

#ifndef EFI_CONFIGURATION_TABLE_H
#define EFI_CONFIGURATION_TABLE_H

#include <uefi/efi_types.h>

/*
 * One entry of the firmware configuration table array.
 *
 * VendorGuid identifies the table (ACPI, SMBIOS, ...).
 * VendorTable points to the table itself.
 */
typedef struct _EFI_CONFIGURATION_TABLE {
    EFI_GUID VendorGuid;
    VOID *VendorTable;
} EFI_CONFIGURATION_TABLE;

#endif