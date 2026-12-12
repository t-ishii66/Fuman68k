| Entirely own block driver descriptor. Public entries are absolute longs.
 .data
 .balign 4
 .globl fuman_block_header
fuman_block_header:
 .long -1
 .word 0
 .long fuman_block_strategy
 .long fuman_block_interrupt
 .byte 4
 .ascii "FUMANFD"
 .balign 4
block_request_pointer: .long 0
 .text
 .globl fuman_block_strategy,fuman_block_interrupt
fuman_block_strategy:
 move.l %a5,block_request_pointer
 rts
fuman_block_interrupt:
 movem.l %d1-%d7/%a0-%a6,-(%sp)
 move.l block_request_pointer,%d0
 clr.l block_request_pointer
 tst.l %d0
 beq no_request
 move.l %d0,-(%sp)
 jsr block_driver_request
 addq.l #4,%sp
 bra request_return
no_request:
 move.l #0x1003,%d0
request_return:
 movem.l (%sp)+,%d1-%d7/%a0-%a6
 rts
