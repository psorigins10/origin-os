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

#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <uefi/efi_system_table.h>
#include <uefi/protocols/efi_simple_text_input.h>

/*
 * Wait for a keyboard input event.
 *
 * SystemTable provides access to the UEFI console input protocol
 * and Boot Services event handling.
 *
 * Returns an EFI status describing the result of the wait operation.
 */
EFI_STATUS WaitForKey(
    EFI_SYSTEM_TABLE *SystemTable
);

/*
 * Read the next available keyboard input.
 *
 * Key receives the key data returned by the UEFI input protocol.
 * SystemTable provides access to the console input protocol.
 *
 * Returns an EFI status describing the result of the read operation.
 */
EFI_STATUS ReadKey(
    EFI_INPUT_KEY *Key,
    EFI_SYSTEM_TABLE *SystemTable
);

#endif