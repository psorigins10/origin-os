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

#ifndef EFI_TABLE_HEADER_H
#define EFI_TABLE_HEADER_H

#include "efi_types.h"

/*
 * Common header present at the beginning of UEFI service tables.
 *
 * The firmware uses this header to identify a table, determine
 * its revision and size, and validate its contents.
 *
 * Signature identifies the table type.
 * Revision specifies the table revision.
 * HeaderSize specifies the header size in bytes.
 * CRC32 contains the header checksum.
 * Reserved is reserved for firmware use.
 */
typedef struct {
    UINT64 Signature;
    UINT32 Revision;
    UINT32 HeaderSize;
    UINT32 CRC32;
    UINT32 Reserved;
} EFI_TABLE_HEADER;

#endif