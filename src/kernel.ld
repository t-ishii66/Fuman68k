/* Original bare-metal kernel layout, paired with layout.h/layout.inc. */
ENTRY(_start)
KERNEL_BASE = 0x4000;
KERNEL_LOAD_LIMIT = 0x26000;
KERNEL_LIMIT = 0x3c000;
PHDRS {
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}
SECTIONS {
    . = KERNEL_BASE;
    .text : { *(.text .text.*) } :text
    .rodata : { *(.rodata .rodata.*) } :text
    . = ALIGN(4);
    .data : { *(.data .data.* .sdata .sdata.*) } :data
    . = ALIGN(4);
    _edata = .;
    .bss (NOLOAD) : {
        __bss_start = .;
        *(.bss .bss.* .sbss .sbss.*)
        *(COMMON)
        . = ALIGN(4);
        _end = .;
    } :data
    /DISCARD/ : { *(.comment .note.GNU-stack) }
}
ASSERT(_start == KERNEL_BASE, "unexpected own entry")
ASSERT(_end <= KERNEL_LIMIT, "own kernel overlaps root buffer")

ASSERT(_edata <= KERNEL_LOAD_LIMIT, "own loaded kernel exceeds SYS read range")
ASSERT((__bss_start % 4) == 0 && (_end % 4) == 0, "unaligned BSS clear range")
