#ifndef CONSOLE_H
#define CONSOLE_H

#include "uefi/efi_types.h"

typedef struct _EFI_SYSTEM_TABLE EFI_SYSTEM_TABLE;


// Print a CHAR16 string.
void Print(
    CHAR16 *_String,
    EFI_SYSTEM_TABLE *SystemTable
);


// Print a 64-bit hexadecimal value.
void PrintHex64(
    UINT64 Value,
    EFI_SYSTEM_TABLE *SystemTable
);


// Clear the console screen.
EFI_STATUS ClearScreen(
    EFI_SYSTEM_TABLE *SystemTable
);

#endif