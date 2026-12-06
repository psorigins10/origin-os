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

#include <stddef.h>
#include <stdint.h>

#include <origin/arch/x86_64/gdt/gdt.h>
#include <origin/arch/x86_64/gdt/tss.h>

/* Size of the dedicated double-fault interrupt stack. */
#define IST_STACK_SIZE (16U * 1024U)

/* Assembly routines for loading and inspecting descriptor registers. */
extern void gdt_load(const void *pointer);
extern void gdt_read(void *buffer);
extern void tss_load(uint16_t selector);
extern uint16_t tss_read(void);

/*
 * GDTR pseudo-descriptor format in 64-bit mode.
 *
 * The packed layout contains a 16-bit limit followed by a
 * 64-bit base address, for a total size of 10 bytes.
 */
typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) GDT_POINTER;

_Static_assert(
    sizeof(GDT_POINTER) == 10,
    "GDT pointer must be 10 bytes"
);

/* Keep the TSS at a stable, 16-byte-aligned address. */
static ORIGIN_TSS tss __attribute__((aligned(16)));

/* Dedicated stack used by the double-fault handler through IST1. */
static uint8_t double_fault_stack[IST_STACK_SIZE]
    __attribute__((aligned(16)));

/*
 * GDT descriptor layout:
 *
 * Entry 0 (0x00): Null descriptor.
 * Entry 1 (0x08): 64-bit kernel code segment.
 * Entry 2 (0x10): Kernel data segment.
 * Entries 3-4 (0x18): 64-bit TSS descriptor.
 *
 * A 64-bit TSS descriptor occupies two consecutive 8-byte entries.
 */
static uint64_t gdt[5] __attribute__((aligned(8))) = {
    0x0000000000000000ULL, /* 0x00: Null descriptor. */
    0x00AF9A000000FFFFULL, /* 0x08: Kernel code segment. */
    0x00CF92000000FFFFULL, /* 0x10: Kernel data segment. */
    0x0000000000000000ULL, /* 0x18: TSS descriptor, low half. */
    0x0000000000000000ULL  /* 0x20: TSS descriptor, high half. */
};

/* GDTR pseudo-descriptor supplied to the assembly loader. */
static GDT_POINTER gdt_pointer;

/*
 * Encodes a 64-bit TSS descriptor into two consecutive GDT entries.
 *
 * descriptor: Destination for the two descriptor halves.
 * base:       Linear address of the TSS.
 * limit:      Last valid byte offset within the TSS.
 */
static void gdt_set_tss_descriptor(
    uint64_t *descriptor,
    uintptr_t base,
    uint32_t limit
)
{
    uint64_t low = 0;
    uint64_t high = 0;

    /* Encode the lower 16 bits of the descriptor limit. */
    low |= (uint64_t)(limit & 0xFFFFU);

    /* Encode the lower 24 bits of the TSS base address. */
    low |= (uint64_t)(base & 0xFFFFFFU) << 16;

    /* Set the descriptor type, privilege level, and present bit. */
    low |= (uint64_t)0x89U << 40;

    /* Encode the upper four bits of the descriptor limit. */
    low |= (uint64_t)((limit >> 16) & 0x0FU) << 48;

    /* Encode bits 24-31 of the TSS base address. */
    low |= (uint64_t)((base >> 24) & 0xFFU) << 56;

    /* Encode the upper 32 bits of the TSS base address. */
    high = (uint64_t)(base >> 32);

    descriptor[0] = low;
    descriptor[1] = high;
}

/*
 * Initializes the GDT and TSS, loads GDTR, and loads the task register.
 *
 * The assembly loader also reloads the kernel code and data segment
 * selectors after installing the new GDT.
 */
void gdt_init(void)
{
    /* Configure the GDTR limit and base address. */
    gdt_pointer.limit = (uint16_t)(sizeof(gdt) - 1U);
    gdt_pointer.base = (uint64_t)(uintptr_t)gdt;

    /* Initialize the TSS and all reserved fields to zero. */
    tss = (ORIGIN_TSS){0};

    /* Place the I/O bitmap beyond the end of the TSS. */
    tss.iomap_base = (uint16_t)sizeof(ORIGIN_TSS);

    /*
     * Configure IST1 to point to the top of the dedicated stack.
     * The processor grows the stack downward.
     */
    tss.ist1 = (uint64_t)(uintptr_t)
        &double_fault_stack[IST_STACK_SIZE];

    /* Install the TSS descriptor in GDT entries 3 and 4. */
    gdt_set_tss_descriptor(
        &gdt[3],
        (uintptr_t)&tss,
        (uint32_t)(sizeof(tss) - 1U)
    );

    /* Load the GDT and activate the TSS using selector 0x18. */
    gdt_load(&gdt_pointer);
    tss_load(0x18);
}

/*
 * Reads the current GDTR value for debugger inspection.
 */
void gdt_debug_read(void)
{
    GDT_POINTER actual = {0};

    gdt_read(&actual);

    /* Keep the captured descriptor observable during debugging. */
    __asm__ volatile ("" : : "r"(&actual) : "memory");
}

/*
 * Returns the currently loaded task-register selector.
 */
uint16_t gdt_debug_read_tr(void)
{
    return tss_read();
}