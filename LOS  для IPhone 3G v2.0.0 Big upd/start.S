.global _start
_start:
    ldr r0, =vectors
    mov r1, #0
    mov r2, #16
1:  ldr r3, [r0], #4
    str r3, [r1], #4
    subs r2, r2, #1
    bne 1b
    ldr sp, =0x08000000
    cps #0x12
    ldr sp, =0x07000000
    cps #0x13
    bl kmain
halt: b halt

vectors:
    ldr pc, [pc, #24]
    ldr pc, [pc, #24]
    ldr pc, [pc, #24]
    ldr pc, [pc, #24]
    ldr pc, [pc, #24]
    ldr pc, [pc, #24]
    ldr pc, [pc, #24]
    ldr pc, [pc, #24]
vec_addrs:
    .word _start, dummy, svc_handler, dummy, dabt_handler, dummy, irq_handler, dummy

dummy:
    ldr r0, =0x101f1000
    mov r1, #33
    str r1, [r0]
dhalt: b dhalt

dabt_handler:
    sub r0, lr, #8
    cps #0x13
    ldr sp, =0x08000000
    bl c_data_abort
2:  b 2b

.global syscall
syscall:
    svc #0
    bx lr

svc_handler:
    stmfd sp!, {r0-r12, lr}
    bl c_syscall
    str r0, [sp]
    ldmfd sp!, {r0-r12, pc}^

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
resume_ctx:                  @ r0 = сохранённый контекст -> вернуться в него
    mov sp, r0
    ldmfd sp, {r13, r14}^
    add sp, sp, #8
    ldmfd sp!, {r0, r1}
    msr spsr_cxsf, r0
    ldmfd sp!, {r0-r12, pc}^

.global enter_user
enter_user:
    ldr sp, =0x08000000
    msr cpsr_c, #0x10
    mov sp, r0
    bx r1

.global mmu_enable
mmu_enable:
    mcr p15, 0, r0, c2, c0, 0
    mov r0, #0
    mcr p15, 0, r0, c2, c0, 2
    mov r0, #7
    mcr p15, 0, r0, c3, c0, 0
    mcr p15, 0, r0, c8, c7, 0
    mcr p15, 0, r0, c7, c5, 0
    mcr p15, 0, r0, c7, c6, 0
    mcr p15, 0, r0, c7, c10, 4
    mrc p15, 0, r0, c1, c0, 0
    orr r0, r0, #1
    orr r0, r0, #4
    orr r0, r0, #0x1000
    mcr p15, 0, r0, c1, c0, 0
    mcr p15, 0, r0, c7, c5, 4
    bx lr