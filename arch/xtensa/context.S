#include "frame.h"

    .macro save_special register, offset
    rsr     a0, \register
    s32i    a0, a1, \offset
    .endm

    .macro restore_special register, offset
    l32i    a0, a1, \offset
    wsr     a0, \register
    .endm

    .text
    .align 4
    .global level3_interrupt
    .type level3_interrupt,@function
level3_interrupt:
    wsr     a0, excsave3
    movi    a0, kernel_stack_ceiling
    l32i    a0, a0, 0
    bltu    a0, a1, invalid_stack
    addi    a1, a1, -FRAME_SIZE
    movi    a0, kernel_stack_floor
    l32i    a0, a0, 0
    bltu    a1, a0, invalid_frame
    rsr     a0, excsave3
    s32i    a0, a1, FRAME_A0
    s32i    a2, a1, FRAME_A2
    s32i    a3, a1, FRAME_A3
    s32i    a4, a1, FRAME_A4
    s32i    a5, a1, FRAME_A5
    s32i    a6, a1, FRAME_A6
    s32i    a7, a1, FRAME_A7
    s32i    a8, a1, FRAME_A8
    s32i    a9, a1, FRAME_A9
    s32i    a10, a1, FRAME_A10
    s32i    a11, a1, FRAME_A11
    s32i    a12, a1, FRAME_A12
    s32i    a13, a1, FRAME_A13
    s32i    a14, a1, FRAME_A14
    s32i    a15, a1, FRAME_A15
    movi    a0, FRAME_SIZE
    add     a0, a1, a0
    s32i    a0, a1, FRAME_A1

    save_special epc3, FRAME_PC
    save_special eps3, FRAME_PS
    save_special sar, FRAME_SAR
    save_special lbeg, FRAME_LBEG
    save_special lend, FRAME_LEND
    save_special lcount, FRAME_LCOUNT
    save_special scompare1, FRAME_SCOMPARE1
    rur     a0, threadptr
    s32i    a0, a1, FRAME_THREADPTR
    save_special br, FRAME_BR
    save_special acclo, FRAME_ACCLO
    save_special acchi, FRAME_ACCHI
    save_special m0, FRAME_M0
    save_special m1, FRAME_M1
    save_special m2, FRAME_M2
    save_special m3, FRAME_M3

    movi    a0, 0
    wsr     a0, lcount
    rsync
    mov     a2, a1
    rsr     a3, interrupt
    movi    a1, __interrupt_stack_top
    call0   port_dispatch
    j       port_restore
invalid_frame:
    movi    a0, FRAME_SIZE
    add     a1, a1, a0
invalid_stack:
    mov     a2, a1
    rsr     a3, epc3
    movi    a1, __interrupt_stack_top
    call0   port_stack_fault_at
    j       .
    .size level3_interrupt, . - level3_interrupt

    .align 4
    .global port_restore
    .type port_restore,@function
port_restore:
    mov     a1, a2
    restore_special epc3, FRAME_PC
    restore_special eps3, FRAME_PS
    restore_special sar, FRAME_SAR
    restore_special lbeg, FRAME_LBEG
    restore_special lend, FRAME_LEND
    restore_special lcount, FRAME_LCOUNT
    restore_special scompare1, FRAME_SCOMPARE1
    l32i    a0, a1, FRAME_THREADPTR
    wur     a0, threadptr
    restore_special br, FRAME_BR
    restore_special acclo, FRAME_ACCLO
    restore_special acchi, FRAME_ACCHI
    restore_special m0, FRAME_M0
    restore_special m1, FRAME_M1
    restore_special m2, FRAME_M2
    restore_special m3, FRAME_M3
    l32i    a0, a1, FRAME_A0
    l32i    a2, a1, FRAME_A2
    l32i    a3, a1, FRAME_A3
    l32i    a4, a1, FRAME_A4
    l32i    a5, a1, FRAME_A5
    l32i    a6, a1, FRAME_A6
    l32i    a7, a1, FRAME_A7
    l32i    a8, a1, FRAME_A8
    l32i    a9, a1, FRAME_A9
    l32i    a10, a1, FRAME_A10
    l32i    a11, a1, FRAME_A11
    l32i    a12, a1, FRAME_A12
    l32i    a13, a1, FRAME_A13
    l32i    a14, a1, FRAME_A14
    l32i    a15, a1, FRAME_A15
    l32i    a1, a1, FRAME_A1
    rsync
    rfi     3
    .size port_restore, . - port_restore
