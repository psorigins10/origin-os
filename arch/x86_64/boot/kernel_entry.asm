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
default rel

section .bss

; Reserve a 16 KiB bootstrap stack for kernel initialization.
align 16
stack_bottom:
    resb 16384
stack_top:

section .text

global kernel_entry
extern gdt_init
extern kernel_main

; Kernel entry point.
;
; Establishes the bootstrap stack, initializes the GDT and TSS,
; and transfers execution to the C kernel entry point.
;
; The bootloader-provided BootInfo pointer arrives in RDI according
; to the x86-64 System V ABI.
kernel_entry:
    ; Disable maskable interrupts during early initialization.
    cli

    ; Establish a known stack and frame-pointer state.
    lea rsp, [stack_top]
    xor rbp, rbp

    ; Preserve the BootInfo pointer across the GDT initialization call.
    sub rsp, 16
    mov [rsp], rdi

    ; Initialize the Global Descriptor Table and Task State Segment.
    call gdt_init

    ; Restore BootInfo as the first argument to kernel_main.
    mov rdi, [rsp]
    add rsp, 16

    ; Transfer control to the main kernel initialization routine.
    call kernel_main

.hang:
    ; Halt safely if kernel_main unexpectedly returns.
    cli
    hlt
    jmp .hang