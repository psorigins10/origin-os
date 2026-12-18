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

#ifndef ORIXIN_ARCH_X86_64_IDT_IRQ_H
#define ORIXIN_ARCH_X86_64_IDT_IRQ_H

#include <stdbool.h>
#include <stdint.h>

#include "orixin/arch/x86_64/idt/exception.h"

/* Signature of a hardware interrupt handler. */
typedef void (*orixin_irq_handler_t)(void);

/*
 * Registers a handler for a legacy IRQ line (0-15) and unmasks it.
 *
 * @return true on success, false if the line is out of range or the
 *         handler is NULL.
 */
bool irq_register(uint8_t irq, orixin_irq_handler_t handler);

/*
 * Dispatches a hardware interrupt described by an exception frame.
 *
 * Handles spurious interrupts, calls the registered handler and sends
 * the end-of-interrupt signal to the PIC.
 *
 * @return true if the frame was a hardware IRQ vector (32-47) and has
 *         been fully handled, false if it is some other vector.
 */
bool irq_dispatch(const ORIXIN_EXCEPTION_FRAME *frame);

#endif
