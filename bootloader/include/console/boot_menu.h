#ifndef BOOT_MENU_H
#define BOOT_MENU_H

#include <uefi/efi_system_table.h>

typedef struct _EFI_SYSTEM_TABLE EFI_SYSTEM_TABLE;

typedef enum {
    BOOT_MENU_ORIGIN,
    BOOT_MENU_ARCH,
    BOOT_MENU_FIRMWARE,
    BOOT_MENU_REBOOT,
    BOOT_MENU_SHUTDOWN,
    BOOT_MENU_COUNT
} BOOT_MENU_ACTION;

BOOT_MENU_ACTION ShowBootMenu(EFI_SYSTEM_TABLE *SystemTable);

#endif
