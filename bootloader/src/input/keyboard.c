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

#include <input/keyboard.h>

/**
 * Waits for a keyboard input event.
 *
 * Retrieves the console input wait event from the UEFI system
 * table and blocks through the Boot Services event mechanism
 * until that event is signaled.
 *
 * The event index is required by WaitForEvent() to identify
 * which event was signaled. Only one event is supplied here.
 *
 * @param SystemTable Pointer to the UEFI system table.
 *
 * @return EFI status returned by WaitForEvent().
 */
EFI_STATUS WaitForKey(
    EFI_SYSTEM_TABLE *SystemTable
)
{
    UINTN EventIndex;
    EFI_EVENT KeyEvent = SystemTable->ConIn->WaitForKey;

    return SystemTable->BootServices->WaitForEvent(
        1,
        &KeyEvent,
        &EventIndex
    );
}

/**
 * Reads the next available keyboard input.
 *
 * Uses the UEFI console input protocol to retrieve a keystroke
 * and store its key data in the caller-provided structure.
 *
 * This function does not wait for input. Call WaitForKey()
 * beforehand when blocking until keyboard input is available
 * is required.
 *
 * @param Key         Pointer to the structure receiving the key.
 * @param SystemTable Pointer to the UEFI system table.
 *
 * @return EFI status returned by ReadKeyStroke().
 */
EFI_STATUS ReadKey(
    EFI_INPUT_KEY *Key,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    return SystemTable->ConIn->ReadKeyStroke(
        SystemTable->ConIn,
        Key
    );
}