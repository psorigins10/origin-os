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

#ifndef EFI_SYSTEM_TABLE_H
#define EFI_SYSTEM_TABLE_H

#include "efi_types.h"

#include "protocols/efi_simple_text_output.h"
#include "protocols/efi_simple_text_input.h"

#include "services/efi_runtime_services.h"
#include "services/efi_boot_services.h"

#include "tables/efi_configuration_table.h"

/*
 * Main system table provided by UEFI firmware.
 *
 * Contains firmware identification information, console handles,
 * protocol interfaces, service-table pointers, and configuration
 * table entries.
 *
 * Hdr contains the common UEFI table header.
 * FirmwareVendor identifies the firmware vendor.
 * FirmwareRevision specifies the firmware revision.
 * ConsoleInHandle identifies the console input handle.
 * ConIn provides the console input protocol.
 * ConsoleOutHandle identifies the console output handle.
 * ConOut provides the console output protocol.
 * StandardErrorHandle identifies the standard error handle.
 * StdErr provides the standard error output protocol.
 * RuntimeServices provides access to UEFI Runtime Services.
 * BootServices provides access to UEFI Boot Services.
 * NumberOfTableEntries specifies the number of configuration entries.
 * ConfigurationTable points to the firmware configuration table array.
 */
typedef struct _EFI_SYSTEM_TABLE {

    EFI_TABLE_HEADER Hdr;
    CHAR16 *FirmwareVendor;
    UINT32 FirmwareRevision;
    EFI_HANDLE ConsoleInHandle;
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL *ConIn;
    EFI_HANDLE ConsoleOutHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *ConOut;
    EFI_HANDLE StandardErrorHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *StdErr;
    EFI_RUNTIME_SERVICES *RuntimeServices;
    EFI_BOOT_SERVICES *BootServices;
    UINTN NumberOfTableEntries;
    EFI_CONFIGURATION_TABLE *ConfigurationTable;

} EFI_SYSTEM_TABLE;

#endif