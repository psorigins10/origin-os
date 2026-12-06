/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIGIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrigins)
 * Contact:    psorigins10@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BOOT_ACTION_H
#define BOOT_ACTION_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>

/*
 * Request a system reboot through UEFI Runtime Services.
 */
EFI_STATUS BootActionReboot(EFI_SYSTEM_TABLE *SystemTable);

/*
 * Request a system shutdown through UEFI Runtime Services.
 */
EFI_STATUS BootActionShutdown(EFI_SYSTEM_TABLE *SystemTable);

/*
 * Request entry into the firmware configuration interface.
 */
EFI_STATUS BootActionFirmwareSettings(EFI_SYSTEM_TABLE *SystemTable);

/*
 * Load and start an EFI application from a filesystem path.
 *
 * ParentImageHandle identifies the calling UEFI image.
 * DeviceHandle identifies the filesystem device.
 * FilePath specifies the application path on that device.
 */
EFI_STATUS BootActionLaunch(
    EFI_HANDLE ParentImageHandle,
    EFI_HANDLE DeviceHandle,
    const CHAR16 *FilePath,
    EFI_SYSTEM_TABLE *SystemTable
);

/*
 * Load and start an EFI application using a device path.
 *
 * ParentImageHandle identifies the calling UEFI image.
 * DevicePath specifies the target application device path.
 */
EFI_STATUS BootActionLaunchDevicePath(
    EFI_HANDLE ParentImageHandle,
    EFI_DEVICE_PATH_PROTOCOL *DevicePath,
    EFI_SYSTEM_TABLE *SystemTable
);

#endif