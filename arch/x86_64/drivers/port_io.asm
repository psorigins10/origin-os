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

global outb
global inb

;
; void outb(uint16_t port, uint8_t value)
;
; Writes one byte to an I/O port.
;
; x86-64 System V ABI:
;   DI  = port number
;   SIL = byte value
;
outb:
    mov dx, di
    mov al, sil
    out dx, al
    ret

;
; uint8_t inb(uint16_t port)
;
; Reads one byte from an I/O port.
;
; x86-64 System V ABI:
;   DI  = port number
;   AL  = returned byte
;
inb:
    mov dx, di
    xor rax, rax
    in al, dx
    ret