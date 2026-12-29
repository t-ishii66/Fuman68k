| Fuman68k stage 2 entry and IOCS adapter. Original code, no Human68k image.
	.include "src/layout.inc"
	.text
	.globl _start
	.globl write_disk
	.globl read_disk_device
	.globl write_disk_device
	.globl drive_status_device
	.globl ram_boot_copy
	.globl read_disk
	.globl run_x
	.globl finish_x
	.globl console_physical_print
	.globl console_getkey
	.globl console_peekkey
	.globl device_aux_input_sense
	.globl device_aux_getchar
	.globl device_aux_sense
	.globl device_prn_sense
	.globl device_aux_putchar
	.globl device_prn_putchar
	.globl console_physical_putchar
	.extern ram_boot_initialize
	.extern loader_main
	.extern shell_main
	.extern cpu_illegal_handler
	.extern cpu_divide_handler
	.extern process_error_return
	.extern dos_cancel_frame
	.extern dos_handler
	.extern memory_root_finish
	.extern files_initialize
	.extern files_finish
_start:
	.ifdef FUMAN_HDD_BOOT
	cmpi.w #0xa070,0x3000
	beq.s hdd_handoff_valid
	lea FUMAN_OS_STACK_TOP,%sp
	lea hdd_handoff_error(%pc),%a1
	moveq #0x21,%d0
	trap #15
hdd_handoff_halt:
	bra.s hdd_handoff_halt
hdd_handoff_error:
	.asciz "Fuman68k: HDD kernel requires native HDD boot; reset required\r\n"
	.balign 2
hdd_handoff_valid:
	.endif
	.ifdef IO_FAULT_PROBE
	clr.l 0x3080	| test-only one-shot disk fault countdown
	.endif
	lea FUMAN_OS_STACK_TOP,%sp	| OS stack defined by paired layout constants
	.globl bss_clear_begin,bss_clear_end
bss_clear_begin:
	lea __bss_start,%a0
	lea _end,%a1
bss_clear_loop:
	cmpa.l %a1,%a0
	bcc.s bss_clear_end
	clr.l (%a0)+
	bra.s bss_clear_loop
bss_clear_end:
	clr.l 0x3018	| last process result
	clr.l 0x301c	| completed executions
	clr.l 0x3074	| no suspended EXEC parent
	clr.l FUMAN_CPU_REJECT	| own CPU UI rejected-key count
	clr.l FUMAN_CPU_UI_ACTIVE
	clr.l FUMAN_CPU_PROMPT	| own CPU fault UI sequence
	clr.l FUMAN_DOS_FRAME	| no active DOS frame
	clr.l 0x3078	| initial empty environment
	clr.l 0x3064	| shell built-in activity, for read-only runtime diagnostics
	lea dos_handler(%pc),%a0
	move.l %a0,0x2c	| 68000 F-line exception vector
	lea cpu_illegal_handler(%pc),%a0
	move.l %a0,0x10	| documented MC68000 exception4
	lea cpu_divide_handler(%pc),%a0
	move.l %a0,0x14	| documented MC68000 exception5
	.ifdef FAT_WRITE_PROBE
	jsr fat_write_probe
	.endif
	.ifdef BLOCK_WRITE_PROBE
	jsr block_write_probe
	.endif
	jsr dos_vectors_initialize
	jsr files_initialize
	jsr exec_environment_begin
	jsr ram_boot_initialize
	.ifdef RW_FAULT_PROBE
	jsr rw_fault_probe
	.endif
	.ifdef WRITE_SESSION_PROBE
	jsr write_session_probe
	.endif
	clr.l -(%sp)	| initial autoboot uses the disk's selected filename
	jsr loader_main
	addq.l #4,%sp
	jsr shell_main
halt:
	bra.s halt

console_physical_print:
	move.l 4(%sp),%a1
	moveq #0x21,%d0
	trap #15
	rts

| Public Human68k DEVICE strategy/interrupt ABI. A5 points to the packet.
| Preserve every C callee register even if the driver clobbers scratch state.
	.globl device_strategy_interrupt
device_strategy_interrupt:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	move.l 64(%sp),%a0
	move.l 68(%sp),%a1
	move.l 72(%sp),%a5
	move.l %a1,-(%sp)
	move.l %a5,-(%sp)
	jsr (%a0)
	move.l (%sp)+,%a5
	move.l (%sp)+,%a0
	jsr (%a0)
	moveq #0,%d0
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rts
console_getkey:
	moveq #0,%d0
	trap #15
	rts
console_peekkey:
	moveq #1,%d0	| IOCS _B_KEYSNS, does not consume a buffered key
	trap #15
	rts
console_physical_putchar:
	move.l 4(%sp),%d1
	moveq #0x20,%d0	| IOCS _B_PUTC
	trap #15
	rts

| Public console IOCS adapter; preserve all C callee registers.
	.globl console_physical_control_iocs
console_physical_control_iocs:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	move.l 60(%sp),%d0
	move.l 64(%sp),%d1
	move.l 68(%sp),%d2
	move.l 72(%sp),%a1
	trap #15
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rts

| Public B_PUTMES physical row output; length is count minus one.
	.globl console_physical_putmes
console_physical_putmes:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	move.l 60(%sp),%d1
	move.l 64(%sp),%d2
	move.l 68(%sp),%d3
	move.l 72(%sp),%d4
	move.l 76(%sp),%a1
	moveq #0x2f,%d0
	trap #15
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rts

| Public B_CONSOL query: only documented D2 size is returned to C.
	.globl console_physical_region_size
console_physical_region_size:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	moveq #0x2e,%d0
	moveq #-1,%d1
	moveq #-1,%d2
	trap #15
	move.l %d2,%d0
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rts

| Public peripheral IOCS adapters. No ROM implementation is embedded.
device_aux_input_sense:
	moveq #-1,%d1
	moveq #0x33,%d0
	trap #15
	rts
device_aux_getchar:
	moveq #0x32,%d0
	trap #15
	andi.l #255,%d0
	rts
device_aux_sense:
	moveq #-1,%d1
	moveq #0x34,%d0
	trap #15
	rts
device_prn_sense:
	moveq #-1,%d1
	moveq #0x3d,%d0
	trap #15
	rts
device_aux_putchar:
	move.l 4(%sp),%d1
	andi.l #255,%d1
	moveq #0x35,%d0
	trap #15
	rts
device_prn_putchar:
	move.l 4(%sp),%d1
	andi.l #255,%d1
	moveq #0x3f,%d0
	trap #15
	rts

| Own bootstrap copy through the independently implemented BUS_ERR bridge.
ram_boot_copy:
	move.l 4(%sp),%a0
	move.l 8(%sp),%a1
	move.l 12(%sp),%d0
	move.w %d0,-(%sp)
	move.l %a1,-(%sp)
	move.l %a0,-(%sp)
	.word 0xfff7
	lea 10(%sp),%sp
	rts

| Public IOCS SCSI adapter. Target ID0, size code1 (512 bytes).
| int scsi_request(unsigned command, unsigned lba, unsigned count, void *buffer)
	.globl scsi_request
scsi_request:
	movem.l %d2-%d5/%a1,-(%sp)
	| Read the public IOCS F5 vector through B_LPEEK. B_INTVCS changes
	| vectors; passing -1 to it is not a read-only query.
	movea.l #0x7d4,%a1
	move.l #0x84,%d0
	trap #15
	andi.l #0x00ffffff,%d0
	cmpi.l #0xea0020,%d0
	bcs.w scsi_unavailable
	cmpi.l #0xea2000,%d0
	bcc.w scsi_unavailable
	tst.l scsi_initialized
	bne.s scsi_dispatch
	move.l 36(%sp),%a1
	moveq #0,%d1	| SDK public S_RESET: no defined return status
	moveq #0,%d4
	move.l #0xf5,%d0
	trap #15
	moveq #0x24,%d1	| establish readiness before the first data command
	moveq #0,%d4
	move.l #0xf5,%d0
	trap #15
	tst.l %d0
	bne.s scsi_return
	move.l #1,scsi_initialized
scsi_dispatch:
	move.l 24(%sp),%d1
	move.l 28(%sp),%d2
	move.l 32(%sp),%d3
	moveq #0,%d4
	moveq #1,%d5
	move.l 36(%sp),%a1
	move.l #0xf5,%d0
	trap #15
scsi_return:
	movem.l (%sp)+,%d2-%d5/%a1
	rts
scsi_unavailable:
	moveq #-15,%d0
	movem.l (%sp)+,%d2-%d5/%a1
	rts
	.bss
	.balign 4
scsi_initialized:
	.space 4
	.text

| int read_disk(unsigned long chs, unsigned long byte_count, void *destination)
read_disk:
	movem.l %d2-%d3/%a1,-(%sp)
	move.w 0x3000,%d1	| validated device inherited from stage 1
	move.l 16(%sp),%d2
	move.l 20(%sp),%d3
	move.l 24(%sp),%a1
	moveq #0x46,%d0
	trap #15
	movem.l (%sp)+,%d2-%d3/%a1
	rts

| Public IOCS _B_WRITE adapter, C ABI; D2/D3/A1 may be destroyed.
write_disk:
	movem.l %d2-%d3/%a1,-(%sp)
	move.w 0x3000,%d1
	move.l 16(%sp),%d2
	move.l 20(%sp),%d3
	move.l 24(%sp),%a1
	moveq #0x45,%d0
	trap #15
	tst.w disk_verify_setting
	beq write_disk_done
	move.l %d0,%d1
	andi.l #0xc0ffff00,%d1
	bne write_disk_done
	move.w 0x3000,%d1
	move.l 16(%sp),%d2
	move.l 20(%sp),%d3
	move.l 24(%sp),%a1
	moveq #0x41,%d0
	trap #15
	cmpi.l #-1,%d0
	beq write_disk_done
	andi.l #0xfffff7ff,%d0	| ST2.SH means compare equal, not an I/O error
write_disk_done:
	movem.l (%sp)+,%d2-%d3/%a1
	rts

| Explicit validated floppy device; C arguments are four 32-bit values.
read_disk_device:
	movem.l %d2-%d3/%a1,-(%sp)
	move.l 16(%sp),%d1
	move.l 20(%sp),%d2
	move.l 24(%sp),%d3
	move.l 28(%sp),%a1
	moveq #0x46,%d0
	trap #15
	movem.l (%sp)+,%d2-%d3/%a1
	rts
write_disk_device:
	movem.l %d2-%d3/%a1,-(%sp)
	move.l 16(%sp),%d1
	move.l 20(%sp),%d2
	move.l 24(%sp),%d3
	move.l 28(%sp),%a1
	moveq #0x45,%d0
	trap #15
	tst.w disk_verify_setting
	beq write_disk_device_done
	move.l %d0,%d1
	andi.l #0xc0ffff00,%d1
	bne write_disk_device_done
	move.l 16(%sp),%d1
	move.l 20(%sp),%d2
	move.l 24(%sp),%d3
	move.l 28(%sp),%a1
	moveq #0x41,%d0
	trap #15
	cmpi.l #-1,%d0
	beq write_disk_device_done
	andi.l #0xfffff7ff,%d0	| ST2.SH means compare equal, not an I/O error
write_disk_device_done:
	movem.l (%sp)+,%d2-%d3/%a1
	rts

| B_DRVCHK adapter; caller validates query/control mode, preserve saved D2.
drive_status_device:
	move.l %d2,-(%sp)
	move.l 8(%sp),%d1
	move.l 12(%sp),%d2
	moveq #0x4e,%d0
	trap #15
	andi.l #255,%d0
	move.l (%sp)+,%d2
	rts

| int run_x(void *psp, void *bss_end, void *cmdline, void *entry, unsigned stack_top)
| Top-level shell return. Child contexts are separately linked at $3074.
run_x:
	movem.l %d2-%d7/%a2-%a6,-(%sp)
	move.w %sr,-(%sp)
	move.l %sp,0x3010
	move.l %usp,%a5
	move.l %a5,0x3014
	moveq #0,%d0
	move.w (%sp),%d0
	move.l %d0,-(%sp)
	move.l 70(%sp),-(%sp)	| application SSP top; saved OS return stays at $3010
	move.l 58(%sp),-(%sp)
	jsr process_psp_save_context
	lea 12(%sp),%sp
	move.l 50(%sp),%a0
	move.l 54(%sp),%a1
	move.l 58(%sp),%a2
	move.l 0x3078,%a3	| public root environment
	move.l %a3,0x10(%a0)	| public PSP environment input
	move.l %a2,0x20(%a0)	| public PSP command input
	move.l %a1,0x38(%a0)	| public PSP initial image end
	lea process_normal_return(%pc),%a5
	move.l %a5,0x14(%a0)	| public default normal-return bridge
	lea process_cancel_return(%pc),%a5
	move.l %a5,0x18(%a0)	| public default Ctrl-C return bridge
	lea process_error_return(%pc),%a5
	move.l %a5,0x1c(%a0)	| public default error return bridge
	move.l 62(%sp),%a4
	move.l 66(%sp),%a5	| validated top of the reserved root stack pair
	move.l 70(%sp),%d0	| validated own boot policy: 0 SUP, 1 USER
	suba.l #4096,%a5
	move.l %a5,%usp	| user stack above process arena, below private SSP
	lea 4096(%a5),%sp	| supervisor stack, below the existing top-64KiB reserve
	tst.l %d0
	beq root_super_entry
	move.l %a4,-(%sp)
	clr.w -(%sp)
	rte
root_super_entry:
	jmp (%a4)

| Synchronous CON GETCHAR cancellation; use the normal ownership cleanup.
	.globl dos_console_break
dos_console_break:
	move.l #0x200,%d0
	bra dos_cancel_frame

| Non-local return from the DOS exception. D0 is the process result.
finish_x:
	move.l %d0,-(%sp)
	tst.l 0x3074
	bne finish_synchronous_process
	jsr tasks_abort_current
finish_synchronous_process:
	jsr indos_reset
	move.l (%sp)+,%d0
	clr.l FUMAN_DOS_FRAME
	tst.l 0x3074
	bne exec_finish
	move.l %d0,0x3018
	addq.l #1,0x301c
	move.l 0x3010,%sp
	move.l %d0,-(%sp)
	jsr exec_record_result
	jsr files_finish
	jsr memory_root_finish
	move.l (%sp)+,%d0
	move.l 0x3014,%a0
	move.l %a0,%usp
	move.w (%sp)+,%sr
	movem.l (%sp)+,%d2-%d7/%a2-%a6
	rts

| Suspend this invocation's C stack and enter a child using its private SSP/USP.
	.globl exec_run
exec_run:
	movem.l %d2-%d7/%a2-%a6,-(%sp)
	move.w %sr,-(%sp)
	move.l 54(%sp),%a6	| exec_context for this invocation
	move.l %sp,(%a6)
	move.l %usp,%a0
	move.l %a0,4(%a6)
	move.l 50(%sp),%a5
	move.l (%a5),%a0
	move.l 4(%a5),%a1
	move.l 8(%a5),%a2
	move.l 12(%a5),%a3
	move.l 16(%a5),%a4
	move.l 20(%a5),%d0
	move.l %d0,%a6
	move.l %a6,%usp
	move.l 24(%a5),%sp
	move.l %a4,-(%sp)
	clr.w -(%sp)
	rte
exec_finish:
	move.l 0x3074,%a0
	move.l 4(%a0),%a1
	move.l %a1,%usp
	move.l (%a0),%sp
	move.w (%sp)+,%sr
	movem.l (%sp)+,%d2-%d7/%a2-%a6
	rts

| IOCS documented RTC reads only; preserve C callee registers across the trap.
	.globl clock_date_bcd
	.globl clock_time_bcd
clock_date_bcd:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	moveq #0x54,%d0
	trap #15
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rts
clock_time_bcd:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	moveq #0x56,%d0
	trap #15
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rts

| Public IOCS binary-to-BCD conversion and RTC setting, after DOS validation.
	.globl clock_set_time_binary
clock_set_time_binary:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	move.l 60(%sp),%d1
	moveq #0x52,%d0
	trap #15
	move.l %d0,%d1
	moveq #0x53,%d0
	trap #15
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rts

| DATEBCD validates and computes weekday/leap counter before DATESET.
	.globl clock_set_date_binary
clock_set_date_binary:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	move.l 60(%sp),%d1
	moveq #0x50,%d0
	trap #15
	cmpi.l #-1,%d0
	beq.s clock_date_set_return
	move.l %d0,%d1
	moveq #0x51,%d0
	trap #15
	moveq #0,%d0
clock_date_set_return:
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rts
