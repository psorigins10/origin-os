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

#include "console/console.h"
#include "uefi/efi_system_table.h"

/**
 * Print a null-terminated UTF-16 string through the UEFI console.
 *
 * The function forwards the supplied string to the firmware's
 * Simple Text Output Protocol.
 *
 * @param _String     Null-terminated UTF-16 string to print.
 * @param SystemTable Pointer to the UEFI system table.
 */
void Print(
    CHAR16 *_String,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        _String
    );
}

/**
 * Clear the UEFI console screen.
 *
 * The operation is delegated to the firmware's
 * Simple Text Output Protocol.
 *
 * @param SystemTable Pointer to the UEFI system table.
 *
 * @return EFI status returned by the ClearScreen operation.
 */
EFI_STATUS ClearScreen(
    EFI_SYSTEM_TABLE *SystemTable
)
{
    return SystemTable->ConOut->ClearScreen(
        SystemTable->ConOut
    );
}

/**
 * Print a 64-bit unsigned integer in hexadecimal notation.
 *
 * The output consists of the 0x prefix followed by exactly
 * 16 hexadecimal digits, including leading zeroes.
 *
 * Example:
 *
 *     0x8000000000000002
 *
 * This is useful when displaying 64-bit values such as
 * UEFI status codes and physical addresses.
 *
 * @param Value       64-bit value to format.
 * @param SystemTable Pointer to the UEFI system table.
 */
void PrintHex64(
    UINT64 Value,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    CHAR16 Buffer[19];

    const CHAR16 Hex[] = L"0123456789ABCDEF";

    /*
     * Initialize the hexadecimal prefix.
     */
    Buffer[0] = L'0';
    Buffer[1] = L'x';

    /*
     * Extract one hexadecimal digit at a time.
     *
     * The least significant four bits select a digit from the
     * lookup table. Each digit is written from right to left,
     * producing a fixed-width 16-digit representation.
     */
    for (int i = 0; i < 16; i++) {
        Buffer[17 - i] = Hex[Value & 0xFULL];
        Value >>= 4;
    }

    /*
     * Terminate the UTF-16 string before passing it to Print().
     */
    Buffer[18] = L'\0';

    Print(Buffer, SystemTable);
}