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

bool ready_remove(ReadyQueue *queue, ReadyId id)
{
    if (id >= READY_ID_LIMIT || queue->priority[id] == 0) {
        return false;
    }

    uint8_t priority = queue->priority[id];
    ReadyId previous = READY_NONE;
    for (ReadyId current = queue->head[priority]; current != id;
         current = queue->next[current]) {
        previous = current;
    }

    ReadyId next = queue->next[id];
    if (previous == READY_NONE) {
        queue->head[priority] = next;
    } else {
        queue->next[previous] = next;
    }
    if (queue->tail[priority] == id) {
        queue->tail[priority] = previous;
    }
    queue->priority[id] = 0;
    --queue->count;
    return true;
}

uint8_t ready_top_priority(const ReadyQueue *queue)
{
    for (uint8_t priority = READY_PRIORITY_MAX; priority >= READY_PRIORITY_MIN;
         --priority) {
        if (queue->head[priority] != READY_NONE) {
            return priority;
        }
    }
    return 0;
}

bool ready_pop(ReadyQueue *queue, ReadyId *out)
{
    if (out == NULL) {
        return false;
    }

    uint8_t priority = ready_top_priority(queue);
    if (priority == 0) {
        return false;
    }

    ReadyId id = queue->head[priority];
    if (!ready_remove(queue, id)) {
        return false;
    }
    *out = id;
    return true;
}
