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

global idt_load
global idt_read

;
; void idt_load(const IDTR *idtr_pointer)
;
; Loads the Interrupt Descriptor Table Register (IDTR)
; from the caller-provided pseudo-descriptor.
;
; x86-64 System V ABI:
;   RDI = address of the IDTR pseudo-descriptor
;
idt_load:
    lidt [rdi]
    ret

;
; void idt_read(void *buffer)
;
; Stores the current IDTR contents in the caller-provided buffer.
;
; x86-64 System V ABI:
;   RDI = destination buffer address
;
idt_read:
    sidt [rdi]
    ret