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

#include <origin/arch/x86_64/idt/idt.h>

/*
 * Present, ring-0, 64-bit interrupt gate.
 *
 * DPL 0 restricts software-triggered invocation to ring 0.
 * Interrupt gates also clear IF when the processor enters the handler.
 */
#define IDT_GATE_PRESENT_RING0_INTERRUPT \
    (ORIGIN_IDT_PRESENT | ORIGIN_IDT_DPL0 | \
     ORIGIN_IDT_INTERRUPT_GATE)

/* CPU exceptions occupy vectors 0-31. */
#define ORIGIN_EXCEPTION_COUNT 32U

/* The double-fault gate uses a dedicated stack through IST1. */
#define ORIGIN_DOUBLE_FAULT_VECTOR 8U
#define ORIGIN_DOUBLE_FAULT_IST    1U

/* Legacy PIC IRQs 0-15 are remapped to vectors 32-47. */
#define ORIGIN_IRQ_VECTOR_BASE 32U
#define ORIGIN_IRQ_COUNT       16U

/* Verify the architectural size of an x86-64 IDT gate. */
_Static_assert(
    sizeof(IDT_GATE) == 16,
    "x86-64 IDT gate must be 16 bytes"
);

/* Keep the IDT aligned for predictable access and inspection. */
static IDT_GATE idt[ORIGIN_IDT_ENTRIES]
    __attribute__((aligned(16)));

static IDTR idtr;

/* Assembly helpers for loading and inspecting the IDTR. */
extern void idt_load(const IDTR *idtr_pointer);
extern void idt_read(IDTR *idtr_pointer);

/*
 * Entry-stub address tables implemented in assembly.
 *
 * isr_stub_table[n] is the entry stub for CPU exception vector n.
 * irq_stub_table[n] is the entry stub for hardware IRQ n, which is
 * delivered on vector ORIGIN_IRQ_VECTOR_BASE + n after PIC remapping.
 */
extern void *isr_stub_table[ORIGIN_EXCEPTION_COUNT];
extern void *irq_stub_table[ORIGIN_IRQ_COUNT];

/*
 * Configures one IDT entry.
 *
 * vector:          Exception or interrupt vector number.
 * handler_address: Address of the assembly entry handler.
 * ist_index:       IST index from 0 to 7; zero disables IST switching.
 */
static void idt_set_gate(
    uint8_t vector,
    uintptr_t handler_address,
    uint8_t ist_index
)
{
    IDT_GATE *gate = &idt[vector];

    /* Encode the lower 16 bits of the handler address. */
    gate->offset_low =
        (uint16_t)(handler_address & 0xFFFF);

    /* Select the kernel code segment from the GDT. */
    gate->selector = ORIGIN_GDT_KERNEL_CODE_SELECTOR;

    /* Encode the three-bit Interrupt Stack Table index. */
    gate->ist = ist_index & 0x07;

    /* Configure a present, ring-0 interrupt gate. */
    gate->type_attributes = IDT_GATE_PRESENT_RING0_INTERRUPT;

    /* Encode bits 16-31 of the handler address. */
    gate->offset_middle =
        (uint16_t)((handler_address >> 16) & 0xFFFF);

    /* Encode bits 32-63 of the handler address. */
    gate->offset_high =
        (uint32_t)((handler_address >> 32) & 0xFFFFFFFF);

    /* Reserved field must remain zero. */
    gate->reserved = 0;
}

/*
 * Initializes and loads the Interrupt Descriptor Table.
 *
 * All 32 CPU exception vectors and the 16 legacy PIC IRQ vectors
 * (32-47) are installed. Remaining entries stay absent.
 */
void idt_init(void)
{
    /* Clear all IDT entries before installing handlers. */
    for (size_t i = 0; i < ORIGIN_IDT_ENTRIES; ++i)
    {
        idt[i] = (IDT_GATE){0};
    }

    /* Configure the IDTR pseudo-descriptor. */
    idtr.limit = (uint16_t)(sizeof(idt) - 1);
    idtr.base = (uint64_t)(uintptr_t)idt;

    /* Install CPU exception vectors 0-31. */
    for (uint8_t vector = 0; vector < ORIGIN_EXCEPTION_COUNT; ++vector)
    {
        /* Double fault runs on its dedicated IST1 stack. */
        uint8_t ist = (vector == ORIGIN_DOUBLE_FAULT_VECTOR)
            ? ORIGIN_DOUBLE_FAULT_IST
            : 0;

        idt_set_gate(
            vector,
            (uintptr_t)isr_stub_table[vector],
            ist
        );
    }

    /* Install hardware IRQ vectors 32-47. */
    for (uint8_t irq = 0; irq < ORIGIN_IRQ_COUNT; ++irq)
    {
        idt_set_gate(
            (uint8_t)(ORIGIN_IRQ_VECTOR_BASE + irq),
            (uintptr_t)irq_stub_table[irq],
            0
        );
    }

    /* Activate the initialized IDT on the current CPU. */
    idt_load(&idtr);
}

/*
 * Reads the current IDTR value for debugger inspection.
 *
 * The compiler barrier keeps the local descriptor observable
 * at this point during debugging.
 */
void idt_debug_read(void)
{
    IDTR actual = {0};

    idt_read(&actual);

    __asm__ volatile ("" : : "r"(&actual) : "memory");
}