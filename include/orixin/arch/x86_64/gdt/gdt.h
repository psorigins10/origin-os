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

#ifndef ORIXIN_ARCH_X86_64_GDT_H
#define ORIXIN_ARCH_X86_64_GDT_H

#include <stdint.h>

/* Kernel segment selectors defined by the GDT layout. */
#define ORIXIN_GDT_KERNEL_CODE_SELECTOR 0x08
#define ORIXIN_GDT_KERNEL_DATA_SELECTOR 0x10

/* Initializes and loads the ORIXIN OS Global Descriptor Table. */
void gdt_init(void);

#endif