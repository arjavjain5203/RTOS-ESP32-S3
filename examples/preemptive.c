#include "board.h"
#include "micrortos.h"
#include "port.h"
#include "trace.h"

typedef struct {
    uint32_t seed;
    uint32_t stride;
    volatile uint32_t iterations;
    volatile bool failed;
} Worker;

static Worker workers[] = {{.seed = 73, .stride = 17}, {.seed = 187, .stride = 37}};
static OS_Task handles[2];
static PortSwitchRecord records[PORT_TRACE_CAPACITY];

static void worker(void *arg)
{
    Worker *worker = arg;
    volatile uint32_t local = worker->seed;
    uint32_t iteration = 0;
    for (;;) {
        local += worker->stride;
        ++iteration;
        if (local != worker->seed + iteration * worker->stride) {
            worker->failed = true;
        }
        worker->iterations = iteration;
    }
}

static bool is_worker(OS_Task handle)
{
    return handle == handles[0] || handle == handles[1];
}

static bool trace_alternates(void)
{
    size_t count = port_trace_snapshot(records);
    unsigned direct_switches = 0;
    uintptr_t stack[2] = {0};
    for (size_t i = 0; i < count; ++i) {
        if (is_worker(records[i].outgoing) && is_worker(records[i].incoming)) {
            if (records[i].outgoing == records[i].incoming) {
                return false;
            }
            unsigned worker_index = records[i].outgoing == handles[0] ? 0 : 1;
            stack[worker_index] = records[i].saved_sp;
            ++direct_switches;
        }
    }
    return direct_switches >= 32 && stack[0] != 0 && stack[1] != 0 && stack[0] != stack[1];
}

static void report_scheduler_cycles(void)
{
    uint32_t cycles[PORT_TRACE_CAPACITY];
    size_t count = port_trace_snapshot(records);
    if (count == 0) {
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        uint32_t value = records[i].scheduler_cycles;
        size_t position = i;
        while (position > 0 && cycles[position - 1] > value) {
            cycles[position] = cycles[position - 1];
            --position;
        }
        cycles[position] = value;
    }

    board_write("scheduler cycles samples=");
    board_write_hex((uint32_t)count);
    board_write(" median=");
    uint32_t lower = cycles[(count - 1) / 2];
    board_write_hex(lower + (cycles[count / 2] - lower) / 2);
    board_write(" p95=");
    board_write_hex(cycles[(count * 95 + 99) / 100 - 1]);
    board_write(" max=");
    board_write_hex(cycles[count - 1]);
    board_write("\n");
}

static void monitor(void *arg)
{
    (void)arg;
    uint32_t previous[2] = {0};
    unsigned bad_samples = 0;
    for (unsigned interval = 1; interval <= MICRORTOS_DEMO_SECONDS; ++interval) {
        if (OS_Delay(1000) != OS_OK) {
            port_panic();
        }

        bool both_run = true;
        for (unsigned i = 0; i < 2; ++i) {
            uint32_t count = workers[i].iterations;
            if (workers[i].failed || count == previous[i]) {
                both_run = false;
            }
            previous[i] = count;
        }
        if (!both_run || !trace_alternates()) {
            ++bad_samples;
        }

        if (interval % 10 == 0 || interval == MICRORTOS_DEMO_SECONDS) {
            board_write("tick=");
            board_write_hex(OS_GetTick());
            board_write(" A=");
            board_write_hex(previous[0]);
            board_write(" B=");
            board_write_hex(previous[1]);
            board_write("\n");
        }
    }
    if (bad_samples != 0) {
        port_panic();
    }
    board_write("B04 PASS: both non-yielding tasks progressed and alternated\n");
    report_scheduler_cycles();
}

void board_run(void)
{
    OS_Task reporter;
    if (OS_Init() != OS_OK ||
        OS_CreateTask(worker, &workers[0], 2, &handles[0]) != OS_OK ||
        OS_CreateTask(worker, &workers[1], 2, &handles[1]) != OS_OK ||
        OS_CreateTask(monitor, NULL, 4, &reporter) != OS_OK) {
        port_panic();
    }
    (void)OS_Start();
    port_panic();
}
