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

#ifndef ORIGIN_ARCH_X86_64_IDT_H
#define ORIGIN_ARCH_X86_64_IDT_H

#include <stdint.h>

/* Number of entries in the Interrupt Descriptor Table. */
#define ORIGIN_IDT_ENTRIES 256

/* Kernel code segment selector defined by the GDT. */
#define ORIGIN_GDT_KERNEL_CODE_SELECTOR 0x08

/* IDT gate types for interrupt and trap handlers. */
#define ORIGIN_IDT_INTERRUPT_GATE 0x0E
#define ORIGIN_IDT_TRAP_GATE      0x0F

/* Gate attributes for a present, ring-0 descriptor. */
#define ORIGIN_IDT_PRESENT        0x80
#define ORIGIN_IDT_DPL0           0x00

/*
 * x86-64 IDT gate descriptor.
 *
 * Each descriptor is 16 bytes and contains the split handler address,
 * code segment selector, IST index, and gate attributes.
 */
typedef struct {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;
    uint8_t  type_attributes;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed)) IDT_GATE;

/*
 * IDT Register (IDTR) operand.
 *
 * Used by LIDT and SIDT. In 64-bit mode, the operand is 10 bytes:
 * a 16-bit table limit followed by a 64-bit base address.
 */
typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) IDTR;

/* Verify hardware-defined descriptor sizes. */
_Static_assert(sizeof(IDT_GATE) == 16,
    "IDT gate must be 16 bytes");

_Static_assert(sizeof(IDTR) == 10,
    "IDTR must be 10 bytes");

/* Initializes and loads the Interrupt Descriptor Table. */
void idt_init(void);

#endif