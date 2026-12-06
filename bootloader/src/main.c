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

#include <boot/boot_flow.h>

EFI_STATUS EFIAPI
efi_main(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    const EFI_STATUS Status = BootFlowRun(ImageHandle, SystemTable);

    /*
     * Boot flow returned unexpectedly.
     * Halt while UEFI Boot Services are still available.
     */
    (void)Status;

    for (;;) {
        __asm__ volatile ("hlt");
    }
}
