| Independent MC68000 group-2 application faults. Bus/address frames are separate.
 .include "src/layout.inc"
 .include "src/cpu_error.inc"
 .text
 .globl cpu_illegal_handler
 .globl cpu_divide_handler
 .extern cpu_fault_choice
 .extern files_process_id
 .extern dos_intvcg
 .extern finish_x
 .extern console_print
cpu_illegal_handler:
 movem.l %d0-%d7/%a0-%a6,-(%sp)
 moveq #4,%d7
 bra cpu_fault_common
cpu_divide_handler:
 movem.l %d0-%d7/%a0-%a6,-(%sp)
 moveq #5,%d7
cpu_fault_common:
 | Only application RAM in the currently supported 2MiB window is recoverable.
 move.l 62(%sp),%d0
 cmpi.l #FUMAN_IMAGE_BASE,%d0
 bcs cpu_kernel_fault
 cmpi.l #0x200000,%d0
 bcc cpu_kernel_fault
 jsr files_process_id
 tst.l %d0
 beq cpu_kernel_fault
 clr.l FUMAN_DOS_FRAME
 moveq #0,%d0
 move.w 60(%sp),%d0
 move.l 62(%sp),-(%sp)
 move.l %d0,-(%sp)
 move.l %d7,-(%sp)
 jsr cpu_fault_choice
 lea 12(%sp),%sp
 move.l #0xfff2,-(%sp)
 jsr dos_intvcg
 addq.l #4,%sp
 tst.l %d0
 beq cpu_fault_abort_default
 lea process_error_return(%pc),%a0
 cmp.l %a0,%d0
 beq cpu_fault_abort_default
 move.l %d0,62(%sp)
 move.l #0x4000,(%sp) | public ILLEGAL/DIV0 Abort callback observation
 bra cpu_fault_resume
cpu_fault_resume:
 clr.l FUMAN_DOS_FRAME
 movem.l (%sp)+,%d0-%d7/%a0-%a6
 rte
cpu_fault_abort_default:
 move.l #CPU_FAULT_EXIT_STATUS,%d0
 bra finish_x
cpu_kernel_fault:
 move.l #-1,FUMAN_CPU_PROMPT
 pea kernel_fault_message(%pc)
 jsr console_print
 addq.l #4,%sp
cpu_fault_halt:
 bra cpu_fault_halt
 .globl process_error_return
process_error_return:
 move.w #CPU_FAULT_EXIT_STATUS,-(%sp)
 .globl process_error_return_exit
process_error_return_exit:
 .word 0xff4c
kernel_fault_message: .asciz "\r\nFuman68k: unrecoverable kernel CPU fault\r\n"
