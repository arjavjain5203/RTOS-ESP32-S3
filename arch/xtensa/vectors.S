#include <xtensa/config/core-isa.h>

    .section .vectors,"ax",@progbits
    .align 1024
    .global vectors
vectors:
    j       fatal_exception
    .org    0x40
    j       fatal_exception
    .org    0x80
    j       fatal_exception
    .org    0xc0
    j       fatal_exception
    .org    0x100
    j       fatal_exception
    .org    0x140
    j       fatal_exception

    .org    XCHAL_INTLEVEL2_VECOFS
    j       fatal_exception
    .org    XCHAL_INTLEVEL3_VECOFS
    j       level3_interrupt
    .org    XCHAL_INTLEVEL4_VECOFS
    j       fatal_exception
    .org    XCHAL_INTLEVEL5_VECOFS
    j       fatal_exception
    .org    XCHAL_DEBUG_VECOFS
    j       fatal_exception
    .org    XCHAL_NMI_VECOFS
    j       fatal_exception
    .org    XCHAL_KERNEL_VECOFS
    j       fatal_exception
    .org    XCHAL_USER_VECOFS
    j       fatal_exception
    .org    XCHAL_DOUBLEEXC_VECOFS
    j       fatal_exception

    .text
    .align 4
    .global fatal_exception
fatal_exception:
    rsil    a0, 15
    rsr     a2, exccause
    rsr     a3, epc1
    mov     a4, a1
    movi    a1, __interrupt_stack_top
    call0   board_fault
    j       .
