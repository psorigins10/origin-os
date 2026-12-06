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

global gdt_read

;
; void gdt_read(void *buffer)
;
; Stores the current Global Descriptor Table Register (GDTR)
; contents in the caller-provided 10-byte buffer.
;
; x86-64 System V ABI:
;   RDI = destination buffer address
;
gdt_read:
    sgdt [rdi]
    ret