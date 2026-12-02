#ifndef CONSOLE_H
#define CONSOLE_H

#include "uefi/efi_types.h"
#include "uefi/protocols/efi_simple_text_input.h"

typedef struct _EFI_SYSTEM_TABLE EFI_SYSTEM_TABLE;


// Print a CHAR16 string.
void Print(
    CHAR16 *_String,
    EFI_SYSTEM_TABLE *SystemTable
);


// Read a keyboard key.
EFI_STATUS ReadKey(
    EFI_INPUT_KEY *Key,
    EFI_SYSTEM_TABLE *SystemTable
);


// Clear the console screen.
EFI_STATUS ClearScreen(
    EFI_SYSTEM_TABLE *SystemTable
);

#endif