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

#ifndef KERNEL_LOADER_H
#define KERNEL_LOADER_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>

/*
 * Load the kernel ELF image from the bootloader's filesystem.
 *
 * ImageHandle identifies the currently executing UEFI image and
 * its associated device.
 * SystemTable provides access to UEFI firmware services.
 * KernelEntryPoint receives the loaded kernel's entry-point address.
 * KernelPhysBase and KernelPhysSize optionally receive the physical
 * placement of the loaded image (either may be NULL).
 *
 * The kernel image is read from the boot device's
 * \boot\kernel.elf path and loaded using the ELF loader.
 */
EFI_STATUS KernelLoadFromBootDevice(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    UINT64 *KernelEntryPoint,
    UINT64 *KernelPhysBase,
    UINT64 *KernelPhysSize
);

#endif