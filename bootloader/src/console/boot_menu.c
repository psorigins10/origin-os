
#include <console/boot_menu.h>
#include "console/console.h"
#include "uefi/efi_system_table.h"
#include "uefi/efi_types.h"
#include "uefi/services/efi_boot_services.h"


static CHAR16 *MenuEntries[] = {
    L"ORIGIN OS\r\n",
    L"Arch Linux (systemd-boot)\r\n",
    L"UEFI Firmware Settings\r\n",
    L"Reboot\r\n",
    L"Shutdown\r\n"
};


static void DrawBootMenu(
    EFI_SYSTEM_TABLE *SystemTable,
    UINTN selected
) {
    ClearScreen(SystemTable);

    Print(L"=========================\r\n", SystemTable);
    Print(L"WELCOME TO ORIGIN BOOT\r\n", SystemTable);
    Print(L"=========================\r\n", SystemTable);

    for (UINTN i = 0; i < BOOT_MENU_COUNT; i++) {
        if (i == selected) {
            Print(L"> ", SystemTable);
        } else {
            Print(L"  ", SystemTable);
        }

        Print(MenuEntries[i], SystemTable);
    }
}


BOOT_MENU_ACTION ShowBootMenu(EFI_SYSTEM_TABLE *SystemTable) {

    UINTN selected = 0;

    // Draw the menu once initially.
    DrawBootMenu(SystemTable, selected);

    while (1) {

        EFI_EVENT KeyEvent = SystemTable->ConIn->WaitForKey;
        UINTN EventIndex;

        // Wait until the keyboard event is signaled.
        EFI_STATUS Status = SystemTable->BootServices->WaitForEvent(
            1,
            &KeyEvent,
            &EventIndex
        );

        if (Status != EFI_SUCCESS) {
            continue;
        }

        // Read the key after the event is signaled.
        EFI_INPUT_KEY Key;
        Status = ReadKey(&Key, SystemTable);

        if (Status != EFI_SUCCESS) {
            continue;
        }

        // Move selection down.
        if (Key.ScanCode == EFI_SCAN_DOWN) {
            if (selected < BOOT_MENU_COUNT - 1) {
                selected++;
                DrawBootMenu(SystemTable, selected);
            }
        }

        // Move selection up.
        else if (Key.ScanCode == EFI_SCAN_UP) {
            if (selected > 0) {
                selected--;
                DrawBootMenu(SystemTable, selected);
            }
        }

        // Confirm selection.
        else if (Key.UnicodeChar == L'\r') {
            return (BOOT_MENU_ACTION)selected;
        }
    }
}
