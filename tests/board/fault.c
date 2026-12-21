#include "board.h"
#include "micrortos.h"
#include "port.h"

void kernel_corrupt_stack_guard(void);

static void fault_task(void *arg)
{
    (void)arg;
    board_write("B06: corrupting the current task stack guard\n");
    kernel_corrupt_stack_guard();
    OS_Yield();
    port_panic();
}

void board_run(void)
{
    OS_Task task;
    if (OS_Init() != OS_OK || OS_CreateTask(fault_task, NULL, 1, &task) != OS_OK) {
        port_panic();
    }
    (void)OS_Start();
    port_panic();
}
