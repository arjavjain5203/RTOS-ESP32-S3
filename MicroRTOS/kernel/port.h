#ifndef MICRORTOS_PORT_H
#define MICRORTOS_PORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uintptr_t PortMask;

void *port_prepare_stack(void *base, size_t size, void (*entry)(void));
PortMask port_lock(void);
void port_unlock(PortMask mask);
void port_switch(PortMask mask);
_Noreturn void port_start(void *frame);
_Noreturn void port_panic(void);
_Noreturn void port_stack_fault(const void *frame);
void port_idle(void);

/* Enter with scheduler interrupts masked and the outgoing frame fully saved. */
void *kernel_switch(void *frame, bool tick);
uint32_t kernel_current_handle(void);
extern uintptr_t kernel_stack_floor;
extern uintptr_t kernel_stack_ceiling;

#endif
