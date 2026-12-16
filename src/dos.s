| Original DOS bridge, with user/supervisor arguments and stacked EXEC calls.
	.include "src/layout.inc"
	.text
	.globl dos_handler
	.extern process_error_return_exit
	.extern finish_x
	.extern console_putchar
	.extern dos_breakck
	.extern dos_legacy_read
	.extern dos_cominp
	.extern dos_comout
	.extern dos_prnout
	.extern dos_legacy_putchar
	.extern dos_legacy_print
	.extern dos_legacy_gets
	.extern dos_legacy_getss
	.extern dos_fatchk
	.extern dos_legacy_keysns
	.extern dos_legacy_consns
	.extern dos_prnsns
	.extern dos_keyctrl
	.extern dos_fnckey
	.extern dos_hendsp
	.extern dos_assign
	.extern dos_conctrl
	.extern dos_cinsns
	.extern dos_coutsns
	.extern dos_kflush_input
	.extern dos_legacy_inpout
	.extern dos_pspset
	.extern dos_setpdb
	.extern dos_common
	.extern dos_malloc
	.extern dos_malloc2
	.extern dos_mfree
	.extern dos_smfree
	.extern dos_setblock
	.extern dos_create
	.extern dos_open
	.extern dos_close
	.extern dos_read
	.extern dos_seek
	.extern dos_files
	.extern dos_nfiles
	.extern dos_namests
	.extern dos_nameck
	.extern dos_getenv
	.extern dos_setenv
	.extern dos_mkdir
	.extern dos_rmdir
	.extern dos_chdir
	.extern dos_getdpb
	.extern dos_curdir
	.extern dos_dskfre
	.extern dos_drvctrl
	.extern dos_chgdrv
	.extern dos_curdrv
	.extern dos_diskred
	.extern dos_diskwrt
	.extern dos_write
	.extern dos_fgets
	.extern dos_fputc
	.extern dos_fputs
	.extern dos_fgetc
	.extern dos_dup
	.extern dos_dup2
	.extern dos_rename
	.extern dos_delete
	.extern dos_chmod
	.extern dos_getdate
	.extern dos_gettime
	.extern dos_settim2
	.extern dos_settime
	.extern dos_setdate
	.extern dos_gettim2
	.extern dos_fflush
	.extern files_process_finish
	.extern dos_filedate
	.extern files_process_id
	.extern dos_intvcg
	.extern dos_intvcs
	.extern dos_ioctrl
	.extern dos_ioctrl_set
	.extern fefunc_integer_stack
	.macro indos_event target
	movem.l %d0-%d7/%a0-%a6,-(%sp)
	lea 60(%sp),%a0
	move.l %d1,-(%sp)
	move.l %a0,-(%sp)
	jsr \target
	addq.l #8,%sp
	movem.l (%sp)+,%d0-%d7/%a0-%a6
	.endm
dos_handler:
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	clr.l -(%sp)	| own INDOS prior-level/command cookie
	move.l FUMAN_DOS_FRAME,-(%sp)	| linked previous invocation
	move.l %sp,FUMAN_DOS_FRAME
	lea FUMAN_DOS_SR_OFFSET(%sp),%a0	| 68000 exception frame: SR.w, PC.l
	move.l 2(%a0),%a1
	moveq #0,%d1
	move.w (%a1),%d1
	cmpi.w #0xfee0,%d1
	beq fe_clmod_entry
	cmpi.w #0xfee1,%d1
	beq fe_clmod_entry
	cmpi.w #0xfee2,%d1
	beq fe_clmod_entry
	cmpi.w #0xfee4,%d1
	beq fe_clmod_entry
	cmpi.w #0xfee5,%d1
	beq fe_clmod_entry
	cmpi.w #0xff00,%d1
	bcs bad_fline
	addq.l #2,2(%a0)
	lea 6(%a0),%a2
	btst #5,(%a0)	| saved SR.S (bit 13), big-endian high byte
	bne arguments_ready
	move.l %usp,%a2
arguments_ready:
	| Our default stubs reenter the bridge with A6 as the original arguments.
	lea dos_default_stubs(%pc),%a0
	cmpa.l %a0,%a1
	bcs hook_dispatch
	lea dos_default_stubs_end(%pc),%a3
	cmpa.l %a3,%a1
	bcc hook_dispatch
	move.l %a1,%d0
	sub.l %a0,%d0
	andi.l #3,%d0
	bne hook_dispatch
	move.l FUMAN_DOS_SR_OFFSET-4(%sp),%a2	| own node+4 and saved A6 offset52
	tst.l (%sp)
	bne indos_default_alias
	indos_event indos_node_enter
	bra default_dispatch
indos_default_alias:
	indos_event indos_node_alias
	move.l (%sp),FUMAN_DOS_FRAME	| nonlocal READ/EXIT use outer caller state
	bra default_dispatch
hook_dispatch:
	indos_event indos_node_enter
	cmpi.w #0xfff6,%d1	| public special calls bypass mutable table entries
	beq default_dispatch
	cmpi.w #0xfff7,%d1
	beq default_dispatch
	move.l %d1,-(%sp)
	jsr dos_hook_target
	move.l (%sp)+,%d1
	cmpi.l #-1,%d0
	beq default_dispatch
	move.l %d0,%a3
	move.l %a2,%a6
	move.l %d1,%d0
	andi.l #255,%d0
	move.l %d0,%d1
	lsl.l #2,%d1
	jsr (%a3)
	bra return
default_dispatch:
	cmpi.w #0xfff8,%d1
	bcc background_task_call
	cmpi.w #0xff7f,%d1
	beq background_task_call
	cmpi.w #0xffaf,%d1
	beq background_task_call
	cmpi.w #0xfff5,%d1
	beq get_indos_view
	cmpi.w #0xff5f,%d1
	beq assign_directory
	cmpi.w #0xff8f,%d1
	beq assign_directory
	cmpi.w #0xff18,%d1
	beq conversion_row_control
	cmpi.w #0xff0f,%d1
	beq control_drive
	cmpi.w #0xff55,%d1
	beq common_control
	cmpi.w #0xff85,%d1
	beq common_control
	cmpi.w #0xff50,%d1
	beq select_process_database
	cmpi.w #0xff80,%d1
	beq select_process_database
	cmpi.w #0xff17,%d1
	beq check_file_chain
	cmpi.w #0xff1a,%d1
	beq read_line_no_break
	cmpi.w #0xff2f,%d1
	beq duplicate_standard
	cmpi.w #0xff08,%d1
	beq read_without_echo_break
	cmpi.w #0xff2b,%d1
	beq set_date_word
	cmpi.w #0xff2d,%d1
	beq set_time_word
	cmpi.w #0xff28,%d1
	beq set_time_binary
	cmpi.w #0xfff3,%d1
	beq raw_disk_read_call
	cmpi.w #0xfff4,%d1
	beq raw_disk_write_call
	cmpi.w #0xff27,%d1
	beq get_time_binary
	cmpi.w #0xff52,%d1
	beq set_environment
	cmpi.w #0xff82,%d1
	beq set_environment
	cmpi.w #0xff53,%d1
	beq get_environment
	cmpi.w #0xff83,%d1
	beq get_environment
	cmpi.w #0xff29,%d1
	beq expand_file_status
	cmpi.w #0xff37,%d1
	beq expand_file_name
	cmpi.w #0xfff7,%d1
	beq bus_error_probe
	cmpi.w #0xfff6,%d1
	beq supervisor_jsr
	cmpi.w #0xff24,%d1
	beq keyboard_control
	cmpi.w #0xff21,%d1
	beq function_keys
	cmpi.w #0xff22,%d1
	beq fep_not_installed
	cmpi.w #0xff20,%d1
	beq switch_privilege
	cmpi.w #0xff31,%d1
	beq keep_resident
	cmpi.w #0xff51,%d1
	beq get_process_database
	cmpi.w #0xff81,%d1
	beq get_process_database
	cmpi.w #0xff26,%d1
	beq set_process_database
	cmpi.w #0xff25,%d1
	beq set_process_vector
	cmpi.w #0xff35,%d1
	beq get_process_vector
	cmpi.w #0xff32,%d1
	beq get_drive_parameter_block
	cmpi.w #0xff33,%d1
	beq set_break_check
	cmpi.w #0xff34,%d1
	beq exchange_drives
	cmpi.w #0xff36,%d1
	beq disk_space
	cmpi.w #0xff2a,%d1
	beq get_date
	cmpi.w #0xff2c,%d1
	beq get_time
	cmpi.w #0xff0d,%d1
	beq flush_files
	cmpi.w #0xff1f,%d1
	beq close_process_files
	cmpi.w #0xff2e,%d1
	beq set_verify_mode
	cmpi.w #0xff54,%d1
	beq get_verify_mode
	cmpi.w #0xff84,%d1
	beq get_verify_mode
	cmpi.w #0xff4d,%d1
	beq get_child_result
	cmpi.w #0xff4b,%d1
	beq execute
	cmpi.w #0xff39,%d1
	beq make_directory
	cmpi.w #0xff3a,%d1
	beq remove_directory
	cmpi.w #0xff3b,%d1
	beq change_directory
	cmpi.w #0xff47,%d1
	beq current_directory
	cmpi.w #0xff44,%d1
	beq device_control
	cmpi.w #0xff56,%d1
	beq rename_file
	cmpi.w #0xff86,%d1
	beq rename_file
	cmpi.w #0xff41,%d1
	beq delete_file
	cmpi.w #0xff43,%d1
	beq file_attribute
	cmpi.w #0xff57,%d1
	beq file_timestamp
	cmpi.w #0xff87,%d1
	beq file_timestamp
	cmpi.w #0xff46,%d1
	beq replace_file
	cmpi.w #0xff45,%d1
	beq duplicate_file
	cmpi.w #0xff1c,%d1
	beq get_file_line
	cmpi.w #0xff1d,%d1
	beq put_file_char
	cmpi.w #0xff1e,%d1
	beq put_file_string
	cmpi.w #0xff1b,%d1
	beq get_file_char
	cmpi.w #0xff0e,%d1
	beq change_drive
	cmpi.w #0xff19,%d1
	beq current_drive
	cmpi.w #0xff4e,%d1
	beq find_first
	cmpi.w #0xff4f,%d1
	beq find_next
	cmpi.w #0xff8a,%d1
	beq make_temporary_file
	cmpi.w #0xff8b,%d1
	beq new_file
	cmpi.w #0xff5a,%d1
	beq make_temporary_file
	cmpi.w #0xff5c,%d1
	beq lock_file
	cmpi.w #0xff8c,%d1
	beq lock_file
	cmpi.w #0xff5b,%d1
	beq new_file
	cmpi.w #0xff3c,%d1
	beq create_file
	cmpi.w #0xff3d,%d1
	beq open_file
	cmpi.w #0xff3e,%d1
	beq close_file
	cmpi.w #0xff3f,%d1
	beq read_file
	cmpi.w #0xff40,%d1
	beq write_file
	cmpi.w #0xff42,%d1
	beq seek_file
	cmpi.w #0xff00,%d1	| _EXIT
	beq exit_zero
	cmpi.w #0xff01,%d1	| _GETCHAR
	beq read_echo
	cmpi.w #0xff02,%d1	| _PUTCHAR (word)
	beq write_char
	cmpi.w #0xff03,%d1	| _COMINP
	beq read_aux_char
	cmpi.w #0xff04,%d1	| _COMOUT (word)
	beq write_aux_char
	cmpi.w #0xff05,%d1	| _PRNOUT (word)
	beq write_prn_char
	cmpi.w #0xff06,%d1	| _INPOUT (word, low byte selects operation)
	beq in_out
	cmpi.w #0xff07,%d1	| _INKEY
	beq read_raw
	cmpi.w #0xff48,%d1	| _MALLOC
	beq allocate
	cmpi.w #0xff58,%d1	| _MALLOC2: mode.w, length.l
	beq allocate_method
	cmpi.w #0xff88,%d1
	beq allocate_method
	cmpi.w #0xff7d,%d1	| _S_MALLOC always uses the main manager
	beq allocate_system
	cmpi.w #0xffad,%d1
	beq allocate_system
	cmpi.w #0xff7e,%d1	| _S_MFREE: selected own main-manager block
	beq release_system
	cmpi.w #0xffae,%d1
	beq release_system
	cmpi.w #0xff49,%d1	| _MFREE
	beq release
	cmpi.w #0xff4a,%d1	| _SETBLOCK
	beq resize
	cmpi.w #0xff30,%d1	| _VERNUM
	beq version
	cmpi.w #0xff09,%d1	| _PRINT
	beq print_string
	cmpi.w #0xff0a,%d1	| _GETS (max, length, data + NUL)
	beq read_line
	cmpi.w #0xff0b,%d1	| _KEYSNS
	beq key_sense
	cmpi.w #0xff0c,%d1	| _KFLUSH
	beq flush_input
	cmpi.w #0xff10,%d1	| _CONSNS
	beq output_sense
	cmpi.w #0xff11,%d1	| _PRNSNS
	beq printer_sense
	cmpi.w #0xff12,%d1	| _CINSNS
	beq aux_input_sense
	cmpi.w #0xff23,%d1	| _CONCTRL
	beq control_console
	cmpi.w #0xff13,%d1	| _COUTSNS
	beq aux_output_sense
	cmpi.w #0xff4c,%d1	| _EXIT2
	beq exit_game
	.weak device_runtime_unsupported
	move.l #device_runtime_unsupported,%d0
	beq unsupported_dos_return
	move.l %d1,-(%sp)
	jsr device_runtime_unsupported
	addq.l #4,%sp
unsupported_dos_return:
	moveq #-1,%d0	| unsupported call
	bra return
| KNJCTRL without an installed FEP ignores the long argument block. A public
| DOS hook is dispatched before this default, so a resident FEP can replace it.
background_task_call:
	cmpi.w #0xfffd,%d1
	beq background_task_arguments	| Keep clock IRQs alive during payload copies.
	ori.w #0x0700,%sr	| Publish waits and their canonical frames atomically.
background_task_arguments:
	move.l %sp,%a0
	move.l %a0,-(%sp)
	move.l %a2,-(%sp)
	move.l %d1,-(%sp)
	jsr dos_tasks
	lea 12(%sp),%sp
	bra return
get_indos_view:
	jsr dos_indosflg
	bra return
fep_not_installed:
	move.l %a2,-(%sp)
	jsr dos_fep_control
	addq.l #4,%sp
	bra return
| BUS_ERR validates width/alignment before touching either address. During
| the two accesses vector2 catches bus errors; our saved SP discards the CPU
| fault frame without inspecting it. The old vector is opaque and restored.
bus_error_probe:
	moveq #0,%d1
	move.w 8(%a2),%d1
	cmpi.w #1,%d1
	beq bus_arguments_valid
	cmpi.w #2,%d1
	beq bus_check_alignment
	cmpi.w #4,%d1
	bne bus_invalid
bus_check_alignment:
	move.l (%a2),%d0
	or.l 4(%a2),%d0
	btst #0,%d0
	bne bus_invalid
bus_arguments_valid:
	move.l (%a2),%a0
	move.l 4(%a2),%a1
	move.w %sr,-(%sp)
	ori.w #0x0700,%sr
	move.l 8,-(%sp)
	move.l #2,-(%sp)	| source fault result
	move.l %sp,bus_probe_stack
	lea bus_error_caught(%pc),%a3
	move.l %a3,8
	cmpi.w #1,%d1
	beq bus_byte
	cmpi.w #2,%d1
	beq bus_word
	move.l (%a0),%d0
	move.l #1,(%sp)
	move.l %d0,(%a1)
	bra bus_success
bus_word:
	move.w (%a0),%d0
	move.l #1,(%sp)
	move.w %d0,(%a1)
	bra bus_success
bus_byte:
	move.b (%a0),%d0
	move.l #1,(%sp)
	move.b %d0,(%a1)
bus_success:
	moveq #0,%d0
	bra bus_restore
bus_error_caught:
	move.l bus_probe_stack,%sp
	move.l (%sp),%d0
bus_restore:
	addq.l #4,%sp
	move.l (%sp)+,8
	clr.l bus_probe_stack
	move.w (%sp)+,%sr
	bra return
bus_invalid:
	moveq #-1,%d0
	bra return
| Preserve the public input GPRs before entering the caller-owned routine.
| Two pushed addresses allow an RTS transfer without borrowing a GPR.
supervisor_jsr:
	pea supervisor_jsr_return(%pc)
	move.l (%a2),-(%sp)
	movem.l 16(%sp),%d1-%d7/%a0-%a6
	rts
supervisor_jsr_return:
	indos_event indos_node_leave
	| The routine's GPR outputs are returned, rather than the input snapshot.
	move.l %d0,-(%sp)
	move.l 4(%sp),FUMAN_DOS_FRAME
	move.l (%sp)+,%d0
	lea FUMAN_DOS_SR_OFFSET(%sp),%sp
	rte
| SUPER switches the saved mode and moves our entire node to the requested
| SSP. Only our own register/CPU frame is copied; opaque caller tokens are not read.
switch_privilege:
	move.l (%a2),%d0
	beq enter_supervisor
	move.l %d0,%a1
	andi.w #0xdfff,FUMAN_DOS_SR_OFFSET(%sp)
	moveq #0,%d0	| public return is unspecified for nonzero STACK
	bra relocate_dos_node
enter_supervisor:
	btst #5,FUMAN_DOS_SR_OFFSET(%sp)
	bne already_supervisor
	move.l %usp,%a1
	lea FUMAN_DOS_FRAME_BYTES(%sp),%a0
	move.l %a0,%d0	| previous SSP, before this exception
	ori.w #0x2000,FUMAN_DOS_SR_OFFSET(%sp)
relocate_dos_node:
	lea -FUMAN_DOS_FRAME_BYTES(%a1),%a1
	move.l %a1,%a3
	move.l %sp,%a0
	cmpa.l %a0,%a1
	bls copy_dos_forward
	lea FUMAN_DOS_FRAME_BYTES(%a0),%a4
	cmpa.l %a4,%a1
	bcc copy_dos_forward
	lea FUMAN_DOS_FRAME_BYTES(%a0),%a0
	lea FUMAN_DOS_FRAME_BYTES(%a1),%a1
	move.w -(%a0),-(%a1)
	moveq #(FUMAN_DOS_FRAME_BYTES-2)/4-1,%d1
copy_dos_backward:
	move.l -(%a0),-(%a1)
	dbra %d1,copy_dos_backward
	bra dos_node_moved
copy_dos_forward:
	moveq #(FUMAN_DOS_FRAME_BYTES-2)/4-1,%d1
copy_dos_longs:
	move.l (%a0)+,(%a1)+
	dbra %d1,copy_dos_longs
	move.w (%a0),(%a1)
dos_node_moved:
	move.l %a3,%sp
	bra return
already_supervisor:
	moveq #-26,%d0
	bra return
common_control:
	moveq #0,%d0
	move.w (%a2),%d0
	cmpi.w #1,%d0
	bcs common_short_arguments
	cmpi.w #4,%d0
	bls common_long_arguments
common_short_arguments:
	clr.l -(%sp)
	clr.l -(%sp)
	clr.l -(%sp)
	bra common_arguments_ready
common_long_arguments:
	move.l 14(%a2),-(%sp)
	move.l 10(%a2),-(%sp)
	move.l 6(%a2),-(%sp)
common_arguments_ready:
	move.l 2(%a2),-(%sp)
	move.l %d0,-(%sp)
	jsr dos_common
	lea 20(%sp),%sp
	bra return
select_process_database:
	move.l (%a2),-(%sp)
	jsr dos_setpdb
	addq.l #4,%sp
	bra return
set_process_database:
	move.l %a2,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_pspset
	addq.l #8,%sp
	bra return
get_process_database:
	jsr files_process_id
	tst.l %d0
	beq return
	addi.l #16,%d0	| public PDB is image start-$F0, not the memory header
	bra return
get_process_vector:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_intvcg
	addq.l #4,%sp
	bra return
set_process_vector:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_intvcs
	addq.l #8,%sp
	bra return
set_environment:
	move.l 8(%a2),-(%sp)
	move.l 4(%a2),-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_setenv
	lea 12(%sp),%sp
	bra return
get_environment:
	move.l 8(%a2),-(%sp)
	move.l 4(%a2),-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_getenv
	lea 12(%sp),%sp
	bra return
expand_file_status:
	move.l 4(%a2),-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_namests
	addq.l #8,%sp
	bra return
expand_file_name:
	move.l 4(%a2),-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_nameck
	addq.l #8,%sp
	bra return
make_directory:
	move.l (%a2),-(%sp)
	jsr dos_mkdir
	addq.l #4,%sp
	bra return
remove_directory:
	move.l (%a2),-(%sp)
	jsr dos_rmdir
	addq.l #4,%sp
	bra return
change_directory:
	move.l (%a2),-(%sp)
	jsr dos_chdir
	addq.l #4,%sp
	bra return
get_drive_parameter_block:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_getdpb
	addq.l #8,%sp
	bra return
current_directory:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_curdir
	addq.l #8,%sp
	bra return
get_date:
	jsr dos_getdate
	bra return
raw_disk_read_call:
	moveq #0,%d6
	bra raw_disk_arguments
raw_disk_write_call:
	moveq #1,%d6
raw_disk_arguments:
	move.l (%a2),%d0
	bmi raw_disk_read_long
	moveq #0,%d1
	move.w 8(%a2),%d1
	move.l %d1,-(%sp)
	moveq #0,%d1
	move.w 6(%a2),%d1
	move.l %d1,-(%sp)
	bra raw_disk_read_common
raw_disk_read_long:
	andi.l #0x7fffffff,%d0
	move.l 10(%a2),-(%sp)
	move.l 6(%a2),-(%sp)
raw_disk_read_common:
	moveq #0,%d1
	move.w 4(%a2),%d1
	move.l %d1,-(%sp)
	move.l %d0,-(%sp)
	tst.l %d6
	bne raw_disk_write_dispatch
	jsr dos_diskred
	lea 16(%sp),%sp
	bra return
raw_disk_write_dispatch:
	jsr dos_diskwrt
	lea 16(%sp),%sp
	bra return
get_time_binary:
	jsr dos_gettim2
	bra return
set_time_binary:
	move.l (%a2),-(%sp)
	jsr dos_settim2
	addq.l #4,%sp
	bra return
set_time_word:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_settime
	addq.l #4,%sp
	bra return
set_date_word:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_setdate
	addq.l #4,%sp
	bra return
get_time:
	jsr dos_gettime
	bra return
close_process_files:
	jsr files_process_finish
	moveq #0,%d0
	bra return
flush_files:
	jsr dos_fflush
	bra return
disk_space:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_dskfre
	addq.l #8,%sp
	bra return
control_drive:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_drvctrl
	addq.l #4,%sp
	bra return
change_drive:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_chgdrv
	addq.l #4,%sp
	bra return
current_drive:
	jsr dos_curdrv
	bra return
device_control:
	cmpi.w #1,(%a2)
	beq device_control_set
	moveq #0,%d0
	move.w 2(%a2),%d0
	move.l %d0,-(%sp)
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_ioctrl
	addq.l #8,%sp
	bra return
device_control_set:
	moveq #0,%d0
	move.w 4(%a2),%d0
	move.l %d0,-(%sp)
	move.w 2(%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_ioctrl_set
	addq.l #8,%sp
	bra return
rename_file:
	move.l 4(%a2),-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_rename
	addq.l #8,%sp
	bra return
delete_file:
	move.l (%a2),-(%sp)
	jsr dos_delete
	addq.l #4,%sp
	bra return
file_attribute:
	moveq #0,%d0
	move.w 4(%a2),%d0
	move.l %d0,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_chmod
	addq.l #8,%sp
	bra return
file_timestamp:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_filedate
	addq.l #8,%sp
	bra return
duplicate_file:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_dup
	addq.l #4,%sp
	bra return
replace_file:
	moveq #0,%d0
	move.w 2(%a2),%d0
	move.l %d0,-(%sp)
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_dup2
	addq.l #8,%sp
	bra return
check_file_chain:
	move.l 4(%a2),%d0
	move.l #65536,%d1
	tst.l %d0
	bpl fatchk_arguments
	moveq #0,%d1
	move.w 8(%a2),%d1
fatchk_arguments:
	move.l %d1,-(%sp)
	move.l %d0,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_fatchk
	lea 12(%sp),%sp
	bra return
get_file_line:
	moveq #0,%d0
	move.w 4(%a2),%d0
	move.l %d0,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_fgets
	addq.l #8,%sp
	bra return
put_file_char:
	moveq #0,%d0
	move.w 2(%a2),%d0
	move.l %d0,-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_fputc
	addq.l #8,%sp
	bra return
put_file_string:
	moveq #0,%d0
	move.w 4(%a2),%d0
	move.l %d0,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_fputs
	addq.l #8,%sp
	bra return
get_file_char:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_fgetc
	addq.l #4,%sp
	bra return
find_first:
	moveq #0,%d0
	move.w 8(%a2),%d0
	move.l %d0,-(%sp)
	move.l 4(%a2),-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_files
	lea 12(%sp),%sp
	bra return
find_next:
	move.l (%a2),-(%sp)
	jsr dos_nfiles
	addq.l #4,%sp
	bra return
duplicate_standard:
	moveq #0,%d0
	move.w 2(%a2),%d0
	move.l %d0,-(%sp)
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_dup0
	addq.l #8,%sp
	bra return
lock_file:
	move.l 8(%a2),-(%sp)
	move.l 4(%a2),-(%sp)
	moveq #0,%d0
	move.w 2(%a2),%d0
	move.l %d0,-(%sp)
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_lock
	lea 16(%sp),%sp
	bra return
make_temporary_file:
	moveq #0,%d0
	move.w 4(%a2),%d0
	move.l %d0,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_maketmp
	addq.l #8,%sp
	bra return
new_file:
	moveq #0,%d0
	move.w 4(%a2),%d0
	move.l %d0,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_newfile
	addq.l #8,%sp
	bra return
create_file:
	moveq #0,%d0
	move.w 4(%a2),%d0
	move.l %d0,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_create
	addq.l #8,%sp
	bra return
open_file:
	moveq #0,%d0
	move.w 4(%a2),%d0
	move.l %d0,-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_open
	addq.l #8,%sp
	bra return
close_file:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_close
	addq.l #4,%sp
	bra return
read_file:
	move.l 6(%a2),-(%sp)
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_read
	lea 12(%sp),%sp
	bra return
write_file:
	move.l 6(%a2),-(%sp)
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_write
	lea 12(%sp),%sp
	bra return
seek_file:
	moveq #0,%d0
	move.w 6(%a2),%d0
	move.l %d0,-(%sp)
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_seek
	lea 12(%sp),%sp
	bra return
allocate:
	move.l (%a2),-(%sp)
	jsr dos_malloc
	addq.l #4,%sp
	bra return
allocate_method:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_malloc2
	addq.l #8,%sp
	bra return
allocate_system:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_smalloc
	addq.l #8,%sp
	bra return
release_system:
	move.l (%a2),-(%sp)
	jsr dos_smfree
	addq.l #4,%sp
	bra return
release:
	move.l (%a2),-(%sp)
	jsr dos_mfree
	addq.l #4,%sp
	bra return
resize:
	move.l 4(%a2),-(%sp)
	move.l (%a2),-(%sp)
	jsr dos_setblock
	addq.l #8,%sp
	bra return
version:
	move.l #0x36380302,%d0	| observed Human68k 3.02 interface value
	bra return
exchange_drives:
	moveq #0,%d0
	move.w 2(%a2),%d0
	move.l %d0,-(%sp)
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_drvxchg
	addq.l #8,%sp
	bra return
set_break_check:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_breakck
	addq.l #4,%sp
	bra return
read_echo:
	pea 1
	jsr dos_legacy_read
	addq.l #4,%sp
	bra return
read_raw:
	clr.l -(%sp)
	jsr dos_legacy_read
	addq.l #4,%sp
	bra return
read_without_echo_break:
	pea 2
	jsr dos_legacy_read
	addq.l #4,%sp
	bra return
write_char:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_legacy_putchar
	addq.l #4,%sp
	bra return
read_aux_char:
	jsr dos_cominp
	bra return
write_aux_char:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_comout
	addq.l #4,%sp
	bra return
write_prn_char:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_prnout
	addq.l #4,%sp
	bra return
read_line:
	move.l (%a2),-(%sp)
	jsr dos_legacy_gets
	addq.l #4,%sp
	bra return
read_line_no_break:
	move.l (%a2),-(%sp)
	jsr dos_legacy_getss
	addq.l #4,%sp
	bra return
key_sense:
	jsr dos_legacy_keysns
	bra return
keyboard_control:
	moveq #0,%d0
	move.w (%a2),%d0
	moveq #0,%d1
	cmpi.w #3,%d0
	beq keyboard_control_argument
	cmpi.w #4,%d0
	bne keyboard_control_ready
keyboard_control_argument:
	move.w 2(%a2),%d1
keyboard_control_ready:
	move.l %d1,-(%sp)
	move.l %d0,-(%sp)
	jsr dos_keyctrl
	addq.l #8,%sp
	bra return
assign_directory:
	moveq #0,%d0
	move.w (%a2),%d0
	moveq #0,%d1
	moveq #0,%d2
	tst.w %d0
	beq assign_directory_other
	cmpi.w #1,%d0
	bne assign_directory_arguments
	move.w 10(%a2),%d2
assign_directory_other:
	move.l 6(%a2),%d1
assign_directory_arguments:
	move.l %d2,-(%sp)
	move.l %d1,-(%sp)
	move.l 2(%a2),-(%sp)
	move.l %d0,-(%sp)
	jsr dos_assign
	lea 16(%sp),%sp
	bra return
conversion_row_control:
	moveq #0,%d0
	move.w (%a2),%d0
	moveq #0,%d1
	suba.l %a0,%a0
	cmpi.w #7,%d0
	beq conversion_row_position
	cmpi.w #1,%d0
	beq conversion_row_text
	cmpi.w #2,%d0
	beq conversion_row_text
	cmpi.w #5,%d0
	beq conversion_row_text
	cmpi.w #6,%d0
	beq conversion_row_text
	cmpi.w #9,%d0
	beq conversion_row_text
	cmpi.w #10,%d0
	bne conversion_row_arguments
conversion_row_text:
	move.l 4(%a2),%a0
conversion_row_position:
	move.w 2(%a2),%d1
conversion_row_arguments:
	move.l %a0,-(%sp)
	move.l %d1,-(%sp)
	move.l %d0,-(%sp)
	jsr dos_hendsp
	lea 12(%sp),%sp
	bra return
function_keys:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_fnckey
	addq.l #8,%sp
	bra return
control_console:
	moveq #0,%d0
	move.w (%a2),%d0
	moveq #0,%d1
	moveq #0,%d2
	cmpi.w #1,%d0
	beq control_console_string
	cmpi.w #14,%d0
	beq control_console_word
	cmpi.w #16,%d0
	beq control_console_word
	cmpi.w #15,%d0
	beq control_console_pair
	cmpi.w #13,%d0
	bhi control_console_ready
	cmpi.w #3,%d0
	beq control_console_pair
	cmpi.w #4,%d0
	beq control_console_ready
	cmpi.w #5,%d0
	beq control_console_ready
	bra control_console_word
control_console_string:
	move.l 2(%a2),%d1
	bra control_console_ready
control_console_pair:
	move.w 4(%a2),%d2
control_console_word:
	move.w 2(%a2),%d1
control_console_ready:
	move.l %d2,-(%sp)
	move.l %d1,-(%sp)
	move.l %d0,-(%sp)
	jsr dos_conctrl
	lea 12(%sp),%sp
	bra return
output_sense:
	jsr dos_legacy_consns
	bra return
printer_sense:
	jsr dos_prnsns
	bra return
aux_input_sense:
	jsr dos_cinsns
	bra return
aux_output_sense:
	jsr dos_coutsns
	bra return
flush_input:
	move.w (%a2),%d2
	cmpi.w #1,%d2
	beq flush_input_valid
	cmpi.w #6,%d2
	beq flush_input_valid
	cmpi.w #7,%d2
	beq flush_input_valid
	cmpi.w #8,%d2
	beq flush_input_valid
	cmpi.w #10,%d2
	beq flush_input_valid
	moveq #-1,%d0	| unmeasured unsupported mode guard
	bra return
flush_input_valid:
	jsr dos_kflush_input
	addq.l #2,%a2
	cmpi.w #1,%d2
	beq read_echo
	cmpi.w #6,%d2
	beq in_out
	cmpi.w #7,%d2
	beq read_raw
	cmpi.w #8,%d2
	beq read_without_echo_break
	bra read_line
in_out:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_legacy_inpout
	addq.l #4,%sp
	bra return
print_string:
	move.l (%a2),-(%sp)
	jsr dos_legacy_print
	addq.l #4,%sp
	bra return
keep_resident:
	move.l (%a2),-(%sp)
	jsr memory_prepare_keeppr
	addq.l #4,%sp
	tst.l %d0
	bmi return
	moveq #0,%d0
	move.w 4(%a2),%d0
	ori.l #0x10000,%d0
	bra normal_exit
exit_game:
	moveq #0,%d0
	move.w (%a2),%d0
	bra normal_exit
exit_zero:
	moveq #0,%d0
normal_exit:
	tst.l 0x3074	| A synchronous EXEC child must return to its parent.
	bne normal_exit_foreground
	tst.l tasks_enabled
	beq normal_exit_foreground
	move.l %d0,-(%sp)
	jsr task_current_id
	tst.l %d0
	beq normal_exit_main_task
	move.l %d0,-(%sp)
	jsr task_kill_request
	addq.l #8,%sp
	bra return
normal_exit_main_task:
	move.l (%sp)+,%d0
normal_exit_foreground:
	move.l FUMAN_DOS_FRAME,%d1
	beq normal_exit_frame
	move.l %d1,%sp	| default EXIT chain discards stub/hook stack frames
normal_exit_frame:
	move.l %d0,-(%sp)
	jsr exec_psp_exit
	tst.l %d0
	beq ordinary_process_exit
	move.l %d0,%a3
	move.l (%sp)+,%d0
	move.l %sp,%a0
	movea.l 8(%a3),%a1
	suba.l #FUMAN_DOS_FRAME_BYTES,%a1
	cmpa.l %a0,%a1
	bls selected_copy_forward
	lea FUMAN_DOS_FRAME_BYTES(%a0),%a0
	lea FUMAN_DOS_FRAME_BYTES(%a1),%a1
	moveq #FUMAN_DOS_FRAME_BYTES-1,%d1
selected_copy_backward_loop:
	move.b -(%a0),-(%a1)
	dbra %d1,selected_copy_backward_loop
	bra selected_frame_ready
selected_copy_forward:
	moveq #FUMAN_DOS_FRAME_BYTES-1,%d1
selected_copy_forward_loop:
	move.b (%a0)+,(%a1)+
	dbra %d1,selected_copy_forward_loop
selected_frame_ready:
	movea.l 4(%a3),%a0
	move.l %a0,%usp
	move.l 8(%a3),%sp
	suba.l #FUMAN_DOS_FRAME_BYTES,%sp
	move.l 12(%a3),%d1
	move.w %d1,FUMAN_DOS_SR_OFFSET(%sp)
	move.l (%a3),FUMAN_DOS_PC_OFFSET(%sp)
	bra return
ordinary_process_exit:
	move.l (%sp)+,%d0
	lea process_error_return_exit+2(%pc),%a0
	cmpa.l FUMAN_DOS_PC_OFFSET(%sp),%a0
	beq finish_x	| chaining to default error cleanup
	lea process_cancel_return_exit+2(%pc),%a0
	cmpa.l FUMAN_DOS_PC_OFFSET(%sp),%a0
	beq finish_x	| chaining to default Ctrl-C cleanup
	lea process_normal_return_exit+2(%pc),%a0
	cmpa.l FUMAN_DOS_PC_OFFSET(%sp),%a0
	beq finish_x	| explicit chaining to the saved default bridge
	move.l %d0,-(%sp)
	move.l #0xfff0,-(%sp)
	jsr dos_intvcg
	addq.l #4,%sp
	move.l %d0,-(%sp)	| C argument and root target save
	jsr exec_normal_exit
	tst.l %d0
	beq root_normal_target
	addq.l #4,%sp
	move.l (%sp)+,%d0
	bra finish_x	| child cleanup/parent CPU return delivers its callback
root_normal_target:
	move.l (%sp)+,%d0
	tst.l %d0
	beq normal_exit_default
	lea process_normal_return(%pc),%a0
	cmp.l %a0,%d0
	beq normal_exit_default
	move.l %d0,FUMAN_DOS_PC_OFFSET+4(%sp)	| own root policy has an OS-shell continuation
	move.l (%sp)+,%d0
	bra return
normal_exit_default:
	move.l (%sp)+,%d0
	bra finish_x
| Selected integer stack FE calls: no DOS hook/INDOS transition occurs.
| All GPRs, SP, linked frame and CCR bits except the selected carry are kept.
fe_clmod_entry:
	addq.l #2,2(%a0)
	lea 6(%a0),%a2
	btst #5,(%a0)
	bne fe_clmod_arguments
	move.l %usp,%a2
fe_clmod_arguments:
	move.l %d0,-(%sp)
	move.l %a2,-(%sp)
	move.l %d1,-(%sp)
	jsr fefunc_integer_stack
	addq.l #8,%sp
	tst.l %d0
	beq fe_clmod_clear_carry
	ori.w #1,FUMAN_DOS_SR_OFFSET+4(%sp)
	bra fe_clmod_return
fe_clmod_clear_carry:
	andi.w #0xfffe,FUMAN_DOS_SR_OFFSET+4(%sp)
fe_clmod_return:
	move.l (%sp)+,%d0
	move.l (%sp)+,FUMAN_DOS_FRAME
	addq.l #4,%sp
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rte
bad_fline:
	move.l #0x20000,%d0	| private fault; outside EXIT and KEEPPR status ranges
	bra finish_x
return:
	.weak device_runtime_initializing
	.weak device_runtime_dos_error
	move.l #device_runtime_initializing,%a0
	cmpa.l #0,%a0
	beq dos_error_diagnostic_done
	tst.l (%a0)
	beq dos_error_diagnostic_done
	move.l #device_runtime_dos_error,%a0
	cmpa.l #0,%a0
	beq dos_error_diagnostic_done
	move.l %d0,-(%sp)	| preserve the ABI result
	move.l %d0,-(%sp)	| error helper's second argument
	moveq #0,%d0
	move.b 15(%sp),%d0	| own INDOS cookie current_command, original node+7
	ori.w #0xff00,%d0
	move.l %d0,-(%sp)
	jsr (%a0)
	addq.l #8,%sp
	move.l (%sp)+,%d0
dos_error_diagnostic_done:
	indos_event indos_node_leave
	tst.l tasks_enabled
	beq background_disabled_return
	jmp task_switch_return
background_disabled_return:
	move.l (%sp)+,FUMAN_DOS_FRAME
	addq.l #4,%sp
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rte

set_verify_mode:
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_verify
	addq.l #4,%sp
	bra return
get_verify_mode:
	jsr dos_verifyg
	bra return
get_child_result:
	jsr dos_wait
	bra return
execute:
	move.l %sp,%a5	| callee-saved: this invocation's suspended DOS frame
	tst.l 0x3074
	bne exec_stack_ready
	jsr task_current_id
	tst.l %d0
	bne exec_stack_ready
	move.l 0x3010,%sp	| below saved root OS frame; nested calls keep private SSP
exec_stack_ready:
	move.w (%a2),%d0
	andi.w #255,%d0
	cmpi.w #4,%d0
	beq exec_address_only
	cmpi.w #5,%d0
	beq exec_module_name_only
	move.l 10(%a2),-(%sp)
	move.l 6(%a2),-(%sp)
	bra exec_push_name
exec_module_name_only:
	clr.l -(%sp)	| mode5 ABI ends atP1; never read nonexistentP2
	move.l 6(%a2),-(%sp)
	bra exec_push_name
exec_address_only:
	clr.l -(%sp)
	clr.l -(%sp)
exec_push_name:
	move.l 2(%a2),-(%sp)
	moveq #0,%d0
	move.w (%a2),%d0
	move.l %d0,-(%sp)
	jsr dos_exec
	move.l %a5,%sp
	bra return

| Public normal-return target usable from USER mode by JMP chaining.
	.globl process_normal_return
process_normal_return:
	move.w %d0,-(%sp)
process_normal_return_exit:
	.word 0xff4c

| Nonlocal cancellation from a C console helper; recover its saved DOS frame.
	.globl dos_cancel_frame
dos_cancel_frame:
	move.l FUMAN_DOS_FRAME,%d1
	beq finish_x
	move.l %d1,%sp
	indos_event indos_node_reselect
	move.l %d0,-(%sp)
	move.l #0xfff1,-(%sp)
	jsr dos_intvcg
	addq.l #4,%sp
	tst.l %d0
	beq cancel_default
	lea process_cancel_return(%pc),%a0
	cmp.l %a0,%d0
	beq cancel_default
	move.l %d0,FUMAN_DOS_PC_OFFSET+4(%sp)
	addq.l #4,%sp
	move.l #0x2000,%d0	| public GETCHAR Ctrl-C callback observation
	bra return
cancel_default:
	move.l (%sp)+,%d0
	bra finish_x
	.globl process_cancel_return
process_cancel_return:
	move.w #0x200,-(%sp)
process_cancel_return_exit:
	.word 0xff4c

| Management error Abort from DOS READ: retain the application mode and use
| the public error callback, while discarding the C helper's private frames.
 .extern process_error_return
 .globl dos_disk_abort
dos_disk_abort:
 move.l FUMAN_DOS_FRAME,%d1
 beq disk_abort_default
 move.l %d1,%sp
 indos_event indos_node_reselect
 move.l #0xfff2,-(%sp)
 jsr dos_intvcg
 addq.l #4,%sp
 tst.l %d0
 beq disk_abort_default
 lea process_error_return(%pc),%a0
 cmp.l %a0,%d0
 beq disk_abort_default
 move.l %d0,FUMAN_DOS_PC_OFFSET(%sp)
 move.l #0x4000,%d0
 bra return
disk_abort_default:
 move.l #1020,%d0
 bra finish_x

| Public CPU/IOCS vector RAM access. Assembly also defines selector zero precisely.
 .globl cpu_vector_get
cpu_vector_get:
 move.l 4(%sp),%d0
 lsl.l #2,%d0
 move.l %d0,%a0
 move.l (%a0),%d0
 rts
 .globl cpu_vector_set
cpu_vector_set:
 move.l 4(%sp),%d0
 lsl.l #2,%d0
 move.l %d0,%a0
 move.l (%a0),%d0
 move.l 8(%sp),(%a0)
 rts

| Independently generated default entries. No Human/ROM table data is copied.
 .balign 4
 .globl dos_default_stubs
dos_default_stubs:
 .set default_opcode,0xff00
 .rept 256
 .word default_opcode
 rts
 .set default_opcode,default_opcode+1
 .endr
dos_default_stubs_end:
 .if (dos_default_stubs_end-dos_default_stubs)!=1024
 .error "DOS default stub stride mismatch"
 .endif

| Self CPU register snapshot for the documented child PSP parent-USP field.
 .globl exec_parent_usp
exec_parent_usp:
 move.l %usp,%a0
 move.l %a0,%d0
 rts

| Own mutable RAM word kept with the flat kernel image (no data-page gap).
 .text
 .balign 4
bus_probe_stack: .long 0
