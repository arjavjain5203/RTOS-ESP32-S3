    .section .text.start,"ax",@progbits
    .align 4
    .global _start
    .type _start,@function
_start:
    rsil    a2, 15
    movi    a2, 15
    wsr     a2, ps
    movi    a2, 0
    wsr     a2, intenable
    wsr     a2, cpenable
    rsync

    movi    a1, __boot_stack_top
    movi    a2, __bss_start
    movi    a3, __bss_end
    movi    a4, 0
1:
    beq     a2, a3, 2f
    s32i    a4, a2, 0
    addi    a2, a2, 4
    j       1b
2:
    movi    a2, vectors
    wsr     a2, vecbase
    rsync
    call0   board_main
    j       .
    .size _start, . - _start
