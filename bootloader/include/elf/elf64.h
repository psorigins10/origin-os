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

#ifndef ELF64_H
#define ELF64_H

#include "uefi/efi_types.h"

/*
 * ELF64 executable header.
 *
 * Describes the ELF image format, entry point, and offsets and
 * sizes of the program-header and section-header tables.
 *
 * The field order and widths follow the ELF64 header layout.
 */
typedef struct {
    UINT8  e_ident[16];
    UINT16 e_type;
    UINT16 e_machine;
    UINT32 e_version;
    UINT64 e_entry;
    UINT64 e_phoff;
    UINT64 e_shoff;
    UINT32 e_flags;
    UINT16 e_ehsize;
    UINT16 e_phentsize;
    UINT16 e_phnum;
    UINT16 e_shentsize;
    UINT16 e_shnum;
    UINT16 e_shstrndx;
} ELF64_EHDR;

/*
 * ELF64 program header.
 *
 * Describes a segment in the ELF image, including its file offset,
 * virtual and physical addresses, file and memory sizes, flags,
 * and alignment requirements.
 */
typedef struct {
    UINT32 p_type;
    UINT32 p_flags;
    UINT64 p_offset;
    UINT64 p_vaddr;
    UINT64 p_paddr;
    UINT64 p_filesz;
    UINT64 p_memsz;
    UINT64 p_align;
} ELF64_PHDR;

/*
 * Identifies a loadable segment in the ELF program-header table.
 */
#define ELF64_PT_LOAD 1

#endif