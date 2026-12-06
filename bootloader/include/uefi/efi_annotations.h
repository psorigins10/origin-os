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

#ifndef EFI_ANNOTATIONS_H
#define EFI_ANNOTATIONS_H

/*
 * UEFI parameter annotations.
 *
 * These macros document how function parameters are used.
 *
 * IN       indicates a parameter supplied by the caller.
 * OUT      indicates a parameter written by the function.
 * OPTIONAL indicates a parameter that may be NULL.
 * CONST    indicates data that must not be modified through
 *          the annotated reference.
 *
 * These annotations do not enforce parameter access rules;
 * they provide documentation for declarations and interfaces.
 */

/*
 * UEFI calling convention.
 *
 * EFIAPI specifies the calling convention used by UEFI interfaces.
 * On x86-64, UEFI uses the Microsoft x64 calling convention.
 *
 * The current MinGW x86-64 target already uses this ABI, so no
 * additional calling-convention attribute is required here.
 */
#ifndef EFIAPI
#define EFIAPI
#endif

#ifndef IN
#define IN
#endif

#ifndef OUT
#define OUT
#endif

#ifndef OPTIONAL
#define OPTIONAL
#endif

#ifndef CONST
#define CONST const
#endif

#endif