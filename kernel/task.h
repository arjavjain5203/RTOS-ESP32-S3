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

typedef enum {
    WAIT_NONE, WAIT_SEMAPHORE, WAIT_MUTEX, WAIT_SEND, WAIT_RECEIVE,
} WaitKind;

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
    WaitKind wait_kind;
    void *wait_object;
    const void *send_buffer;
    void *receive_buffer;
    OS_Result wait_result;
    OS_Mutex *held_mutex;
};

/* The caller holds the scheduler lock for these operations. */
Task *task_running(void);
Task *task_lookup(OS_Task handle);
OS_Task task_handle(const Task *task);
Task *task_find_waiter(WaitKind kind, const void *object);
OS_Result task_wait(PortMask mask, WaitKind kind, void *object, uint32_t timeout);
void task_wake(Task *task, OS_Result result);
void task_set_priority(Task *task, uint8_t priority);
void task_finish_call(PortMask mask);

void ipc_mutex_refresh(OS_Mutex *mutex);

#endif
