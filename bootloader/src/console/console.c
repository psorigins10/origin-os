#include "console/console.h"
#include "uefi/efi_system_table.h"

void Print(CHAR16 *_String, EFI_SYSTEM_TABLE *SystemTable) {
    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        _String
    );
}

EFI_STATUS ReadKey(
    EFI_INPUT_KEY *Key,
    EFI_SYSTEM_TABLE *SystemTable
) {
    return SystemTable->ConIn->ReadKeyStroke(
        SystemTable->ConIn,
        Key
    );
}

EFI_STATUS ClearScreen(
    EFI_SYSTEM_TABLE *SystemTable
) {
    return SystemTable->ConOut->ClearScreen(
        SystemTable->ConOut
    );
}