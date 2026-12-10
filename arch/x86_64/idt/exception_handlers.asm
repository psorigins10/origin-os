;
; ORIGIN OS
; x86-64 Operating System
;
; Copyright (c) 2026 ORIGIN OS Contributors
;
; Author:     Parav Sharma (PSOrigins)
; Contact:    psorigins10@gmail.com
;
; Licensed under the Apache License, Version 2.0.
; See the LICENSE file in the project root for details.
;
; SPDX-License-Identifier: Apache-2.0
;

bits 64

section .text

extern exception_dispatcher

;
; ISR_NOERR vector [, public_name]
;
; Entry stub for a vector where the processor does NOT push an error code.
; A synthetic error code of 0 is pushed so every frame has the same layout.
; The optional second argument also exports a descriptive symbol name.
;
%macro ISR_NOERR 1-2
global isr_stub_%1
%if %0 > 1
global %2
%2:
%endif
isr_stub_%1:
    push 0                  ; synthetic error code
    push %1                 ; vector number
    jmp exception_common
%endmacro

;
; ISR_ERR vector [, public_name]
;
; Entry stub for a vector where the processor DOES push an error code.
; Only the vector number is pushed here.
;
%macro ISR_ERR 1-2
global isr_stub_%1
%if %0 > 1
global %2
%2:
%endif
isr_stub_%1:
    push %1                 ; vector number
    jmp exception_common
%endmacro

;
; IRQ_STUB irq
;
; Entry stub for a legacy PIC hardware interrupt. IRQ n is delivered
; on vector 32 + n after the PIC has been remapped. No error code is
; pushed by the processor, so a synthetic one is added.
;
%macro IRQ_STUB 1
global irq_stub_%1
irq_stub_%1:
    push 0                  ; synthetic error code
    push 32 + %1            ; vector number
    jmp exception_common
%endmacro

;
; CPU exceptions, vectors 0-31.
;
; Vectors with a processor-pushed error code: 8, 10, 11, 12, 13, 14,
; 17, 21, 29, 30. All other vectors push no error code.
;
ISR_NOERR  0, divide_error_handler          ; #DE
ISR_NOERR  1                                ; #DB
ISR_NOERR  2                                ; NMI
ISR_NOERR  3                                ; #BP
ISR_NOERR  4                                ; #OF
ISR_NOERR  5                                ; #BR
ISR_NOERR  6                                ; #UD
ISR_NOERR  7                                ; #NM
ISR_ERR    8, double_fault_handler          ; #DF (runs on IST1)
ISR_NOERR  9                                ; coprocessor overrun (legacy)
ISR_ERR   10                                ; #TS
ISR_ERR   11                                ; #NP
ISR_ERR   12                                ; #SS
ISR_ERR   13, general_protection_handler    ; #GP
ISR_ERR   14, page_fault_handler            ; #PF
ISR_NOERR 15                                ; reserved
ISR_NOERR 16                                ; #MF
ISR_ERR   17                                ; #AC
ISR_NOERR 18                                ; #MC
ISR_NOERR 19                                ; #XM / #XF
ISR_NOERR 20                                ; #VE
ISR_ERR   21                                ; #CP
ISR_NOERR 22                                ; reserved
ISR_NOERR 23                                ; reserved
ISR_NOERR 24                                ; reserved
ISR_NOERR 25                                ; reserved
ISR_NOERR 26                                ; reserved
ISR_NOERR 27                                ; reserved
ISR_NOERR 28                                ; #HV
ISR_ERR   29                                ; #VC
ISR_ERR   30                                ; #SX
ISR_NOERR 31                                ; reserved

;
; Hardware IRQs, vectors 32-47 (after PIC remap).
;
IRQ_STUB 0
IRQ_STUB 1
IRQ_STUB 2
IRQ_STUB 3
IRQ_STUB 4
IRQ_STUB 5
IRQ_STUB 6
IRQ_STUB 7
IRQ_STUB 8
IRQ_STUB 9
IRQ_STUB 10
IRQ_STUB 11
IRQ_STUB 12
IRQ_STUB 13
IRQ_STUB 14
IRQ_STUB 15

;
; Common interrupt entry path.
;
; Saves the general-purpose registers, constructs the frame
; expected by the C dispatcher, and restores the interrupted
; execution context if the dispatcher returns.
;
; Stack on entry (top first):
;   vector, error code, RIP, CS, RFLAGS, RSP, SS
;
exception_common:
    push rax
    push rbx
    push rcx
    push rdx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    ; Preserve the exception-frame address across the C call.
    mov r12, rsp
    mov rdi, r12

    ; Clear the direction flag before entering C code.
    cld

    ; Align the stack for the System V AMD64 calling convention.
    and rsp, -16
    call exception_dispatcher

    ; Restore the original exception-frame stack position.
    mov rsp, r12

    ; Restore the saved general-purpose registers.
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rdx
    pop rcx
    pop rbx
    pop rax

    ; Discard the normalized vector and error-code fields.
    add rsp, 16

    ; Restore the interrupted processor state.
    iretq

;
; Tables of stub addresses, indexed by vector (exceptions) or
; IRQ number (hardware interrupts). Used by idt_init().
;
section .rodata

global isr_stub_table
isr_stub_table:
    dq isr_stub_0,  isr_stub_1,  isr_stub_2,  isr_stub_3
    dq isr_stub_4,  isr_stub_5,  isr_stub_6,  isr_stub_7
    dq isr_stub_8,  isr_stub_9,  isr_stub_10, isr_stub_11
    dq isr_stub_12, isr_stub_13, isr_stub_14, isr_stub_15
    dq isr_stub_16, isr_stub_17, isr_stub_18, isr_stub_19
    dq isr_stub_20, isr_stub_21, isr_stub_22, isr_stub_23
    dq isr_stub_24, isr_stub_25, isr_stub_26, isr_stub_27
    dq isr_stub_28, isr_stub_29, isr_stub_30, isr_stub_31

global irq_stub_table
irq_stub_table:
    dq irq_stub_0,  irq_stub_1,  irq_stub_2,  irq_stub_3
    dq irq_stub_4,  irq_stub_5,  irq_stub_6,  irq_stub_7
    dq irq_stub_8,  irq_stub_9,  irq_stub_10, irq_stub_11
    dq irq_stub_12, irq_stub_13, irq_stub_14, irq_stub_15
