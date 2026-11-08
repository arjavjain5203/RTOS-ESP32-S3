#ifndef MICRORTOS_TASK_H
#define MICRORTOS_TASK_H

#include "micrortos.h"
#include "port.h"
#include "ready.h"

enum {
    TASK_IDLE = READY_CAPACITY,
    TASK_STACK_SIZE = 4096,
    TASK_STACK_GUARD_SIZE = 16,
};

typedef enum {
    TASK_FREE, TASK_READY, TASK_RUNNING, TASK_BLOCKED, TASK_SUSPENDED,
    TASK_RETIRED,
} TaskState;

typedef struct Task Task;
struct Task {
    void *frame;
    OS_Entry entry;
    void *arg;
    uint32_t generation;
    uint32_t deadline;
    TaskState state;
    uint8_t priority;
    uint8_t base_priority;
};

#endif
