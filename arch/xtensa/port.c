#include "board.h"
#include "frame.h"
#include "port.h"
#include "trace.h"

#include <xtensa/config/core-isa.h>

#ifndef __XTENSA_CALL0_ABI__
#error "The MicroRTOS context switch requires the Xtensa call0 ABI"
#endif

#define TIMER_BIT (UINT32_C(1) << BOARD_TIMER_INTERRUPT)
#define SWITCH_BIT (UINT32_C(1) << BOARD_SWITCH_INTERRUPT)

_Static_assert(XCHAL_INT23_LEVEL == 3 && XCHAL_INT29_LEVEL == 3,
               "scheduler vectors require level-three interrupts");
_Static_assert((XCHAL_INTTYPE_MASK_EXTERN_LEVEL & TIMER_BIT) != 0 &&
               (XCHAL_INTTYPE_MASK_SOFTWARE & SWITCH_BIT) != 0,
               "unexpected ESP32-S3 interrupt types");

_Noreturn void port_restore(void *frame);

void *port_prepare_stack(void *base, size_t size, void (*entry)(void))
{
    uintptr_t top = ((uintptr_t)base + size) & ~(uintptr_t)15;
    XtensaFrame *frame = (XtensaFrame *)(top - sizeof(*frame));
    *frame = (XtensaFrame){.a = {[1] = top}, .pc = (uintptr_t)entry};
    return frame;
}

PortMask port_lock(void)
{
    PortMask previous;
    __asm__ volatile ("rsil %0, 15" : "=a"(previous) :: "memory");
    return previous;
}

void port_unlock(PortMask mask)
{
    __asm__ volatile ("wsr %0, ps; rsync" :: "a"(mask) : "memory");
}

void port_switch(PortMask mask)
{
    if ((mask & 15) != 0) {
        port_panic();
    }

    /* WAITI lowers PS.INTLEVEL and waits atomically. Raising the software
       interrupt while masked prevents an API caller from sleeping past it. */
    __asm__ volatile ("wsr %0, intset; rsync; waiti 0" :: "a"(SWITCH_BIT) : "memory");
}

_Noreturn void port_start(void *frame)
{
    uint32_t enabled = SWITCH_BIT;
#ifndef MICRORTOS_COOPERATIVE
    board_timer_start();
    enabled |= TIMER_BIT;
#endif
    __asm__ volatile ("wsr %0, intclear; wsr %1, intenable; rsync"
                      :: "a"(SWITCH_BIT), "a"(enabled) : "memory");
    port_restore(frame);
}

#ifdef MICRORTOS_ENABLE_TRACE
static uint32_t read_cycles(void)
{
    uint32_t cycles;
    __asm__ volatile ("rsr %0, ccount" : "=a"(cycles) :: "memory");
    return cycles;
}
#endif

void *port_dispatch(void *frame, uint32_t pending)
{
    bool tick = (pending & TIMER_BIT) != 0;
    if (tick) {
        board_timer_ack();
    }
    if (pending & SWITCH_BIT) {
        __asm__ volatile ("wsr %0, intclear; rsync" :: "a"(SWITCH_BIT) : "memory");
    }
#ifdef MICRORTOS_ENABLE_TRACE
    OS_Task outgoing = kernel_current_handle();
    uint32_t begin = read_cycles();
    void *incoming_frame = kernel_switch(frame, tick);
    uint32_t cycles = read_cycles() - begin;
    PortSwitchRecord record = {
        .tick = OS_GetTick(),
        .outgoing = outgoing,
        .incoming = kernel_current_handle(),
        .saved_sp = ((const XtensaFrame *)frame)->a[1],
        .scheduler_cycles = cycles,
    };
    port_trace_append(&record);
    return incoming_frame;
#else
    return kernel_switch(frame, tick);
#endif
}

_Noreturn void port_panic(void)
{
    uintptr_t stack;
    __asm__ volatile ("rsil a2, 15; mov %0, a1" : "=a"(stack) :: "a2", "memory");
    board_fault(UINT32_MAX, (uintptr_t)__builtin_return_address(0), stack);
}

_Noreturn void port_stack_fault_at(uintptr_t sp, uintptr_t pc)
{
    board_fault(BOARD_FAULT_STACK, pc, sp);
}

_Noreturn void port_stack_fault(const void *frame)
{
    if (frame != NULL) {
        const XtensaFrame *saved = frame;
        port_stack_fault_at(saved->a[1], saved->pc);
    }

    uintptr_t stack;
    __asm__ volatile ("mov %0, a1" : "=a"(stack));
    port_stack_fault_at(stack, (uintptr_t)__builtin_return_address(0));
}

void port_idle(void)
{
    __asm__ volatile ("waiti 0" ::: "memory");
}
