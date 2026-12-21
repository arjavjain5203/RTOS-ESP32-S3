#include "board.h"
#include "micrortos.h"
#include "port.h"

typedef struct {
    uint32_t sequence;
    uint32_t value;
} Sample;

static Sample storage[8];
static OS_Queue samples;
static OS_Task tasks[4];
static uint32_t produced;
static uint32_t processed;
static uint32_t overruns;
static uint32_t indicators;

static void require(bool condition)
{
    if (!condition) {
        port_panic();
    }
}

static void sampler(void *arg)
{
    (void)arg;
    uint32_t sequence = 0;
    for (;;) {
        Sample sample = {sequence, sequence ^ UINT32_C(0x68ad6bc7)};
        OS_Result result = OS_QueueSend(&samples, &sample, 0);
        if (result == OS_OK) {
            ++sequence;
            ++produced;
        } else {
            require(result == OS_FULL);
            ++overruns;
        }
        require(OS_Delay(100) == OS_OK);
    }
}

static void processor(void *arg)
{
    (void)arg;
    uint32_t expected = 0;
    for (;;) {
        for (unsigned i = 0; i < 2; ++i) {
            Sample sample;
            OS_Result result = OS_QueueReceive(&samples, &sample, 0);
            if (result == OS_EMPTY) {
                break;
            }
            require(result == OS_OK && sample.sequence == expected++ &&
                    sample.value == (sample.sequence ^ UINT32_C(0x68ad6bc7)));
            ++processed;
        }
        require(OS_Delay(200) == OS_OK);
    }
}

static void indicator(void *arg)
{
    (void)arg;
    for (;;) {
        ++indicators;
        require(OS_Delay(500) == OS_OK);
    }
}

static void report(void *arg)
{
    (void)arg;
    uint32_t last_processed = 0;
    uint32_t last_indicators = 0;
    for (uint32_t second = 1; second <= MICRORTOS_SOAK_SECONDS; ++second) {
        require(OS_Delay(1000) == OS_OK);
        PortMask mask = port_lock();
        uint32_t received = processed;
        uint32_t sent = produced;
        uint32_t lost = overruns;
        uint32_t events = indicators;
        size_t queued = samples.count;
        port_unlock(mask);
        require(received > last_processed && events > last_indicators);
        require(lost == 0 && sent - received == queued);
        last_processed = received;
        last_indicators = events;

        if (second % 60 == 0 || second == MICRORTOS_SOAK_SECONDS) {
            board_write("soak seconds=");
            board_write_hex(second);
            board_write(" processed=");
            board_write_hex(received);
            board_write(" stack peak bytes=");
            for (size_t i = 0; i < sizeof(tasks) / sizeof(tasks[0]); ++i) {
                size_t used;
                size_t capacity;
                require(OS_GetStackUsage(tasks[i], &used, &capacity) == OS_OK);
                require(used > 0 && used < capacity);
                board_write_hex((uint32_t)used);
                board_write(" ");
            }
            board_write("\n");
        }
    }
    board_write("Soak PASS: no overruns, sequence errors, or stalled tasks\n");
}

void board_run(void)
{
    require(OS_Init() == OS_OK);
    require(OS_QueueInit(&samples, storage, sizeof(storage), sizeof(storage[0])) == OS_OK);
    require(OS_CreateTask(sampler, NULL, 4, &tasks[0]) == OS_OK);
    require(OS_CreateTask(processor, NULL, 3, &tasks[1]) == OS_OK);
    require(OS_CreateTask(indicator, NULL, 2, &tasks[2]) == OS_OK);
    require(OS_CreateTask(report, NULL, 1, &tasks[3]) == OS_OK);
    (void)OS_Start();
    port_panic();
}
