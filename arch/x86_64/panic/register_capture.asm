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

global register_capture

;
; void register_capture(ORIGIN_REGISTER_CONTEXT *context)
;
; Captures a software snapshot of the current register state.
;
; x86-64 System V ABI:
;   RDI = pointer to ORIGIN_REGISTER_CONTEXT
;
; RDI contains the context pointer rather than the caller's
; original RDI value.
;
; Structure offsets:
;   RAX               0
;   RBX               8
;   RCX              16
;   RDX              24
;   RSI              32
;   RDI              40
;   RBP              48
;   R8               56
;   R9               64
;   R10              72
;   R11              80
;   R12              88
;   R13              96
;   R14             104
;   R15             112
;   RSP             120
;   RIP             128
;   RFLAGS          136
;   exception_vector 144
;   error_code       152
;
register_capture:
    ; Save all 15 general-purpose registers.
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    ; Recover the context pointer from the saved register area.
    ; Fifteen registers occupy 120 bytes; saved RDI is at offset 72.
    mov rdi, [rsp + 72]

    ; Copy the saved general-purpose registers into the context.
    mov rax, [rsp + 112]
    mov [rdi + 0], rax

    mov rax, [rsp + 104]
    mov [rdi + 8], rax

    mov rax, [rsp + 96]
    mov [rdi + 16], rax

    mov rax, [rsp + 88]
    mov [rdi + 24], rax

    mov rax, [rsp + 80]
    mov [rdi + 32], rax

    mov rax, [rsp + 72]
    mov [rdi + 40], rax

    mov rax, [rsp + 64]
    mov [rdi + 48], rax

    mov rax, [rsp + 56]
    mov [rdi + 56], rax

    mov rax, [rsp + 48]
    mov [rdi + 64], rax

    mov rax, [rsp + 40]
    mov [rdi + 72], rax

    mov rax, [rsp + 32]
    mov [rdi + 80], rax

    mov rax, [rsp + 24]
    mov [rdi + 88], rax

    mov rax, [rsp + 16]
    mov [rdi + 96], rax

    mov rax, [rsp + 8]
    mov [rdi + 104], rax

    mov rax, [rsp]
    mov [rdi + 112], rax

    ; Record RSP as it was at function entry.
    lea rax, [rsp + 120]
    mov [rdi + 120], rax

    ; The return address represents the caller's continuation point.
    mov rax, [rsp + 120]
    mov [rdi + 128], rax

    ; Capture the current RFLAGS value.
    pushfq
    pop rax
    mov [rdi + 136], rax

    ; Mark this snapshot as unrelated to a CPU exception frame.
    mov qword [rdi + 144], -1
    mov qword [rdi + 152], 0

    ; Restore the original general-purpose registers.
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax

    ret