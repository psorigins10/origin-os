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

global divide_error_handler
global double_fault_handler
global general_protection_handler
global page_fault_handler

extern exception_dispatcher

;
; #DE — Divide Error (Vector 0).
;
; The processor does not push an error code for this exception.
; Push a synthetic error code to normalize the exception frame.
;
divide_error_handler:
    push 0
    push 0
    jmp exception_common

;
; #DF — Double Fault (Vector 8).
;
; The processor pushes an error code for this exception.
; This handler currently uses an isolated halt path.
;
double_fault_handler:
    push 8
    cli

.df_halt:
    hlt
    jmp .df_halt

;
; Common exception entry path.
;
; Saves the general-purpose registers, constructs the frame
; expected by the C dispatcher, and restores the interrupted
; execution context if the dispatcher returns.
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
; #GP — General Protection Fault (Vector 13).
;
; The processor pushes an error code for this exception.
;
general_protection_handler:
    push 13
    jmp exception_common

;
; #PF — Page Fault (Vector 14).
;
; The processor pushes an error code for this exception.
;
page_fault_handler:
    push 14
    jmp exception_common