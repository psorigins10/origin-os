#include <input/keyboard.h>

// Wait until a keyboard event is signaled.
EFI_STATUS WaitForKey(
    EFI_SYSTEM_TABLE *SystemTable
) {
    UINTN EventIndex;
    EFI_EVENT KeyEvent = SystemTable->ConIn->WaitForKey;

    return SystemTable->BootServices->WaitForEvent(
        1,
        &KeyEvent,
        &EventIndex
    );
}

// Read the next available key.
EFI_STATUS ReadKey(
    EFI_INPUT_KEY *Key,
    EFI_SYSTEM_TABLE *SystemTable
) {
    return SystemTable->ConIn->ReadKeyStroke(
        SystemTable->ConIn,
        Key
    );
}