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

#ifndef ORIGIN_DRIVERS_PIC_PIC_H
#define ORIGIN_DRIVERS_PIC_PIC_H

#include <stdbool.h>
#include <stdint.h>

/*
 * First interrupt vector used by the remapped legacy PIC.
 *
 * IRQ 0-7 map to vectors 32-39 and IRQ 8-15 map to vectors 40-47,
 * which keeps them clear of the CPU exception vectors 0-31.
 */
#define ORIGIN_PIC_VECTOR_BASE 32U

/* Number of IRQ lines provided by the cascaded 8259 pair. */
#define ORIGIN_PIC_IRQ_COUNT 16U

/*
 * Remaps both PICs to vectors 32-47 and masks every IRQ line.
 * Individual lines are unmasked when a driver registers a handler.
 */
void pic_remap(void);

/* Masks (disables) one IRQ line. Out-of-range values are ignored. */
void pic_mask(uint8_t irq);

/*
 * Unmasks (enables) one IRQ line. Lines 8-15 sit behind the
 * cascade input (IRQ 2), which is unmasked automatically.
 */
void pic_unmask(uint8_t irq);

/* Acknowledges an IRQ. Must be called at the end of every handler. */
void pic_send_eoi(uint8_t irq);

/*
 * Returns true if an IRQ 7 or IRQ 15 is a spurious interrupt, meaning
 * the PIC raised it without a real device request behind it.
 */
bool pic_irq_is_spurious(uint8_t irq);

/*
 * Completes a spurious interrupt. A spurious IRQ 15 still needs an
 * EOI on the master PIC; a spurious IRQ 7 needs none.
 */
void pic_ack_spurious(uint8_t irq);

#endif
