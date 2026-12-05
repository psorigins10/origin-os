#ifndef BOOT_MENU_H
#define BOOT_MENU_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>
#include <uefi/protocols/efi_graphics_output.h>

#define BOOT_MENU_MAX_ENTRIES 32

typedef enum {
    BOOT_ENTRY_ORIGIN,
    BOOT_ENTRY_EFI_APPLICATION,
    BOOT_ENTRY_FIRMWARE,
    BOOT_ENTRY_REBOOT,
    BOOT_ENTRY_SHUTDOWN,
    BOOT_ENTRY_FIRMWARE_SETTINGS
} BOOT_ENTRY_TYPE;

typedef struct {
    CHAR16 Name[64];
    CHAR16 Path[260];

    EFI_HANDLE DeviceHandle;
    EFI_DEVICE_PATH_PROTOCOL *DevicePath;
    UINTN DevicePathSize;
    UINT16 BootNumber;

    BOOT_ENTRY_TYPE Type;
} BOOT_MENU_ENTRY;

typedef struct {
    BOOT_MENU_ENTRY Entries[BOOT_MENU_MAX_ENTRIES];
    UINTN Count;
    UINTN Selected;
} BOOT_MENU;

EFI_STATUS BootMenuRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop
);

#endif
