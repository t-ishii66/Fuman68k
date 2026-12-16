| Fuman68k stage 1. IPL-ROM loads sector 1 at $2000 and enters here.
	.include "src/layout.inc"
	.text
	.globl _start
_start:
	bra.s boot
	.space 62		| Reserve BPB area; mkxdf.py fills bytes 2..63.
boot:
	lea FUMAN_OS_STACK_TOP,%sp	| temporary stack above the full SYS read range
	| IPL 1.0 handoff observed with our probe: D1.b=$90 (FD0), $91 (FD1).
	| Keep only the device byte; add our supported 2HD read mode explicitly.
	moveq #0,%d0
	move.b %d1,%d0
	cmpi.w #0x90,%d0
	bcs unsupported
	cmpi.w #0x93,%d0
	bhi unsupported
	lsl.w #8,%d0
	ori.w #0x70,%d0
	move.w %d0,0x3000	| Fuman68k-owned stage-1 -> stage-2 handoff
	lea loading(%pc),%a1
	moveq #0x21,%d0	| IOCS _B_PRINT
	trap #15
	move.w 0x3000,%d1
	move.l #0x03000104,%d2	| FUMAN.SYS LBA 11..15
	move.l #5120,%d3
	lea 0x4000,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03010001,%d2	| FUMAN.SYS LBA 16..23
	move.l #8192,%d3
	lea 0x5400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03010101,%d2	| FUMAN.SYS LBA 24..31
	move.l #8192,%d3
	lea 0x7400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03020001,%d2	| FUMAN.SYS LBA 32..39
	move.l #8192,%d3
	lea 0x9400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03020101,%d2	| FUMAN.SYS LBA 40..47
	move.l #8192,%d3
	lea 0xb400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03030001,%d2	| FUMAN.SYS LBA 48..55
	move.l #8192,%d3
	lea 0xd400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03030101,%d2	| FUMAN.SYS LBA 56..63
	move.l #8192,%d3
	lea 0xf400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03040001,%d2	| FUMAN.SYS LBA 64..71
	move.l #8192,%d3
	lea 0x11400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03040101,%d2	| FUMAN.SYS LBA 72..79
	move.l #8192,%d3
	lea 0x13400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03050001,%d2	| FUMAN.SYS LBA 80..87
	move.l #8192,%d3
	lea 0x15400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03050101,%d2	| FUMAN.SYS LBA 88..95
	move.l #8192,%d3
	lea 0x17400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03060001,%d2	| FUMAN.SYS LBA 96..103
	move.l #8192,%d3
	lea 0x19400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03060101,%d2	| FUMAN.SYS LBA 104..111
	move.l #8192,%d3
	lea 0x1b400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03070001,%d2	| FUMAN.SYS LBA 112..119
	move.l #8192,%d3
	lea 0x1d400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03070101,%d2	| FUMAN.SYS LBA 120..127
	move.l #8192,%d3
	lea 0x1f400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03080001,%d2	| FUMAN.SYS LBA 128..135
	move.l #8192,%d3
	lea 0x21400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03080101,%d2	| FUMAN.SYS LBA 136..143
	move.l #8192,%d3
	lea 0x23400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	move.w 0x3000,%d1
	move.l #0x03090001,%d2	| FUMAN.SYS LBA 144..146
	move.l #3072,%d3
	lea 0x25400,%a1
	moveq #0x46,%d0
	trap #15
	andi.l #0xc0ffff00,%d0
	bne failed
	jmp 0x4000
unsupported:
	lea device_error(%pc),%a1
	bra report_error
failed:
	lea read_error(%pc),%a1
report_error:
	moveq #0x21,%d0
	trap #15
halt:
	bra.s halt
loading:
	.asciz "Fuman68k: loading stage 2...\r\n"
read_error:
	.asciz "Fuman68k: disk read failed\r\n"
device_error:
	.asciz "Fuman68k: unsupported boot device\r\n"
