ENTRY(_start)
SECTIONS {
    . = 0x10000;
    .text   : { *(.text*) }
    .rodata : { *(.rodata*) }
    . = 0x00400000;
    .data   : { *(.data*) }
    .bss    : { *(.bss*) *(COMMON) }
}