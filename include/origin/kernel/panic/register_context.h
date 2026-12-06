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

#ifndef REGISTER_CONTEXT_H
#define REGISTER_CONTEXT_H

#include <stddef.h>
#include <stdint.h>

/*
 * CPU register context definitions.
 *
 * These structures describe a register snapshot populated by assembly
 * code and consumed by the kernel's panic-reporting subsystem.
 *
 * A software-generated snapshot does not necessarily represent the CPU
 * state at the original fault. Exception entry handlers must preserve
 * the interrupted state before modifying registers.
 */

/*
 * General-purpose register state.
 *
 * Field ordering is part of the C/assembly interface. Assembly routines
 * must use the corresponding offsets when storing register values.
 */
typedef struct origin_general_purpose_registers {
    uint64_t RAX;   /* Accumulator register. */
    uint64_t RBX;   /* General-purpose register; callee-saved in SysV ABI. */
    uint64_t RCX;   /* General-purpose register; used by selected instructions. */
    uint64_t RDX;   /* Data register; also used by selected instructions. */
    uint64_t RSI;   /* Source index and function argument register. */
    uint64_t RDI;   /* Destination index and function argument register. */
    uint64_t RBP;   /* Commonly used as a stack-frame base pointer. */
    uint64_t R8;    /* Additional x86-64 general-purpose register. */
    uint64_t R9;    /* Additional x86-64 general-purpose register. */
    uint64_t R10;   /* Additional x86-64 general-purpose register. */
    uint64_t R11;   /* Additional x86-64 general-purpose register. */
    uint64_t R12;   /* Callee-saved general-purpose register. */
    uint64_t R13;   /* Callee-saved general-purpose register. */
    uint64_t R14;   /* Callee-saved general-purpose register. */
    uint64_t R15;   /* Callee-saved general-purpose register. */
} ORIGIN_GENERAL_PURPOSE_REGISTERS;

/*
 * Stack and execution state.
 *
 * The capture implementation must define the precise point at which
 * each value is sampled. Ordinary C execution may no longer have access
 * to the original pre-fault register state.
 */
typedef struct origin_stack_and_execution {
    uint64_t RSP;       /* Stack pointer value being reported. */
    uint64_t RIP;       /* Instruction pointer value being reported. */
    uint64_t RFLAGS;    /* Processor flags value being reported. */
} ORIGIN_STACK_AND_EXECUTION;

/*
 * Complete register context passed to the panic-reporting subsystem.
 *
 * exception_vector identifies the exception when the context originates
 * from a CPU exception handler.
 *
 * error_code contains the exception error code when applicable. The
 * assembly entry path must define a consistent representation for
 * exceptions that do not provide an error code.
 *
 * Software-triggered panic snapshots must not be interpreted as valid
 * exception metadata unless those fields were explicitly populated.
 */
typedef struct {
    ORIGIN_GENERAL_PURPOSE_REGISTERS general_purpose_registers;
    ORIGIN_STACK_AND_EXECUTION stack_and_execution;

    uint64_t exception_vector;
    uint64_t error_code;
} ORIGIN_REGISTER_CONTEXT;

/*
 * Compile-time layout verification.
 *
 * These assertions protect the interface between C structures and
 * assembly routines by detecting unexpected layout changes.
 */
#if defined(__cplusplus)

static_assert(
    sizeof(ORIGIN_REGISTER_CONTEXT) == 160,
    "Unexpected ORIGIN_REGISTER_CONTEXT size"
);

static_assert(
    offsetof(ORIGIN_REGISTER_CONTEXT, general_purpose_registers) == 0,
    "Unexpected general-purpose register offset"
);

static_assert(
    offsetof(ORIGIN_REGISTER_CONTEXT, stack_and_execution) == 120,
    "Unexpected stack/execution offset"
);

static_assert(
    offsetof(ORIGIN_REGISTER_CONTEXT, exception_vector) == 144,
    "Unexpected exception_vector offset"
);

static_assert(
    offsetof(ORIGIN_REGISTER_CONTEXT, error_code) == 152,
    "Unexpected error_code offset"
);

#else

_Static_assert(
    sizeof(ORIGIN_REGISTER_CONTEXT) == 160,
    "Unexpected ORIGIN_REGISTER_CONTEXT size"
);

_Static_assert(
    offsetof(ORIGIN_REGISTER_CONTEXT, general_purpose_registers) == 0,
    "Unexpected general-purpose register offset"
);

_Static_assert(
    offsetof(ORIGIN_REGISTER_CONTEXT, stack_and_execution) == 120,
    "Unexpected stack/execution offset"
);

_Static_assert(
    offsetof(ORIGIN_REGISTER_CONTEXT, exception_vector) == 144,
    "Unexpected exception_vector offset"
);

_Static_assert(
    offsetof(ORIGIN_REGISTER_CONTEXT, error_code) == 152,
    "Unexpected error_code offset"
);

#endif

/*
 * Captures the current CPU register state into the supplied context.
 *
 * @param context Destination structure for the register snapshot.
 */
void register_capture(ORIGIN_REGISTER_CONTEXT *context);

#endif