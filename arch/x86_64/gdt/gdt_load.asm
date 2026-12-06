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

global gdt_load
global tss_load
global tss_read

;
; void gdt_load(const void *gdt_pointer)
;
; Loads the Global Descriptor Table and reloads the
; kernel code and data segment selectors.
;
; x86-64 System V ABI:
;   RDI = address of the packed GDT descriptor
;
gdt_load:
    ; Load the GDT register from the supplied descriptor.
    lgdt [rdi]

    ; Reload CS using a far return.
    push qword 0x08
    lea rax, [rel .reload_cs]
    push rax
    retfq

.reload_cs:
    ; Reload the kernel data segment selectors.
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax

    ; Clear the FS and GS segment selectors.
    xor eax, eax
    mov fs, ax
    mov gs, ax

    ret

;
; void tss_load(uint16_t selector)
;
; Loads the Task Register with the supplied TSS selector.
;
; x86-64 System V ABI:
;   DI = TSS selector
;
tss_load:
    mov ax, di
    ltr ax
    ret

;
; uint16_t tss_read(void)
;
; Reads and returns the current Task Register selector.
;
; Return value:
;   AX = current TSS selector
;
tss_read:
    xor eax, eax
    str ax
    ret