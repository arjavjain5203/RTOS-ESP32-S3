#include "task.h"

#include <stdatomic.h>

#define TASK_GUARD UINT32_C(0xb6e7c5a1)
#define TASK_STACK_FILL UINT8_C(0xa5)
#define HANDLE_GENERATION_MAX (UINT32_MAX >> 8)

static ReadyQueue ready;
static Task tasks[READY_CAPACITY + 1];
typedef struct {
    _Alignas(16) uint32_t guard[TASK_STACK_GUARD_SIZE / sizeof(uint32_t)];
    _Alignas(16) unsigned char data[TASK_STACK_SIZE];
} TaskStack;

static TaskStack stacks[READY_CAPACITY + 1];
uintptr_t kernel_stack_floor;
uintptr_t kernel_stack_ceiling;
static atomic_uint_least32_t ticks;
static uint8_t wait_count;
static ReadyId wait_order[READY_CAPACITY];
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
    if (address < (uintptr_t)stack->data ||
        address >= (uintptr_t)(stack->data + sizeof(stack->data))) {
        port_stack_fault(NULL);
    }
    for (size_t i = 0; i < sizeof(stack->guard) / sizeof(stack->guard[0]); ++i) {
        if (stack->guard[i] != TASK_GUARD) {
            port_stack_fault(frame);
        }
    }
}

static void init_stack(ReadyId id, void (*entry)(void))
{
    TaskStack *stack = &stacks[id];
    for (size_t i = 0; i < sizeof(stack->guard) / sizeof(stack->guard[0]); ++i) {
        stack->guard[i] = TASK_GUARD;
    }
    for (size_t i = 0; i < sizeof(stack->data); ++i) {
        stack->data[i] = TASK_STACK_FILL;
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
    OS_Task handle = task_handle(task);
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
    kernel_stack_floor = (uintptr_t)stacks[current].data;
    kernel_stack_ceiling = kernel_stack_floor + sizeof(stacks[current].data);
    check_stack(current, tasks[current].frame);
}

uint32_t kernel_current_handle(void)
{
    return started && current != TASK_IDLE ? task_handle(&tasks[current]) : 0;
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
                OS_Mutex *mutex = task->wait_kind == WAIT_MUTEX ? task->wait_object : NULL;
                task_wake(&tasks[id], OS_TIMEOUT);
                if (mutex != NULL) {
                    ipc_mutex_refresh(mutex);
                }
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
    if (task->held_mutex != NULL) {
        port_unlock(mask);
        return OS_STATE;
    }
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

OS_Result OS_GetStackUsage(OS_Task handle, size_t *used, size_t *capacity)
{
    if (used == NULL || capacity == NULL || used == capacity) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    ReadyId id = task_id(handle);
    if (id == READY_NONE) {
        port_unlock(mask);
        return OS_INVALID;
    }

    const TaskStack *stack = &stacks[id];
    size_t free = 0;
    while (free < sizeof(stack->data) && stack->data[free] == TASK_STACK_FILL) {
        ++free;
    }
    *used = sizeof(stack->data) - free;
    *capacity = sizeof(stack->data);
    port_unlock(mask);
    return OS_OK;
}

#ifdef MICRORTOS_TEST_STACK_GUARD
void kernel_corrupt_stack_guard(void)
{
    stacks[current].guard[0] = 0;
}
#endif

Task *task_running(void)
{
    return started && current != TASK_IDLE ? &tasks[current] : NULL;
}

Task *task_lookup(OS_Task handle)
{
    ReadyId id = task_id(handle);
    return id == READY_NONE ? NULL : &tasks[id];
}

OS_Task task_handle(const Task *task)
{
    return (task->generation << 8) | (ReadyId)(task - tasks);
}

Task *task_find_waiter(WaitKind kind, const void *object)
{
    Task *best = NULL;
    for (uint8_t i = 0; i < wait_count; ++i) {
        Task *task = &tasks[wait_order[i]];
        if (task->wait_kind == kind && task->wait_object == object &&
            (best == NULL || task->priority > best->priority)) {
            best = task;
        }
    }
    return best;
}

OS_Result task_wait(PortMask mask, WaitKind kind, void *object, uint32_t timeout)
{
    Task *task = &tasks[current];
    require(wait_count < READY_CAPACITY);
    task->state = TASK_BLOCKED;
    task->deadline = OS_GetTick() + timeout;
    task->wait_kind = kind;
    task->wait_object = object;
    wait_order[wait_count++] = current;
    if (kind == WAIT_MUTEX) {
        ipc_mutex_refresh(object);
    }
    port_switch(mask);
    return task->wait_result;
}

void task_wake(Task *task, OS_Result result)
{
    ReadyId id = (ReadyId)(task - tasks);
    if (task->wait_kind != WAIT_NONE) {
        uint8_t position = 0;
        while (position < wait_count && wait_order[position] != id) {
            ++position;
        }
        require(position < wait_count);
        --wait_count;
        for (; position < wait_count; ++position) {
            wait_order[position] = wait_order[position + 1];
        }
    }
    task->wait_kind = WAIT_NONE;
    task->wait_object = NULL;
    task->send_buffer = NULL;
    task->receive_buffer = NULL;
    task->wait_result = result;
    make_ready(id);
}

void task_set_priority(Task *task, uint8_t priority)
{
    if (task->priority == priority) {
        return;
    }

    task->priority = priority;
    if (task->state == TASK_READY) {
        ReadyId id = (ReadyId)(task - tasks);
        require(ready_remove(&ready, id));
        make_ready(id);
    }
}

void task_finish_call(PortMask mask)
{
    if (started && ready_top_priority(&ready) > tasks[current].priority) {
        port_switch(mask);
    } else {
        port_unlock(mask);
    }
}

#ifdef MICRORTOS_HOST_TEST
void test_set_tick(uint32_t tick)
{
    atomic_store_explicit(&ticks, tick, memory_order_relaxed);
}
#endif
