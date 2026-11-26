#ifndef MICRORTOS_TRACE_H
#define MICRORTOS_TRACE_H

#include "micrortos.h"

enum { PORT_TRACE_CAPACITY = 64 };

typedef struct {
    uint32_t tick;
    OS_Task outgoing;
    OS_Task incoming;
    uintptr_t saved_sp;
    uint32_t scheduler_cycles;
} PortSwitchRecord;

void port_trace_append(const PortSwitchRecord *record);
size_t port_trace_snapshot(PortSwitchRecord records[PORT_TRACE_CAPACITY]);

#endif
