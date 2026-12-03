#ifndef BOOT_DISCOVERY_H
#define BOOT_DISCOVERY_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>
#include <boot/boot_menu.h>

EFI_STATUS BootDiscoveryScan(
    EFI_SYSTEM_TABLE *SystemTable,
    BOOT_MENU *Menu
);

#endif