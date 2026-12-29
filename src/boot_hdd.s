| SPDX-License-Identifier: MIT
| Original SCSI-ID0 boot IPL. Firmware loads this 1KiB block at $2000.
| Fixed own HDS profile:512-byte sectors, volume at LBA64, FAT12/1024-byte.
 .text
 .globl _start
_start:
 bra.w relocate
relocate:
 movea.l #0x3e800,%sp
 lea _start(%pc),%a0
 movea.l #0x30000,%a1
 move.w #255,%d0
1:
 move.l (%a0)+,(%a1)+
 dbra %d0,1b
 jmp 0x30000+(begin-_start)
begin:
 lea starting(%pc),%a1
 bsr print
 | Capacity and own image identity must match before using fixed locations.
 moveq #0x25,%d1
 moveq #0,%d4
 movea.l #0x3f000,%a1
 move.l #0xf5,%d0
 trap #15
 tst.l %d0
 bne failed
 cmpi.l #32767,0x3f000
 bne failed
 cmpi.l #512,0x3f004
 bne failed
 moveq #0,%d2
 moveq #1,%d3
 movea.l #0x3f000,%a1
 bsr read
 tst.l %d0
 bne failed
 cmpi.l #0x58363853,0x3f000 | X68S
 bne failed
 cmpi.l #0x43534931,0x3f004 | CSI1
 bne failed
 cmpi.l #0x46554d41,0x3f010 | FUMA
 bne failed
 cmpi.l #0x4e424f54,0x3f014 | NBOT: own boot profile tag
 bne failed
 moveq #4,%d2
 moveq #1,%d3
 bsr read
 tst.l %d0
 bne failed
 cmpi.l #0x5836384b,0x3f000
 bne failed
 cmpi.l #0x02000020,0x3f018
 bne failed
 cmpi.l #1232,0x3f01c
 bne failed
 moveq #64,%d2
 moveq #2,%d3
 movea.l #0x2000,%a1
 bsr read
 tst.l %d0
 bne failed
 cmpi.l #0x46423031,0x2020 | Own FB01 startup entry marker.
 bne failed
 tst.b 0x200b | LE1024 byte sector; byte accesses avoid odd MC68000 words.
 bne failed
 cmpi.b #4,0x200c
 bne failed
 moveq #86,%d2 | SYS at volume LBA11, physicalLBA64+22.
 moveq #16,%d3 | 8KiB per bounded transport call.
 movea.l #0x4000,%a1
 moveq #16,%d7
load:
 bsr read
 tst.l %d0
 bne failed
 addi.l #16,%d2
 adda.l #8192,%a1
 dbra %d7,load
 move.w #0xa070,0x3000 | Own native-HDD handoff; never pretend an FD boot.
 jmp 0x4000
read:
 movem.l %d2-%d7/%a0-%a6,-(%sp)
 moveq #0x21,%d1
 moveq #0,%d4
 moveq #1,%d5
 move.l #0xf5,%d0
 trap #15
 movem.l (%sp)+,%d2-%d7/%a0-%a6
 rts
failed:
 lea failure(%pc),%a1
 bsr print
halt:
 bra.s halt
print:
 moveq #0x21,%d0
 trap #15
 rts
starting:
 .asciz "Fuman68k: SCSI HDD boot ID0\r\n"
failure:
 .asciz "Fuman68k: HDD boot profile or read error\r\n"
 .balign 2
 .space 1024-(.-_start)
