#include "task.h"

static bool valid_timeout(uint32_t timeout)
{
    return timeout <= INT32_MAX;
}

OS_Result OS_SemInit(OS_Semaphore *sem, uint32_t initial, uint32_t max)
{
    if (sem == NULL || max == 0 || initial > max) {
        return OS_INVALID;
    }
    *sem = (OS_Semaphore){.count = initial, .max = max};
    return OS_OK;
}

OS_Result OS_SemTake(OS_Semaphore *sem, uint32_t timeout)
{
    if (sem == NULL || sem->max == 0 || !valid_timeout(timeout)) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    if (task_running() == NULL) {
        port_unlock(mask);
        return OS_STATE;
    }
    if (sem->count != 0) {
        --sem->count;
        port_unlock(mask);
        return OS_OK;
    }
    if (timeout == 0) {
        port_unlock(mask);
        return OS_EMPTY;
    }
    return task_wait(mask, WAIT_SEMAPHORE, sem, timeout);
}

OS_Result OS_SemGive(OS_Semaphore *sem)
{
    if (sem == NULL || sem->max == 0) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    if (task_running() == NULL) {
        port_unlock(mask);
        return OS_STATE;
    }
    Task *waiter = task_find_waiter(WAIT_SEMAPHORE, sem);
    if (waiter != NULL) {
        task_wake(waiter, OS_OK);
    } else if (sem->count != sem->max) {
        ++sem->count;
    } else {
        port_unlock(mask);
        return OS_FULL;
    }

    task_finish_call(mask);
    return OS_OK;
}

OS_Result OS_MutexInit(OS_Mutex *mutex)
{
    if (mutex == NULL) {
        return OS_INVALID;
    }
    *mutex = (OS_Mutex){0};
    return OS_OK;
}

static void mutex_acquire(OS_Mutex *mutex, Task *owner)
{
    mutex->owner = task_handle(owner);
    owner->held_mutex = mutex;
}

void ipc_mutex_refresh(OS_Mutex *mutex)
{
    Task *owner = task_lookup(mutex->owner);
    if (owner == NULL) {
        return;
    }

    Task *waiter = task_find_waiter(WAIT_MUTEX, mutex);
    uint8_t priority = owner->base_priority;
    if (waiter != NULL && waiter->priority > priority) {
        priority = waiter->priority;
    }
    task_set_priority(owner, priority);
}

OS_Result OS_MutexLock(OS_Mutex *mutex, uint32_t timeout)
{
    if (mutex == NULL || !valid_timeout(timeout)) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    Task *task = task_running();
    if (task == NULL || task->held_mutex != NULL) {
        port_unlock(mask);
        return OS_STATE;
    }
    if (mutex->owner == 0) {
        mutex_acquire(mutex, task);
        port_unlock(mask);
        return OS_OK;
    }
    if (timeout == 0) {
        port_unlock(mask);
        return OS_BUSY;
    }
    return task_wait(mask, WAIT_MUTEX, mutex, timeout);
}

OS_Result OS_MutexUnlock(OS_Mutex *mutex)
{
    if (mutex == NULL) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    Task *task = task_running();
    if (task == NULL) {
        port_unlock(mask);
        return OS_STATE;
    }
    if (task->held_mutex != mutex) {
        port_unlock(mask);
        return OS_NOT_OWNER;
    }

    task->held_mutex = NULL;
    task_set_priority(task, task->base_priority);
    mutex->owner = 0;

    Task *waiter = task_find_waiter(WAIT_MUTEX, mutex);
    if (waiter != NULL) {
        mutex_acquire(mutex, waiter);
        task_wake(waiter, OS_OK);
        ipc_mutex_refresh(mutex);
    }
    task_finish_call(mask);
    return OS_OK;
}

OS_Result OS_QueueInit(OS_Queue *queue, void *storage, size_t bytes, size_t item_size)
{
    if (queue == NULL || storage == NULL || item_size == 0 ||
        bytes < item_size || bytes % item_size != 0) {
        return OS_INVALID;
    }
    *queue = (OS_Queue){
        .storage = storage,
        .capacity = bytes / item_size,
        .item_size = item_size,
    };
    return OS_OK;
}

static void copy_item(void *dst, const void *src, size_t size)
{
    unsigned char *destination = dst;
    const unsigned char *source = src;
    for (size_t i = 0; i < size; ++i) {
        destination[i] = source[i];
    }
}

static void enqueue(OS_Queue *queue, const void *src)
{
    copy_item(queue->storage + queue->tail * queue->item_size, src, queue->item_size);
    if (++queue->tail == queue->capacity) {
        queue->tail = 0;
    }
    ++queue->count;
}

static void dequeue(OS_Queue *queue, void *dst)
{
    copy_item(dst, queue->storage + queue->head * queue->item_size, queue->item_size);
    if (++queue->head == queue->capacity) {
        queue->head = 0;
    }
    --queue->count;
}

OS_Result OS_QueueSend(OS_Queue *queue, const void *src, uint32_t timeout)
{
    if (queue == NULL || queue->capacity == 0 || src == NULL || !valid_timeout(timeout)) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    Task *task = task_running();
    if (task == NULL) {
        port_unlock(mask);
        return OS_STATE;
    }
    Task *receiver = task_find_waiter(WAIT_RECEIVE, queue);
    if (receiver != NULL) {
        copy_item(receiver->receive_buffer, src, queue->item_size);
        task_wake(receiver, OS_OK);
    } else if (queue->count < queue->capacity) {
        enqueue(queue, src);
    } else if (timeout == 0) {
        port_unlock(mask);
        return OS_FULL;
    } else {
        task->send_buffer = src;
        return task_wait(mask, WAIT_SEND, queue, timeout);
    }

    task_finish_call(mask);
    return OS_OK;
}

OS_Result OS_QueueReceive(OS_Queue *queue, void *dst, uint32_t timeout)
{
    if (queue == NULL || queue->capacity == 0 || dst == NULL || !valid_timeout(timeout)) {
        return OS_INVALID;
    }

    PortMask mask = port_lock();
    Task *task = task_running();
    if (task == NULL) {
        port_unlock(mask);
        return OS_STATE;
    }
    if (queue->count == 0) {
        if (timeout == 0) {
            port_unlock(mask);
            return OS_EMPTY;
        }
        task->receive_buffer = dst;
        return task_wait(mask, WAIT_RECEIVE, queue, timeout);
    }

    dequeue(queue, dst);
    Task *sender = task_find_waiter(WAIT_SEND, queue);
    if (sender != NULL) {
        enqueue(queue, sender->send_buffer);
        task_wake(sender, OS_OK);
    }
    task_finish_call(mask);
    return OS_OK;
}
