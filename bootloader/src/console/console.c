#include "console/console.h"
#include "uefi/efi_system_table.h"

void Print(CHAR16 *_String, EFI_SYSTEM_TABLE *SystemTable) {
    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        _String
    );
}

EFI_STATUS ClearScreen(
    EFI_SYSTEM_TABLE *SystemTable
) {
    return SystemTable->ConOut->ClearScreen(
        SystemTable->ConOut
    );
}

/*
 * Print a 64-bit value in hexadecimal.
 *
 * Example:
 *
 *     0x8000000000000002
 *
 * This is mainly used for debugging UEFI status codes.
 */
void PrintHex64(
    UINT64 Value, 
    EFI_SYSTEM_TABLE *SystemTable
){
    CHAR16 Buffer[19];

    const CHAR16 Hex[] = L"0123456789ABCDEF";

    Buffer[0] = L'0';
    Buffer[1] = L'x';

    for (int i = 0; i < 16; i++) {
        Buffer[17 - i] = Hex[Value & 0xFULL];
        Value >>= 4;
    }

    Buffer[18] = L'\0';

    Print(Buffer, SystemTable);
}