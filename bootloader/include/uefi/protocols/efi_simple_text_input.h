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

#ifndef SIMPLE_TEXT_INPUT_PROTOCOL_H
#define SIMPLE_TEXT_INPUT_PROTOCOL_H

#include <uefi/efi_annotations.h>
#include <uefi/efi_types.h>

#define EFI_SCAN_UP     0x01
#define EFI_SCAN_DOWN   0x02

/*
 * Forward declarations of the Simple Text Input Protocol
 * and its key input structure.
 */
typedef struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL;

typedef struct _EFI_INPUT_KEY EFI_INPUT_KEY;

/*
 * Represents a key returned by the UEFI text input interface.
 *
 * ScanCode    - Identifies a non-printable or special key.
 * UnicodeChar - Contains the Unicode character for printable keys.
 */
struct _EFI_INPUT_KEY
{
    UINT16 ScanCode;
    CHAR16 UnicodeChar;
};

/*
 * Resets the input device.
 *
 * ExtendedVerification requests additional device diagnostics
 * when supported by the firmware.
 */
typedef
EFI_STATUS
(EFIAPI *EFI_INPUT_RESET)(
    IN EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This,
    IN BOOLEAN ExtendedVerification
);

/*
 * Reads the next available keystroke.
 *
 * Returns EFI_NOT_READY when no keystroke is available.
 */
typedef
EFI_STATUS
(EFIAPI *EFI_INPUT_READ_KEY)(
    IN EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This,
    OUT EFI_INPUT_KEY *Key
);

/*
 * UEFI Simple Text Input Protocol.
 *
 * Provides keyboard input through Reset and ReadKeyStroke.
 * WaitForKey is signaled when a keystroke becomes available.
 *
 * The member order is part of the UEFI protocol ABI and must
 * not be changed.
 */
struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL
{
    EFI_INPUT_RESET Reset;
    EFI_INPUT_READ_KEY ReadKeyStroke;
    EFI_EVENT WaitForKey;
};

#endif