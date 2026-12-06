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

#ifndef CONSOLE_H
#define CONSOLE_H

#include "uefi/efi_types.h"

/*
 * Forward declaration of the UEFI system table.
 *
 * The full definition is provided by the UEFI system-table header
 * in implementation files that access its members.
 */
typedef struct _EFI_SYSTEM_TABLE EFI_SYSTEM_TABLE;

/*
 * Print a null-terminated CHAR16 string using the UEFI console.
 *
 * _String is the string to print.
 * SystemTable provides access to the UEFI console output protocol.
 */
void Print(
    CHAR16 *_String,
    EFI_SYSTEM_TABLE *SystemTable
);

/*
 * Print a 64-bit unsigned integer in hexadecimal notation.
 *
 * Value is the integer to format and print.
 * SystemTable provides access to the UEFI console output protocol.
 */
void PrintHex64(
    UINT64 Value,
    EFI_SYSTEM_TABLE *SystemTable
);

/*
 * Clear the UEFI console screen.
 *
 * SystemTable provides access to the UEFI console output protocol.
 *
 * Returns an EFI status describing the result of the operation.
 */
EFI_STATUS ClearScreen(
    EFI_SYSTEM_TABLE *SystemTable
);

#endif