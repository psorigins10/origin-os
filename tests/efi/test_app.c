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

#include <uefi/efi_types.h>
#include <uefi/efi_system_table.h>

/*
 * UEFI application entry point.
 *
 * Prints diagnostic messages through the firmware console and halts
 * the processor after successful execution.
 */
EFI_STATUS EFIAPI efi_main(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    (void)ImageHandle;

    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        L"Hello from ORIGIN TEST.EFI!\r\n"
    );

    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        L"External EFI application launched successfully.\r\n"
    );

    /* Keep the diagnostic application resident until reset. */
    for (;;)
    {
        __asm__ volatile ("hlt");
    }

    return EFI_SUCCESS;
}