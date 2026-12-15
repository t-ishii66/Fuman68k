| Original MC68000 DOS-boundary task switch. No C activation is resumed on
| another task's stack: tasks_return finishes before SSP is replaced.
	.include "src/layout.inc"
	.text
	.align 2
	.globl task_switch_return
	.extern tasks_return

task_switch_return:
	| DOS node: previous.l,cookie.l,D1-D7/A0-A6,SR.w,PC.l = 70 bytes.
	| Mask before touching scheduler state; RTE restores selected saved SR.
	ori.w #0x0700,%sr
	move.l %d0,-(%sp)
	move.l %usp,%a0
	move.l %a0,-(%sp)
	| Canonical prefix: USP.l,D0.l, followed by the unchanged DOS node.
	move.l %sp,-(%sp)
	jsr tasks_return
	addq.l #4,%sp
	tst.l %d0
	bne task_switch_selected
	move.l %sp,%d0
 task_switch_selected:
	move.l %d0,%sp
	move.l (%sp)+,%a0
	move.l %a0,%usp
	move.l (%sp)+,%d0
	move.l (%sp)+,FUMAN_DOS_FRAME
	addq.l #4,%sp
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	rte

| Public IOCS TIMERDST registration, acquired exclusively and released only
| after our successful acquisition. The SDK ABI uses D0=6B,D1=prescale/count,
| A1=RTE handler (zero disables). Prescale7: 50us, count20: 1ms.
	.globl task_timer_start
	.globl task_timer_stop
	.globl task_timer_irq
	.extern tasks_return_irq

task_timer_start:
	move.w %sr,-(%sp)
	ori.w #0x0700,%sr
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	tst.l task_timer_owned
	bne task_timer_already_started
	moveq #0x6b,%d0
	move.l #0x0714,%d1
	lea task_timer_irq(%pc),%a1
	trap #15
	tst.l %d0
	bne task_timer_start_done
	move.l #1,task_timer_owned
	bra task_timer_start_done
task_timer_already_started:
	moveq #0,%d0
task_timer_start_done:
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	move.w (%sp)+,%sr
	rts

task_timer_stop:
	move.w %sr,-(%sp)
	ori.w #0x0700,%sr
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	tst.l task_timer_owned
	beq task_timer_not_started
	moveq #0x6b,%d0
	move.l #0x0714,%d1
	suba.l %a1,%a1
	trap #15
	tst.l %d0
	bne task_timer_stop_done
	clr.l task_timer_owned
	bra task_timer_stop_done
task_timer_not_started:
	moveq #0,%d0
task_timer_stop_done:
	movem.l (%sp)+,%d1-%d7/%a0-%a6
	move.w (%sp)+,%sr
	rts

| Standard MC68000 interrupt entry: SP points to SR.w,PC.l. No INDOS enter
| or leave occurs here. Timer bookkeeping must run even inside kernel/IOCS;
| the C callback alone decides whether this interrupted context can yield.
task_timer_irq:
	ori.w #0x0700,%sr
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	clr.l -(%sp)
	move.l FUMAN_DOS_FRAME,-(%sp)
	move.l %d0,-(%sp)
	move.l %usp,%a0
	move.l %a0,-(%sp)
	move.l %sp,-(%sp)
	jsr tasks_return_irq
	addq.l #4,%sp
	tst.l %d0
	bne task_switch_selected
	move.l %sp,%d0
	bra task_switch_selected

| Supervisor C cooperative safe point. The incoming JSR return PC plus this
| saved SR form the ordinary six-byte RTE frame; resumption consumes the JSR
| return address exactly as RTS would. No timer bookkeeping occurs here.
	.globl task_switch_cooperate
task_switch_cooperate:
	move.w %sr,-(%sp)
	ori.w #0x0700,%sr
	movem.l %d1-%d7/%a0-%a6,-(%sp)
	clr.l -(%sp)
	move.l FUMAN_DOS_FRAME,-(%sp)
	move.l %d0,-(%sp)
	move.l %usp,%a0
	move.l %a0,-(%sp)
	move.l %sp,-(%sp)
	jsr tasks_return
	addq.l #4,%sp
	tst.l %d0
	bne task_switch_selected
	move.l %sp,%d0
	bra task_switch_selected

	.bss
	.align 2
task_timer_owned:
	.space 4
