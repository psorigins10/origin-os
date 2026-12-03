#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <uefi/efi_system_table.h>
#include <uefi/protocols/efi_simple_text_input.h>

// Wait until a keyboard event is signaled.
EFI_STATUS WaitForKey(
    EFI_SYSTEM_TABLE *SystemTable
);

// Read the next available key.
EFI_STATUS ReadKey(
    EFI_INPUT_KEY *Key,
    EFI_SYSTEM_TABLE *SystemTable
);

#endif