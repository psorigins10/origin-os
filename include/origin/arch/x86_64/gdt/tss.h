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

#ifndef ORIGIN_ARCH_X86_64_TSS_H
#define ORIGIN_ARCH_X86_64_TSS_H

#include <stddef.h>
#include <stdint.h>

/*
 * x86-64 Task State Segment.
 *
 * The TSS provides stack pointers for privilege-level transitions,
 * dedicated Interrupt Stack Table (IST) stacks, and the I/O bitmap offset.
 *
 * The hardware-defined 64-bit TSS layout is exactly 104 bytes.
 * Packing is required to preserve the specified field offsets.
 */
typedef struct {
    uint32_t reserved0;   /* Offset 0x00: Reserved. */
    uint64_t rsp0;        /* Offset 0x04: Ring 0 stack pointer. */
    uint64_t rsp1;        /* Offset 0x0C: Ring 1 stack pointer. */
    uint64_t rsp2;        /* Offset 0x14: Ring 2 stack pointer. */
    uint64_t reserved1;   /* Offset 0x1C: Reserved. */

    uint64_t ist1;        /* Offset 0x24: Interrupt Stack Table entry 1. */
    uint64_t ist2;        /* Offset 0x2C: Interrupt Stack Table entry 2. */
    uint64_t ist3;        /* Offset 0x34: Interrupt Stack Table entry 3. */
    uint64_t ist4;        /* Offset 0x3C: Interrupt Stack Table entry 4. */
    uint64_t ist5;        /* Offset 0x44: Interrupt Stack Table entry 5. */
    uint64_t ist6;        /* Offset 0x4C: Interrupt Stack Table entry 6. */
    uint64_t ist7;        /* Offset 0x54: Interrupt Stack Table entry 7. */

    uint64_t reserved2;   /* Offset 0x5C: Reserved. */
    uint16_t reserved3;   /* Offset 0x64: Reserved. */
    uint16_t iomap_base;  /* Offset 0x66: I/O permission bitmap offset. */
} __attribute__((packed)) ORIGIN_TSS;

/* Define a portable compile-time assertion for C and C++. */
#if defined(__cplusplus)
#define ORIGIN_STATIC_ASSERT(expr, msg) static_assert((expr), msg)
#else
#define ORIGIN_STATIC_ASSERT(expr, msg) _Static_assert((expr), msg)
#endif

/* Verify the hardware-defined TSS size and critical field offsets. */
ORIGIN_STATIC_ASSERT(sizeof(ORIGIN_TSS) == 104,
    "64-bit TSS must be 104 bytes");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_TSS, rsp0) == 4,
    "TSS rsp0 offset is incorrect");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_TSS, ist1) == 36,
    "TSS ist1 offset is incorrect");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_TSS, iomap_base) == 102,
    "TSS iomap_base offset is incorrect");

#endif