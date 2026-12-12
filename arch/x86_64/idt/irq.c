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
#include <stddef.h>
#include <stdint.h>

#include "origin/arch/x86_64/idt/irq.h"
#include "origin/drivers/pic/pic.h"
#include "origin/log/log.h"

static origin_irq_handler_t irq_handlers[ORIGIN_PIC_IRQ_COUNT];
static volatile uint32_t irq_nesting;

bool irq_in_interrupt(void)
{
    return irq_nesting != 0;
}

bool irq_register(uint8_t irq, origin_irq_handler_t handler)
{
    if (irq >= ORIGIN_PIC_IRQ_COUNT || handler == NULL)
        return false;

    irq_handlers[irq] = handler;

    KLOG_INFO(IRQ, "IRQ %u handler registered and unmasked",
              (unsigned)irq);

    /* The line stays masked until a handler exists for it. */
    pic_unmask(irq);

    return true;
}

bool irq_dispatch(const ORIGIN_EXCEPTION_FRAME *frame)
{
    if (frame == NULL ||
        frame->vector < ORIGIN_PIC_VECTOR_BASE ||
        frame->vector >= ORIGIN_PIC_VECTOR_BASE + ORIGIN_PIC_IRQ_COUNT)
    {
        return false;
    }

    uint8_t irq = (uint8_t)(frame->vector - ORIGIN_PIC_VECTOR_BASE);

    /* Mark IRQ context first so logging from here is only queued. */
    ++irq_nesting;

    /* Spurious interrupts get no handler call and no normal EOI. */
    if (pic_irq_is_spurious(irq))
    {
        KLOG_WARN(IRQ, "spurious IRQ %u ignored", (unsigned)irq);
        pic_ack_spurious(irq);
        --irq_nesting;
        return true;
    }

    KLOG_TRACE(IRQ, "IRQ %u (vector %u)", (unsigned)irq,
               (unsigned)frame->vector);

    if (irq_handlers[irq] != NULL)
        irq_handlers[irq]();
    else
        KLOG_WARN(IRQ, "IRQ %u fired with no handler", (unsigned)irq);

    /* Without an EOI the PIC never delivers this line again. */
    pic_send_eoi(irq);

    --irq_nesting;

    return true;
}
