#include "board.h"
#include "micrortos.h"
#include "port.h"

typedef struct {
    uint32_t seed;
    bool finished;
} Worker;

static Worker workers[] = {{.seed = 17}, {.seed = 41}};
static OS_Task handles[2];

static void worker(void *arg)
{
    Worker *worker = arg;
    volatile uint32_t local = worker->seed;
    for (uint32_t i = 0; i < 10000; ++i) {
        local += 7;
        OS_Yield();
        if (local != worker->seed + 7 * (i + 1)) {
            port_panic();
        }
    }
    worker->finished = true;
}

static void report(void *arg)
{
    (void)arg;
    if (!workers[0].finished || !workers[1].finished ||
        OS_DeleteTask(handles[0]) != OS_INVALID ||
        OS_DeleteTask(handles[1]) != OS_INVALID) {
        port_panic();
    }
    board_write("B03 PASS: 10000 yields per task and both tasks retired\n");
}

void board_run(void)
{
    OS_Task reporter;
    if (OS_Init() != OS_OK ||
        OS_CreateTask(worker, &workers[0], 2, &handles[0]) != OS_OK ||
        OS_CreateTask(worker, &workers[1], 2, &handles[1]) != OS_OK ||
        OS_CreateTask(report, NULL, 1, &reporter) != OS_OK) {
        port_panic();
    }
    (void)OS_Start();
    port_panic();
}
