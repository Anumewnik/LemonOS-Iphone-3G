/* LemonOS Standard 4.2 — linker script (was missing in 4.1: without it the
 * build could not be linked at all).
 *
 * Memory layout (physical = virtual, identity mapped):
 *   0x00000000  exception vectors (copied there by start.S)
 *   0x00010000  kernel image  (this file)
 *   0x00300000  per-process workspace: counters, stacks, scratch (shared)
 *   0x00500000  640x480 RGB565 framebuffer
 */

ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = 0x00010000, LENGTH = 0x002F0000
}

SECTIONS
{
    .text : {
        KEEP(*(.text.start))
        *(.text .text.*)
        *(.rodata .rodata.*)
    } > RAM

    .data : {
        *(.data .data.*)
    } > RAM

    .bss (NOLOAD) : {
        __bss_start__ = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(8);
        __bss_end__ = .;
    } > RAM

    __end__ = .;

    ASSERT(__end__ <= 0x00300000, "kernel image overlaps the workspace at 0x300000")
}
