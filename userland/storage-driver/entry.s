| SPDX-License-Identifier: MIT
| Original public DEVICE ABI wrapper; header must be the first text bytes.
 .text
 .balign 4
 .globl _start
_start:
 .long -1
 .word 0
 .long strategy,interrupt
 .byte 1
 .ascii "FUMSCSI"
 .balign 2
strategy:
 move.l %a5,request_pointer
 rts
interrupt:
 movem.l %d1-%d7/%a0-%a6,-(%sp)
 move.l request_pointer,-(%sp)
 jsr storage_driver_request
 addq.l #4,%sp
 movem.l (%sp)+,%d1-%d7/%a0-%a6
 rts
 .bss
 .balign 4
request_pointer: .space 4
