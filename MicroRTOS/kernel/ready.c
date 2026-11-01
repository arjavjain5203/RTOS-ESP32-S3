#include "ready.h"

#include <stddef.h>

void ready_init(ReadyQueue *queue)
{
    *queue = (ReadyQueue){0};
    for (size_t priority = READY_PRIORITY_MIN; priority <= READY_PRIORITY_MAX;
         ++priority) {
        queue->head[priority] = READY_NONE;
        queue->tail[priority] = READY_NONE;
    }
}

bool ready_push(ReadyQueue *queue, ReadyId id, uint8_t priority)
{
    if (id >= READY_ID_LIMIT || priority < READY_PRIORITY_MIN ||
        priority > READY_PRIORITY_MAX || queue->count == READY_CAPACITY ||
        queue->priority[id] != 0) {
        return false;
    }

    ReadyId tail = queue->tail[priority];
    if (tail == READY_NONE) {
        queue->head[priority] = id;
    } else {
        queue->next[tail] = id;
    }
    queue->next[id] = READY_NONE;
    queue->tail[priority] = id;
    queue->priority[id] = priority;
    ++queue->count;
    return true;
}

bool ready_pop(ReadyQueue *queue, ReadyId *out)
{
    if (out == NULL || queue->count == 0) {
        return false;
    }

    for (uint8_t priority = READY_PRIORITY_MAX; priority >= READY_PRIORITY_MIN;
         --priority) {
        ReadyId id = queue->head[priority];
        if (id == READY_NONE) {
            continue;
        }

        queue->head[priority] = queue->next[id];
        if (queue->head[priority] == READY_NONE) {
            queue->tail[priority] = READY_NONE;
        }
        queue->priority[id] = 0;
        --queue->count;
        *out = id;
        return true;
    }

    return false;
}
