/* ==========================================================================
 * LemonOS Standard 4.2 — boot code, exception vectors, mode switches
 * ========================================================================== */

    .section .text.start, "ax", %progbits
    .global _start

_start:
    /* Copy the exception vector table to address 0. */
    ldr r0, =vectors
    mov r1, #0
    mov r2, #16
1:  ldr r3, [r0], #4
    str r3, [r1], #4
    subs r2, r2, #1
    bne 1b

    /* One stack per processor mode. */
    ldr sp, =0x08000000          @ SVC
    cps #0x12                    @ IRQ mode
    ldr sp, =0x07000000
    cps #0x17                    @ ABT mode
    ldr sp, =0x06f00000
    cps #0x1b                    @ UND mode
    ldr sp, =0x06e00000
    cps #0x13                    @ back to SVC

    /* Zero the BSS. */
    ldr r0, =__bss_start__
    ldr r1, =__bss_end__
    mov r2, #0
2:  cmp r0, r1
    bhs 3f
    str r2, [r0], #4
    b 2b
3:
    bl kmain
halt:
    b halt

/* --------------------------------------------------------------------------
 * Exception vector table (copied to address 0 by _start).
 * Each entry is "ldr pc, [pc, #24]" which loads the address 32 bytes below.
 * -------------------------------------------------------------------------- */
    .align 4
vectors:
    ldr pc, [pc, #24]            @ reset
    ldr pc, [pc, #24]            @ undefined instruction
    ldr pc, [pc, #24]            @ software interrupt (svc)
    ldr pc, [pc, #24]            @ prefetch abort
    ldr pc, [pc, #24]            @ data abort
    ldr pc, [pc, #24]            @ reserved
    ldr pc, [pc, #24]            @ irq
    ldr pc, [pc, #24]            @ fiq
vec_addrs:
    .word _start, undef_handler, svc_handler, dummy, dabt_handler, dummy, irq_handler, dummy

dummy:
    ldr r0, =0x101f1000
    mov r1, #88                  @ 'X' — unexpected exception
    str r1, [r0]
dhalt:
    b dhalt

undef_handler:
    sub r0, lr, #4
    cps #0x13
    ldr sp, =0x08000000
    bl c_undef
4:  b 4b

dabt_handler:
    sub r0, lr, #8
    cps #0x13
    ldr sp, =0x08000000
    bl c_data_abort
5:  b 5b

/* --------------------------------------------------------------------------
 * int syscall(int num, int a, int b)
 * -------------------------------------------------------------------------- */
    .global syscall
syscall:
    svc #0
    bx lr

svc_handler:
    stmfd sp!, {r0-r12, lr}
    bl c_syscall
    str r0, [sp]
    ldmfd sp!, {r0-r12, pc}^

/* --------------------------------------------------------------------------
 * IRQ handler: builds a full user context on the IRQ stack, lets the C
 * scheduler pick the next process and returns its context pointer.
 * Context layout (low to high):  r13, r14, spsr, r1, r0..r12, pc
 * -------------------------------------------------------------------------- */
irq_handler:
    sub lr, lr, #4
    stmfd sp!, {r0-r12, lr}
    mrs r0, spsr
    mov r1, #0
    stmfd sp!, {r0, r1}
    stmfd sp, {r13, r14}^
    sub sp, sp, #8
    mov r0, sp
    bl c_irq_handler
    mov sp, r0
    ldmfd sp, {r13, r14}^
    add sp, sp, #8
    ldmfd sp!, {r0, r1}
    msr spsr_cxsf, r0
    ldmfd sp!, {r0-r12, pc}^

    .global resume_ctx
resume_ctx:                  @ r0 = saved context pointer
    mov sp, r0
    ldmfd sp, {r13, r14}^
    add sp, sp, #8
    ldmfd sp!, {r0, r1}
    msr spsr_cxsf, r0
    ldmfd sp!, {r0-r12, pc}^

    .global enter_user
enter_user:                  @ r0 = user stack top, r1 = entry point
    ldr sp, =0x08000000
    msr cpsr_c, #0x10
    mov sp, r0
    bx r1

    .global mmu_enable
mmu_enable:
    mcr p15, 0, r0, c2, c0, 0    @ TTBR0
    mov r0, #0
    mcr p15, 0, r0, c2, c0, 2    @ TTBR1
    mov r0, #7
    mcr p15, 0, r0, c3, c0, 0    @ DACR: all domains client
    mcr p15, 0, r0, c8, c7, 0    @ TLBIALL
    mcr p15, 0, r0, c7, c5, 0    @ ICIALLU
    mcr p15, 0, r0, c7, c6, 0    @ DCIMVAC-free: invalidate D-cache
    mcr p15, 0, r0, c7, c10, 4   @ DSB
    mrc p15, 0, r0, c1, c0, 0
    orr r0, r0, #1               @ M: MMU enable
    orr r0, r0, #4               @ C: data cache
    orr r0, r0, #0x1000          @ I: instruction cache
    mcr p15, 0, r0, c1, c0, 0
    mov r0, #0
    mcr p15, 0, r0, c7, c5, 4    @ ISB
    bx lr
