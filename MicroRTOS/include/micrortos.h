#ifndef MICRORTOS_H
#define MICRORTOS_H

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

#endif
