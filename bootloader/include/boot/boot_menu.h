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

#ifndef BOOT_MENU_H
#define BOOT_MENU_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>
#include <uefi/protocols/efi_graphics_output.h>

/*
 * Maximum number of entries that can be stored in the boot menu.
 */
#define BOOT_MENU_MAX_ENTRIES 32

/*
 * Identifies the action or application represented by a boot menu entry.
 */
typedef enum {
    BOOT_ENTRY_ORIGIN,
    BOOT_ENTRY_EFI_APPLICATION,
    BOOT_ENTRY_FIRMWARE,
    BOOT_ENTRY_REBOOT,
    BOOT_ENTRY_SHUTDOWN,
    BOOT_ENTRY_FIRMWARE_SETTINGS,
    BOOT_ENTRY_ORIGIN_DEBUG
} BOOT_ENTRY_TYPE;

/*
 * Describes one selectable entry in the boot menu.
 *
 * Name stores the display label.
 * Path stores the filesystem path when applicable.
 * DeviceHandle and DevicePath identify the associated boot device.
 * DevicePathSize records the serialized device-path size.
 * BootNumber stores the firmware Boot#### identifier.
 * Type determines the action associated with the entry.
 */
typedef struct {
    CHAR16 Name[64];
    CHAR16 Path[260];

    EFI_HANDLE DeviceHandle;
    EFI_DEVICE_PATH_PROTOCOL *DevicePath;
    UINTN DevicePathSize;
    UINT16 BootNumber;

    BOOT_ENTRY_TYPE Type;
} BOOT_MENU_ENTRY;

/*
 * Holds the boot menu entries and current selection state.
 *
 * Entries contains the available menu options.
 * Count records the number of populated entries.
 * Selected identifies the currently selected entry.
 */
typedef struct {
    BOOT_MENU_ENTRY Entries[BOOT_MENU_MAX_ENTRIES];
    UINTN Count;
    UINTN Selected;
} BOOT_MENU;

/*
 * Initialize and execute the ORIGIN OS boot menu.
 *
 * ImageHandle identifies the currently executing UEFI image.
 * SystemTable provides access to UEFI firmware services.
 * Gop provides the graphics output interface used for rendering.
 */
EFI_STATUS BootMenuRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop
);

/*
 * Return the boot mode chosen in the menu.
 *
 * The value is meaningful after BootMenuRun() returned EFI_SUCCESS:
 *
 *   0 = ORIGIN_BOOT_MODE_NORMAL  "Boot ORIGIN OS"
 *   1 = ORIGIN_BOOT_MODE_DEBUG   "Boot ORIGIN OS - Debug Mode"
 *
 * It matches the ORIGIN_BOOT_MODE_* values of the kernel boot protocol.
 */
UINT32 BootMenuGetBootMode(void);

#endif