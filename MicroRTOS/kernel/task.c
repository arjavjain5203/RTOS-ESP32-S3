#include "task.h"

#include <stdatomic.h>

#define TASK_GUARD UINT32_C(0xb6e7c5a1)
#define HANDLE_GENERATION_MAX (UINT32_MAX >> 8)

static ReadyQueue ready;
static Task tasks[READY_CAPACITY + 1];
typedef struct {
    _Alignas(16) uint32_t guard[TASK_STACK_GUARD_SIZE / sizeof(uint32_t)];
    _Alignas(16) unsigned char data[TASK_STACK_SIZE];
} TaskStack;

static TaskStack stacks[READY_CAPACITY + 1];
static atomic_uint_least32_t ticks;
static ReadyId current;
static ReadyId retired = READY_NONE;
static bool initialized;
static bool started;

static void require(bool condition)
{
    if (!condition) {
        port_panic();
    }
}

static void make_ready(ReadyId id)
{
    tasks[id].state = TASK_READY;
    require(ready_push(&ready, id, tasks[id].priority));
}

static void check_stack(ReadyId id, const void *frame)
{
    uintptr_t address = (uintptr_t)frame;
    const TaskStack *stack = &stacks[id];
    require(address >= (uintptr_t)stack->data &&
            address < (uintptr_t)(stack->data + sizeof(stack->data)));
    for (size_t i = 0; i < sizeof(stack->guard) / sizeof(stack->guard[0]); ++i) {
        require(stack->guard[i] == TASK_GUARD);
    }
}

static void init_stack(ReadyId id, void (*entry)(void))
{
    TaskStack *stack = &stacks[id];
    for (size_t i = 0; i < sizeof(stack->guard) / sizeof(stack->guard[0]); ++i) {
        stack->guard[i] = TASK_GUARD;
    }
    tasks[id].frame = port_prepare_stack(stack->data, sizeof(stack->data), entry);
    check_stack(id, tasks[id].frame);
}

static ReadyId task_id(OS_Task handle)
{
    ReadyId id = (ReadyId)(handle & UINT32_C(0xff));
    if (id >= READY_CAPACITY || tasks[id].generation != (handle >> 8) ||
        tasks[id].state == TASK_FREE || tasks[id].state == TASK_RETIRED) {
        return READY_NONE;
    }
    return id;
}

static void idle(void)
{
    for (;;) {
        port_idle();
    }
}

static void task_entry(void)
{
    const Task *task = &tasks[current];
    OS_Task handle = (task->generation << 8) | current;
    task->entry(task->arg);
    (void)OS_DeleteTask(handle);
    port_panic();
}

static void pick_next(void)
{
    if (!ready_pop(&ready, &current)) {
        current = TASK_IDLE;
    }
    tasks[current].state = TASK_RUNNING;
    check_stack(current, tasks[current].frame);
}

void *kernel_switch(void *frame, bool tick)
{
    require(started);
    check_stack(current, frame);
    Task *outgoing = &tasks[current];
    outgoing->frame = frame;

    if (retired != READY_NONE) {
        tasks[retired].state = TASK_FREE;
        retired = READY_NONE;
    }

    if (tick) {
        uint32_t now = OS_GetTick() + UINT32_C(1);
        atomic_store_explicit(&ticks, now, memory_order_relaxed);
        for (ReadyId id = 0; id < READY_CAPACITY; ++id) {
            const Task *task = &tasks[id];
            if (task->state == TASK_BLOCKED &&
                (uint32_t)(now - task->deadline) < UINT32_C(0x80000000)) {
                make_ready(id);
            }
        }
    }

    if (current == TASK_IDLE) {
        outgoing->state = TASK_READY;
    } else if (outgoing->state == TASK_RUNNING) {
        make_ready(current);
    } else if (outgoing->state == TASK_RETIRED) {
        retired = current;
    }

    pick_next();
    return tasks[current].frame;
}

OS_Result OS_Init(void)
{
    PortMask mask = port_lock();
    if (initialized) {
        port_unlock(mask);
        return OS_STATE;
    }
    ready_init(&ready);
    init_stack(TASK_IDLE, idle);
    initialized = true;
    port_unlock(mask);
    return OS_OK;
}

OS_Result OS_CreateTask(OS_Entry entry, void *arg, uint8_t priority, OS_Task *out)
{
    if (entry == NULL || out == NULL || priority < READY_PRIORITY_MIN ||
        priority > READY_PRIORITY_MAX) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    if (!initialized) {
        port_unlock(mask);
        return OS_STATE;
    }
    for (ReadyId id = 0; id < READY_CAPACITY; ++id) {
        Task *task = &tasks[id];
        if (task->state != TASK_FREE || task->generation == HANDLE_GENERATION_MAX) {
            continue;
        }

        *task = (Task){
            .generation = task->generation + 1,
            .entry = entry,
            .arg = arg,
            .priority = priority,
            .base_priority = priority,
        };
        init_stack(id, task_entry);
        make_ready(id);
        *out = (task->generation << 8) | id;

        if (started && (current == TASK_IDLE || priority > tasks[current].priority)) {
            port_switch(mask);
        } else {
            port_unlock(mask);
        }
        return OS_OK;
    }
    port_unlock(mask);
    return OS_FULL;
}

OS_Result OS_Start(void)
{
    PortMask mask = port_lock();
    if (!initialized || started) {
        port_unlock(mask);
        return OS_STATE;
    }

    started = true;
    pick_next();
    port_start(tasks[current].frame);
}

uint32_t OS_GetTick(void)
{
    return atomic_load_explicit(&ticks, memory_order_relaxed);
}

void OS_Yield(void)
{
    PortMask mask = port_lock();
    if (started && current != TASK_IDLE) {
        port_switch(mask);
    } else {
        port_unlock(mask);
    }
}

OS_Result OS_Delay(uint32_t delay)
{
    if (delay > INT32_MAX) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    if (!started || current == TASK_IDLE) {
        port_unlock(mask);
        return OS_STATE;
    }

    if (delay != 0) {
        tasks[current].deadline = OS_GetTick() + delay;
        tasks[current].state = TASK_BLOCKED;
    }
    port_switch(mask);
    return OS_OK;
}

OS_Result OS_Suspend(OS_Task handle)
{
    PortMask mask = port_lock();
    ReadyId id = task_id(handle);
    if (id == READY_NONE) {
        port_unlock(mask);
        return OS_INVALID;
    }

    Task *task = &tasks[id];
    switch (task->state) {
    case TASK_READY:
        require(ready_remove(&ready, id));
        task->state = TASK_SUSPENDED;
        port_unlock(mask);
        return OS_OK;
    case TASK_RUNNING:
        task->state = TASK_SUSPENDED;
        port_switch(mask);
        return OS_OK;
    default:
        port_unlock(mask);
        return OS_STATE;
    }
}

OS_Result OS_Resume(OS_Task handle)
{
    PortMask mask = port_lock();
    ReadyId id = task_id(handle);
    if (id == READY_NONE) {
        port_unlock(mask);
        return OS_INVALID;
    }
    if (tasks[id].state != TASK_SUSPENDED) {
        port_unlock(mask);
        return OS_STATE;
    }

    make_ready(id);
    if (started && (current == TASK_IDLE || tasks[id].priority > tasks[current].priority)) {
        port_switch(mask);
    } else {
        port_unlock(mask);
    }
    return OS_OK;
}

OS_Result OS_DeleteTask(OS_Task handle)
{
    PortMask mask = port_lock();
    ReadyId id = task_id(handle);
    if (id == READY_NONE) {
        port_unlock(mask);
        return OS_INVALID;
    }

    Task *task = &tasks[id];
    switch (task->state) {
    case TASK_READY:
        require(ready_remove(&ready, id));
        break;
    case TASK_RUNNING:
        task->state = TASK_RETIRED;
        port_switch(mask);
        port_panic();
    case TASK_SUSPENDED:
        break;
    default:
        port_unlock(mask);
        return OS_STATE;
    }

    task->state = TASK_FREE;
    port_unlock(mask);
    return OS_OK;
}

#ifdef MICRORTOS_HOST_TEST
void test_set_tick(uint32_t tick)
{
    atomic_store_explicit(&ticks, tick, memory_order_relaxed);
}
#endif
