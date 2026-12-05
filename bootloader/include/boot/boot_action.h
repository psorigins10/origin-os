#ifndef BOOT_ACTION_H
#define BOOT_ACTION_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>

EFI_STATUS BootActionReboot(EFI_SYSTEM_TABLE *SystemTable);
EFI_STATUS BootActionShutdown(EFI_SYSTEM_TABLE *SystemTable);
EFI_STATUS BootActionFirmwareSettings(EFI_SYSTEM_TABLE *SystemTable);

EFI_STATUS BootActionLaunch(
    EFI_HANDLE ParentImageHandle,
    EFI_HANDLE DeviceHandle,
    const CHAR16 *FilePath,
    EFI_SYSTEM_TABLE *SystemTable
);

EFI_STATUS BootActionLaunchDevicePath(
    EFI_HANDLE ParentImageHandle,
    EFI_DEVICE_PATH_PROTOCOL *DevicePath,
    EFI_SYSTEM_TABLE *SystemTable
);

#endif
