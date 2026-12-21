#include "micrortos.h"
#include "port_test.h"
#include "test.h"

#include <stdbool.h>
#include <string.h>

static unsigned step;
static OS_Task first;
static OS_Task second;

static void wrap_a(void *arg)
{
    CHECK(arg == NULL);
    test_set_tick(UINT32_C(0xfffffffe));
    CHECK(step++ == 0);
    CHECK(OS_Delay(3) == OS_OK);
    CHECK(OS_GetTick() == 1);
    CHECK(step++ == 2);
    CHECK(OS_Delay(0) == OS_OK);
    CHECK(step == 4);
    exit(EXIT_SUCCESS);
}

static void wrap_b(void *arg)
{
    CHECK(arg == &step);
    CHECK(step++ == 1);
    test_tick();
    CHECK(OS_GetTick() == UINT32_MAX && step == 2);
    test_tick();
    CHECK(OS_GetTick() == 0 && step == 2);
    test_tick();
    CHECK(OS_GetTick() == 1 && step++ == 3);
    OS_Yield();
    CHECK(false);
}

static void replacement(void *arg)
{
    CHECK(arg == &step);
    CHECK(step++ == 3);
    /* A returned task is retired by the task trampoline. */
}

static void original(void *arg)
{
    CHECK(arg == NULL);
    CHECK(step++ == 1);
    CHECK(OS_Suspend(first) == OS_OK);
    CHECK(step++ == 2);
    CHECK(OS_DeleteTask(first) == OS_OK);
    CHECK(false);
}

static void controller(void *arg)
{
    CHECK(arg == NULL);
    CHECK(step++ == 0);
    CHECK(OS_Resume(first) == OS_OK);
    CHECK(step == 2);
    CHECK(OS_Resume(first) == OS_OK);
    CHECK(OS_DeleteTask(first) == OS_INVALID);
    CHECK(OS_DeleteTask(8) == OS_INVALID);

    /* A switch on another stack allows the retired slot to be reclaimed. */
    OS_Yield();
    OS_Task handle = 0;
    CHECK(OS_CreateTask(replacement, &step, 2, &handle) == OS_OK);
    CHECK((handle & 0xff) == (first & 0xff) && handle != first);
    CHECK(OS_Suspend(first) == OS_INVALID);
    CHECK(step == 4);
    CHECK(OS_DeleteTask(handle) == OS_INVALID);
    exit(EXIT_SUCCESS);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    CHECK(OS_Start() == OS_STATE);
    CHECK(OS_Init() == OS_OK);
    CHECK(OS_Init() == OS_STATE);
    CHECK(OS_Delay(1) == OS_STATE);
    CHECK(OS_Delay(UINT32_C(0x80000000)) == OS_INVALID);

    if (strcmp(argv[1], "H05") == 0) {
        CHECK(OS_CreateTask(wrap_a, NULL, 2, &first) == OS_OK);
        CHECK(OS_CreateTask(wrap_b, &step, 2, &second) == OS_OK);
    } else {
        CHECK(strcmp(argv[1], "H06") == 0);
        CHECK(OS_CreateTask(original, NULL, 2, &first) == OS_OK);
        CHECK(OS_CreateTask(controller, NULL, 1, &second) == OS_OK);
        CHECK(OS_Suspend(first) == OS_OK);
        CHECK(OS_Suspend(first) == OS_STATE);
        CHECK(OS_Resume(first) == OS_OK);
        CHECK(OS_Resume(first) == OS_STATE);
        CHECK(OS_Suspend(first) == OS_OK);
    }

    printf("%s\n", argv[1]);
    (void)OS_Start();
    CHECK(false);
}
