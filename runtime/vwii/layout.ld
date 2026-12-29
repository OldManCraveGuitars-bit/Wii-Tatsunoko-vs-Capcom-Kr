ENTRY(queue)
resume_copy = 0x805824f0;
SECTIONS {
    . = 0x80582848;
    .text : { *(.queue) *(.capture) *(.present) *(.text*) *(.rodata*) }
    .data : { *(.data*) *(.sdata*) *(.bss*) *(.sbss*) *(COMMON) }
    /DISCARD/ : { *(.comment*) *(.eh_frame*) }
}
