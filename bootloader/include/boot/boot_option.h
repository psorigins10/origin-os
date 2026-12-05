#ifndef BOOT_OPTION_H
#define BOOT_OPTION_H

#include <uefi/efi_system_table.h>
#include <boot/boot_menu.h>

/* Read-only enumeration of the firmware's BootOrder / Boot#### variables. */
EFI_STATUS BootOptionDiscover(
    EFI_SYSTEM_TABLE *SystemTable,
    BOOT_MENU *Menu
);

#endif
