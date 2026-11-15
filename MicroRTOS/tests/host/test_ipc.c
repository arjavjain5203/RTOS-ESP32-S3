#include "micrortos.h"
#include "port_test.h"
#include "test.h"

#include <stdbool.h>
#include <string.h>

static OS_Semaphore semaphore;
static OS_Mutex mutex;
static OS_Queue queue;
static OS_Task high;
static OS_Task medium;
static unsigned step;
static uint32_t storage[2];

static void sem_waiter(void *arg)
{
    (void)arg;
    CHECK(step++ == 0);
    CHECK(OS_SemTake(&semaphore, 0) == OS_EMPTY);
    CHECK(OS_SemTake(&semaphore, 1) == OS_OK);
    CHECK(step++ == 2);
    CHECK(OS_SemTake(&semaphore, 1) == OS_TIMEOUT);
    CHECK(step++ == 4);
    CHECK(OS_SemTake(&semaphore, 0) == OS_EMPTY);
}

static void sem_giver(void *arg)
{
    (void)arg;
    CHECK(step++ == 1);
    CHECK(OS_SemGive(&semaphore) == OS_OK);
    CHECK(step++ == 3);
    test_tick();
    CHECK(step == 5);
    CHECK(OS_SemGive(&semaphore) == OS_OK);
    CHECK(OS_SemGive(&semaphore) == OS_FULL);
    CHECK(OS_SemTake(&semaphore, 0) == OS_OK);
    CHECK(OS_SemTake(&semaphore, 0) == OS_EMPTY);
    exit(EXIT_SUCCESS);
}

static void lock_waiter(void *arg)
{
    (void)arg;
    CHECK(step++ == 1);
    CHECK(OS_MutexUnlock(&mutex) == OS_NOT_OWNER);
    CHECK(OS_MutexLock(&mutex, 0) == OS_BUSY);
    CHECK(OS_MutexLock(&mutex, 1) == OS_TIMEOUT);
    CHECK(step++ == 3);
    CHECK(OS_Delay(1) == OS_OK);
    CHECK(OS_MutexLock(&mutex, 5) == OS_OK);
    CHECK(step++ == 5);
    CHECK(OS_MutexUnlock(&mutex) == OS_OK);
}

static void lock_owner(void *arg)
{
    (void)arg;
    CHECK(step++ == 0);
    CHECK(OS_MutexLock(&mutex, 0) == OS_OK);
    CHECK(OS_MutexLock(&mutex, 0) == OS_STATE);
    CHECK(OS_Resume(high) == OS_OK);
    CHECK(OS_Resume(medium) == OS_OK);
    CHECK(step++ == 2); /* Declared medium ready while low inherited high. */
    test_tick();
    CHECK(step == 5);
    CHECK(OS_MutexUnlock(&mutex) == OS_OK);
    CHECK(step == 6);
    exit(EXIT_SUCCESS);
}

static void middle(void *arg)
{
    (void)arg;
    CHECK(step++ == 4);
    CHECK(OS_Suspend(high) == OS_STATE);
    test_tick();
}

static void queue_consumer(void *arg)
{
    (void)arg;
    uint32_t value = 99;
    CHECK(OS_QueueReceive(&queue, &value, 0) == OS_EMPTY && value == 99);
    CHECK(OS_QueueReceive(&queue, &value, 1) == OS_TIMEOUT && value == 99);
    CHECK(OS_QueueReceive(&queue, &value, 5) == OS_OK && value == 42);
    CHECK(OS_Suspend(high) == OS_OK);

    CHECK(OS_QueueReceive(&queue, &value, 0) == OS_OK && value == 10);
    CHECK(OS_QueueReceive(&queue, &value, 0) == OS_OK && value == 20);
    CHECK(OS_QueueReceive(&queue, &value, 0) == OS_OK && value == 30);
    CHECK(OS_QueueReceive(&queue, &value, 0) == OS_EMPTY && value == 30);
    ++step;
}

static void resume_receiver(void *arg);

static void queue_producer(void *arg)
{
    (void)arg;
    (void)arg;
    test_tick();
    uint32_t value = 42;
    CHECK(OS_QueueSend(&queue, &value, 0) == OS_OK);

    value = 10;
    CHECK(OS_QueueSend(&queue, &value, 0) == OS_OK);
    value = 20;
    CHECK(OS_QueueSend(&queue, &value, 0) == OS_OK);
    value = 30;
    CHECK(OS_QueueSend(&queue, &value, 0) == OS_FULL);
    /* Delay the higher-priority receiver until the sender has blocked. */
    CHECK(OS_CreateTask(resume_receiver, NULL, 1, &medium) == OS_OK);
    CHECK(OS_QueueSend(&queue, &value, 5) == OS_OK);
    CHECK(step == 1);
    exit(EXIT_SUCCESS);
}

static void resume_receiver(void *arg)
{
    (void)arg;
    CHECK(OS_Resume(high) == OS_OK);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    CHECK(OS_Init() == OS_OK);
    OS_Task handle;
    if (strcmp(argv[1], "H07") == 0) {
        CHECK(OS_SemInit(&semaphore, 0, 1) == OS_OK);
        CHECK(OS_CreateTask(sem_waiter, NULL, 3, &high) == OS_OK);
        CHECK(OS_CreateTask(sem_giver, NULL, 1, &handle) == OS_OK);
    } else if (strcmp(argv[1], "H08") == 0) {
        CHECK(OS_MutexInit(&mutex) == OS_OK);
        CHECK(OS_CreateTask(lock_waiter, NULL, 4, &high) == OS_OK);
        CHECK(OS_CreateTask(middle, NULL, 2, &medium) == OS_OK);
        CHECK(OS_CreateTask(lock_owner, NULL, 1, &handle) == OS_OK);
        CHECK(OS_Suspend(high) == OS_OK);
        CHECK(OS_Suspend(medium) == OS_OK);
    } else {
        CHECK(strcmp(argv[1], "H09") == 0);
        CHECK(OS_QueueInit(&queue, storage, sizeof(storage), sizeof(storage[0])) == OS_OK);
        CHECK(OS_CreateTask(queue_consumer, NULL, 3, &high) == OS_OK);
        CHECK(OS_CreateTask(queue_producer, NULL, 2, &handle) == OS_OK);
    }

    printf("%s\n", argv[1]);
    (void)OS_Start();
    CHECK(false);
}
