#ifndef MICRORTOS_H
#define MICRORTOS_H

#include <stddef.h>
#include <stdint.h>

typedef void (*OS_Entry)(void *arg);
typedef uint32_t OS_Task;

typedef enum {
    OS_OK, OS_INVALID, OS_FULL, OS_EMPTY, OS_STATE,
    OS_TIMEOUT, OS_BUSY, OS_NOT_OWNER
} OS_Result;

OS_Result OS_Init(void);
OS_Result OS_CreateTask(OS_Entry entry, void *arg, uint8_t priority, OS_Task *out);
OS_Result OS_Start(void);
uint32_t OS_GetTick(void);
void OS_Yield(void);
OS_Result OS_Delay(uint32_t ticks);
OS_Result OS_Suspend(OS_Task task);
OS_Result OS_Resume(OS_Task task);
OS_Result OS_DeleteTask(OS_Task task);

/* Lowest observed free stack space, measured with a fill pattern. */
OS_Result OS_GetStackUsage(OS_Task task, size_t *used, size_t *capacity);

/* Caller-owned storage. Initialize once before sharing the object. */
typedef struct {
    uint32_t count;
    uint32_t max;
} OS_Semaphore;

typedef struct {
    OS_Task owner;
} OS_Mutex;

typedef struct {
    unsigned char *storage;
    size_t capacity;
    size_t item_size;
    size_t head;
    size_t tail;
    size_t count;
} OS_Queue;

OS_Result OS_SemInit(OS_Semaphore *sem, uint32_t initial, uint32_t max);
OS_Result OS_SemTake(OS_Semaphore *sem, uint32_t timeout);
OS_Result OS_SemGive(OS_Semaphore *sem);

OS_Result OS_MutexInit(OS_Mutex *mutex);
OS_Result OS_MutexLock(OS_Mutex *mutex, uint32_t timeout);
OS_Result OS_MutexUnlock(OS_Mutex *mutex);

OS_Result OS_QueueInit(OS_Queue *queue, void *storage, size_t bytes, size_t item_size);
OS_Result OS_QueueSend(OS_Queue *queue, const void *src, uint32_t timeout);
OS_Result OS_QueueReceive(OS_Queue *queue, void *dst, uint32_t timeout);

#endif
