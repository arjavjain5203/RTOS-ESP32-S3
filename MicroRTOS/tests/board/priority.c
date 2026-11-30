#include "board.h"
#include "micrortos.h"
#include "port.h"

static volatile uint32_t progress;
static OS_Task spinner;
static OS_Mutex mutex;
static OS_Semaphore locked;
static OS_Semaphore signal;

static void require(bool condition)
{
    if (!condition) {
        port_panic();
    }
}

static void spin(void *arg)
{
    (void)arg;
    for (;;) {
        ++progress;
    }
}

static void lock_holder(void *arg)
{
    (void)arg;
    require(OS_MutexLock(&mutex, 0) == OS_OK);
    require(OS_SemGive(&locked) == OS_OK);
    require(OS_Delay(10) == OS_OK);
    require(OS_MutexUnlock(&mutex) == OS_OK);
    require(OS_SemGive(&signal) == OS_OK);
}

static void verify(void *arg)
{
    (void)arg;
    uint32_t max_wake_lateness = 0;
    for (unsigned period = 0; period < 32; ++period) {
        uint32_t start = OS_GetTick();
        uint32_t before = progress;
        require(OS_Delay(10) == OS_OK);
        uint32_t elapsed = OS_GetTick() - start;
        require(elapsed >= 10 && progress != before);
        if (elapsed - 10 > max_wake_lateness) {
            max_wake_lateness = elapsed - 10;
        }
    }

    require(OS_Suspend(spinner) == OS_OK);
    uint32_t stopped = progress;
    require(OS_Delay(10) == OS_OK && stopped == progress);
    require(OS_Resume(spinner) == OS_OK);
    require(OS_Delay(10) == OS_OK && stopped != progress);
    require(OS_DeleteTask(spinner) == OS_OK);

    OS_Task holder;
    require(OS_CreateTask(lock_holder, NULL, 1, &holder) == OS_OK);
    require(OS_SemTake(&locked, 20) == OS_OK);
    require(OS_MutexUnlock(&mutex) == OS_NOT_OWNER);
    require(OS_MutexLock(&mutex, 0) == OS_BUSY);
    require(OS_MutexLock(&mutex, 20) == OS_OK);
    require(OS_MutexUnlock(&mutex) == OS_OK);
    require(OS_SemTake(&signal, 20) == OS_OK);
    require(OS_SemTake(&signal, 2) == OS_TIMEOUT);

    board_write("B05 PASS: priorities, delays, suspend and resume; max wake lateness ticks=");
    board_write_hex(max_wake_lateness);
    board_write("\nTarget IPC contention PASS\n");
}

void board_run(void)
{
    OS_Task reporter;
    require(OS_Init() == OS_OK);
    require(OS_MutexInit(&mutex) == OS_OK);
    require(OS_SemInit(&locked, 0, 1) == OS_OK && OS_SemInit(&signal, 0, 1) == OS_OK);
    require(OS_CreateTask(spin, NULL, 1, &spinner) == OS_OK);
    require(OS_CreateTask(verify, NULL, 4, &reporter) == OS_OK);
    (void)OS_Start();
    port_panic();
}
