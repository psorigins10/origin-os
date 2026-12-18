/*
 * ORIXIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIXIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrixins)
 * Contact:    psorixins@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BOOT_FLOW_H
#define BOOT_FLOW_H

#include <uefi/efi_system_table.h>

/*
 * Execute the ORIXIN OS UEFI boot flow.
 *
 * ImageHandle identifies the currently executing UEFI image.
 * SystemTable provides access to UEFI firmware services and
 * system configuration information.
 */
EFI_STATUS BootFlowRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
);

#endif