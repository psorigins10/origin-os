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

/* Lower-case an ASCII letter; other characters are returned unchanged. */
static CHAR16 KeyFold(CHAR16 C)
{
    return (C >= L'A' && C <= L'Z') ? (CHAR16)(C + (L'a' - L'A')) : C;
}

/**
 * Counts presses of a hotkey inside a time window.
 *
 * The console is polled in 10 ms steps with ReadKeyStroke(), which
 * returns EFI_NOT_READY when no key is waiting, so the loop never
 * blocks. Every waiting key is drained on each poll so that a burst
 * of presses is counted in full.
 *
 * @param SystemTable     Pointer to the UEFI system table.
 * @param Hotkey          Character to count (case-insensitive).
 * @param RequiredPresses Number of presses needed.
 * @param WindowMs        Length of the listening window in ms.
 *
 * @return TRUE if the hotkey reached RequiredPresses in time.
 */
BOOLEAN KeyboardHotkeyPressed(
    EFI_SYSTEM_TABLE *SystemTable,
    CHAR16 Hotkey,
    UINT32 RequiredPresses,
    UINT32 WindowMs
)
{
    if (SystemTable == NULL ||
        SystemTable->ConIn == NULL ||
        SystemTable->BootServices == NULL) {

        return FALSE;
    }

    if (RequiredPresses == 0) {
        return TRUE;
    }

    const UINT32 StepMs = 10;
    UINT32 Presses = 0;
    UINT32 ElapsedMs = 0;
    CHAR16 Want = KeyFold(Hotkey);

    for (;;) {

        EFI_INPUT_KEY Key;

        while (ReadKey(&Key, SystemTable) == EFI_SUCCESS) {

            if (KeyFold(Key.UnicodeChar) == Want) {

                Presses++;

                if (Presses >= RequiredPresses) {
                    return TRUE;
                }
            }
        }

        if (ElapsedMs >= WindowMs) {
            return FALSE;
        }

        SystemTable->BootServices->Stall(StepMs * 1000);
        ElapsedMs += StepMs;
    }
}
