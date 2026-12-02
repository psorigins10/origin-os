#ifndef SIMPLE_TEXT_INPUT_PROTOCOL_H
#define SIMPLE_TEXT_INPUT_PROTOCOL_H

#include <uefi/efi_annotations.h>
#include <uefi/efi_types.h>

#define EFI_SCAN_UP     0x01
#define EFI_SCAN_DOWN   0x02

/* Forward declarations */
typedef struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL;

typedef struct _EFI_INPUT_KEY EFI_INPUT_KEY;

/* EFI_INPUT_KEY */
struct _EFI_INPUT_KEY {
    UINT16 ScanCode;
    CHAR16 UnicodeChar;
};

/* Reset */
typedef
EFI_STATUS
(EFIAPI *EFI_INPUT_RESET) (
    IN EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This,
    IN BOOLEAN ExtendedVerification
);

/* ReadKeyStroke */
typedef
EFI_STATUS
(EFIAPI *EFI_INPUT_READ_KEY) (
    IN EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This,
    OUT EFI_INPUT_KEY *Key
);

/* EFI_SIMPLE_TEXT_INPUT_PROTOCOL */
struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL {
    EFI_INPUT_RESET Reset;
    EFI_INPUT_READ_KEY ReadKeyStroke;
    EFI_EVENT WaitForKey;
};

#endif