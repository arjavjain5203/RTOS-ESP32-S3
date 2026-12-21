#include "trace.h"
#include "port.h"

static PortSwitchRecord trace[PORT_TRACE_CAPACITY];
static uint8_t next_record;
static uint8_t record_count;

void port_trace_append(const PortSwitchRecord *record)
{
    trace[next_record] = *record;
    next_record = (next_record + 1) % PORT_TRACE_CAPACITY;
    if (record_count < PORT_TRACE_CAPACITY) {
        ++record_count;
    }
}

size_t port_trace_snapshot(PortSwitchRecord records[PORT_TRACE_CAPACITY])
{
    PortMask mask = port_lock();
    size_t count = record_count;
    size_t oldest = (next_record + PORT_TRACE_CAPACITY - count) % PORT_TRACE_CAPACITY;
    for (size_t i = 0; i < count; ++i) {
        records[i] = trace[(oldest + i) % PORT_TRACE_CAPACITY];
    }
    port_unlock(mask);
    return count;
}
