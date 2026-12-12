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

#include <stdbool.h>
#include <stdint.h>

#include "origin/arch/x86_64/port_io.h"
#include "origin/drivers/pic/pic.h"
#include "origin/log/log.h"

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

#define PIC_ICW1_INIT       0x10
#define PIC_ICW1_ICW4       0x01
#define PIC_ICW4_8086       0x01
#define PIC_CMD_EOI         0x20
#define PIC_CMD_READ_ISR    0x0B

#define PIC_CASCADE_IRQ     2U

/*
 * Short delay between PIC initialization words. Older chipsets need
 * time to settle; a write to the unused POST port 0x80 takes roughly
 * one microsecond on every PC-compatible machine.
 */
static void pic_io_wait(void)
{
    outb(0x80, 0);
}

void pic_remap(void)
{
    /* Begin initialization of both controllers (cascade mode). */
    outb(PIC1_COMMAND, PIC_ICW1_INIT | PIC_ICW1_ICW4);
    pic_io_wait();
    outb(PIC2_COMMAND, PIC_ICW1_INIT | PIC_ICW1_ICW4);
    pic_io_wait();

    /* ICW2: vector offsets. */
    outb(PIC1_DATA, (uint8_t)ORIGIN_PIC_VECTOR_BASE);
    pic_io_wait();
    outb(PIC2_DATA, (uint8_t)(ORIGIN_PIC_VECTOR_BASE + 8U));
    pic_io_wait();

    /* ICW3: the slave is wired to master IRQ 2. */
    outb(PIC1_DATA, 1U << PIC_CASCADE_IRQ);
    pic_io_wait();
    outb(PIC2_DATA, PIC_CASCADE_IRQ);
    pic_io_wait();

    /* ICW4: 8086/88 mode. */
    outb(PIC1_DATA, PIC_ICW4_8086);
    pic_io_wait();
    outb(PIC2_DATA, PIC_ICW4_8086);
    pic_io_wait();

    /* Mask everything until drivers register their handlers. */
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);

    KLOG_DEBUG(IRQ, "PIC remapped: IRQ 0-7 -> vectors %u-%u, "
                    "IRQ 8-15 -> vectors %u-%u, all lines masked",
               ORIGIN_PIC_VECTOR_BASE, ORIGIN_PIC_VECTOR_BASE + 7U,
               ORIGIN_PIC_VECTOR_BASE + 8U, ORIGIN_PIC_VECTOR_BASE + 15U);
}

void pic_mask(uint8_t irq)
{
    if (irq >= ORIGIN_PIC_IRQ_COUNT)
        return;

    if (irq < 8)
    {
        outb(PIC1_DATA, (uint8_t)(inb(PIC1_DATA) | (1U << irq)));
    }
    else
    {
        outb(PIC2_DATA, (uint8_t)(inb(PIC2_DATA) | (1U << (irq - 8U))));
    }
}

void pic_unmask(uint8_t irq)
{
    if (irq >= ORIGIN_PIC_IRQ_COUNT)
        return;

    if (irq < 8)
    {
        outb(PIC1_DATA, (uint8_t)(inb(PIC1_DATA) & ~(1U << irq)));
    }
    else
    {
        /* The slave PIC reaches the CPU through the master's IRQ 2. */
        outb(PIC1_DATA,
             (uint8_t)(inb(PIC1_DATA) & ~(1U << PIC_CASCADE_IRQ)));
        outb(PIC2_DATA,
             (uint8_t)(inb(PIC2_DATA) & ~(1U << (irq - 8U))));
    }
}

void pic_send_eoi(uint8_t irq)
{
    /* Slave interrupts must be acknowledged on both controllers. */
    if (irq >= 8)
        outb(PIC2_COMMAND, PIC_CMD_EOI);

    outb(PIC1_COMMAND, PIC_CMD_EOI);
}

bool pic_irq_is_spurious(uint8_t irq)
{
    uint16_t command_port;

    /* Only the lowest-priority line of each PIC can be spurious. */
    if (irq != 7 && irq != 15)
        return false;

    command_port = (irq == 7) ? PIC1_COMMAND : PIC2_COMMAND;

    /* A real interrupt has its bit set in the In-Service Register. */
    outb(command_port, PIC_CMD_READ_ISR);

    return (inb(command_port) & 0x80) == 0;
}

void pic_ack_spurious(uint8_t irq)
{
    /*
     * The master still believes IRQ 2 (the cascade) is in service
     * when the slave raises a spurious IRQ 15.
     */
    if (irq == 15)
        outb(PIC1_COMMAND, PIC_CMD_EOI);
}
