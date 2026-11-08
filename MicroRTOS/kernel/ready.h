#ifndef MICRORTOS_READY_H
#define MICRORTOS_READY_H

#include <stdbool.h>
#include <stdint.h>

enum {
    READY_CAPACITY = 8,
    READY_ID_LIMIT = 32,
    READY_PRIORITY_MIN = 1,
    READY_PRIORITY_MAX = 4,
    READY_NONE = UINT8_MAX,
};

typedef uint8_t ReadyId;

typedef struct {
    ReadyId head[READY_PRIORITY_MAX + 1];
    ReadyId tail[READY_PRIORITY_MAX + 1];
    ReadyId next[READY_ID_LIMIT];
    uint8_t priority[READY_ID_LIMIT];
    uint8_t count;
} ReadyQueue;

void ready_init(ReadyQueue *queue);
bool ready_push(ReadyQueue *queue, ReadyId id, uint8_t priority);
bool ready_remove(ReadyQueue *queue, ReadyId id);
uint8_t ready_top_priority(const ReadyQueue *queue);
bool ready_pop(ReadyQueue *queue, ReadyId *out);

#endif
