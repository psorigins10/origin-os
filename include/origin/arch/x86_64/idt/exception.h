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

#ifndef ORIGIN_ARCH_X86_64_IDT_EXCEPTION_H
#define ORIGIN_ARCH_X86_64_IDT_EXCEPTION_H

#include <stddef.h>
#include <stdint.h>

/* Define a compile-time assertion for C and C++. */
#ifdef __cplusplus
#define ORIGIN_STATIC_ASSERT(cond, msg) static_assert((cond), msg)
#else
#define ORIGIN_STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)
#endif

/*
 * x86-64 exception stack frame.
 *
 * The general-purpose registers are stored in the reverse order
 * of the assembly stub's push sequence.
 *
 * The vector and error code are normalized by the assembly stub.
 * RIP, CS, RFLAGS, RSP, and SS are pushed by the processor during
 * exception delivery. In 64-bit mode the processor always pushes RSP
 * and SS, even when no privilege-level change occurs.
 *
 * CR2 is not part of this frame. Page-fault handlers read it
 * directly when they need the faulting address.
 */
typedef struct {
    /* General-purpose registers. */
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t r11;
    uint64_t r10;
    uint64_t r9;
    uint64_t r8;
    uint64_t rdi;
    uint64_t rsi;
    uint64_t rbp;
    uint64_t rdx;
    uint64_t rcx;
    uint64_t rbx;
    uint64_t rax;

    /* Exception metadata supplied by the assembly stub. */
    uint64_t vector;
    uint64_t error_code;

    /* Processor-saved exception state. */
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
} ORIGIN_EXCEPTION_FRAME;

/* Verify the general-purpose register offsets. */
ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, r15) == 0,
    "r15 offset incorrect");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, rax) == 14 * 8,
    "rax offset incorrect");

/* Verify the exception metadata offsets. */
ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, vector) == 15 * 8,
    "vector offset incorrect");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, error_code) == 16 * 8,
    "error_code offset incorrect");

/* Verify the processor-saved state offsets. */
ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, rip) == 17 * 8,
    "rip offset incorrect");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, cs) == 18 * 8,
    "cs offset incorrect");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, rflags) == 19 * 8,
    "rflags offset incorrect");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, rsp) == 20 * 8,
    "rsp offset incorrect");

ORIGIN_STATIC_ASSERT(offsetof(ORIGIN_EXCEPTION_FRAME, ss) == 21 * 8,
    "ss offset incorrect");

/* Verify the complete exception frame size. */
ORIGIN_STATIC_ASSERT(sizeof(ORIGIN_EXCEPTION_FRAME) == 22 * 8,
    "exception frame size incorrect");

#endif