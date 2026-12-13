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

#ifndef BOOT_INFO_MODULE_H
#define BOOT_INFO_MODULE_H

#include <origin/boot/boot_info.h>
#include <uefi/efi_system_table.h>
#include <uefi/protocols/efi_graphics_output.h>

/*
 * Values the boot flow already knows when it builds the boot
 * information and that cannot be discovered from the firmware.
 *
 * BootMode is ORIGIN_BOOT_MODE_NORMAL or ORIGIN_BOOT_MODE_DEBUG.
 * KernelPhysBase and KernelPhysSize describe the loaded kernel image.
 * KernelEntry is the address the bootloader will jump to.
 */
typedef struct {
    UINT32 BootMode;
    UINT64 KernelPhysBase;
    UINT64 KernelPhysSize;
    UINT64 KernelEntry;
} BOOT_INFO_PARAMS;

/*
 * Allocate and fill the boot information structure.
 *
 * Everything that can be read while UEFI Boot Services are still
 * running is collected here: framebuffer, ACPI and SMBIOS pointers,
 * firmware identity, Secure Boot state, RTC time, entropy and the
 * command line. The memory-map fields stay zero because the final map
 * only exists after the ExitBootServices step.
 *
 * SystemTable provides access to UEFI services.
 * Gop supplies the graphics output configuration (may be NULL, in
 * which case the framebuffer flag stays clear).
 * Params carries the boot mode and kernel image placement.
 * BootInfo receives the allocated structure.
 */
EFI_STATUS BootInfoCreate(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    const BOOT_INFO_PARAMS *Params,
    ORIGIN_BOOT_INFO **BootInfo
);

#endif
