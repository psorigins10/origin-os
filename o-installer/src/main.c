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

#include <o_installer.h>

/*
 * ORIGIN OS installer entry point.
 *
 * The installer is a standalone UEFI application (PE/COFF, subsystem 10).
 * Firmware or the ORIGIN boot menu loads it from EFI/BOOT/OINSTALL.EFI.
 * At this stage it only proves the launch path works: it prints a
 * message, waits for a key, and returns control to the firmware.
 */
EFI_STATUS EFIAPI efi_main(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    (void)ImageHandle;

    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        L"\r\n" O_INSTALLER_NAME L" v" O_INSTALLER_VERSION L"\r\n"
    );

    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        L"Hello, World!\r\n\r\n"
        L"Press any key to return...\r\n"
    );

    /* Block until a key is pressed, then consume it. */
    EFI_INPUT_KEY Key;
    UINTN Index;

    SystemTable->BootServices->WaitForEvent(
        1,
        &SystemTable->ConIn->WaitForKey,
        &Index
    );
    SystemTable->ConIn->ReadKeyStroke(SystemTable->ConIn, &Key);

    return EFI_SUCCESS;
}
