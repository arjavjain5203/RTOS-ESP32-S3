#include "ready.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);     \
            exit(EXIT_FAILURE);                                                \
        }                                                                      \
    } while (0)

static void expect_pop(ReadyQueue *queue, ReadyId expected)
{
    ReadyId actual = READY_NONE;
    CHECK(ready_pop(queue, &actual));
    CHECK(actual == expected);
}

static void empty(ReadyQueue *queue)
{
    ReadyId output = 17;
    CHECK(!ready_pop(queue, &output));
    CHECK(!ready_pop(queue, &output));
    CHECK(output == 17);
    CHECK(queue->count == 0);
}

static void round_robin(ReadyQueue *queue)
{
    CHECK(ready_push(queue, 0, 2));
    CHECK(ready_push(queue, 1, 2));
    const ReadyId expected[] = {0, 1, 0, 1};
    for (size_t i = 0; i < sizeof(expected); ++i) {
        expect_pop(queue, expected[i]);
        CHECK(queue->count == 1);
        CHECK(ready_push(queue, expected[i], 2));
        CHECK(queue->count == 2);
    }
}

static void priorities(ReadyQueue *queue)
{
    CHECK(ready_push(queue, 0, 1));
    CHECK(ready_push(queue, 1, 4));
    CHECK(ready_push(queue, 2, 4));
    expect_pop(queue, 1);
    expect_pop(queue, 2);
    expect_pop(queue, 0);
    empty(queue);
}

static void expect_rejection(ReadyQueue *queue, ReadyId id, uint8_t priority)
{
    unsigned char before[sizeof(*queue)];
    memcpy(before, queue, sizeof(before));
    CHECK(!ready_push(queue, id, priority));
    CHECK(memcmp(before, queue, sizeof(before)) == 0);
}

static void capacity_and_reuse(ReadyQueue *queue)
{
    CHECK(ready_push(queue, 0, 2));
    expect_rejection(queue, 0, 3);
    expect_rejection(queue, READY_ID_LIMIT, 2);
    expect_rejection(queue, 1, 0);
    expect_rejection(queue, 1, 5);

    for (ReadyId id = 1; id < READY_CAPACITY; ++id) {
        CHECK(ready_push(queue, id, 2));
    }
    expect_rejection(queue, READY_CAPACITY, 2);

    const ReadyId rotated = READY_CAPACITY / 2;
    for (ReadyId id = 0; id < rotated; ++id) {
        expect_pop(queue, id);
        CHECK(ready_push(queue, id, 2));
    }
    for (ReadyId offset = 0; offset < READY_CAPACITY; ++offset) {
        expect_pop(queue, (ReadyId)((offset + rotated) % READY_CAPACITY));
    }
    empty(queue);
}

int main(int argc, char **argv)
{
    const struct {
        const char *id;
        void (*run)(ReadyQueue *);
    } cases[] = {
        {"H01", empty},
        {"H02", round_robin},
        {"H03", priorities},
        {"H04", capacity_and_reuse},
    };

    CHECK(argc == 2);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (strcmp(argv[1], cases[i].id) == 0) {
            ReadyQueue queue;
            ready_init(&queue);
            printf("%s\n", cases[i].id);
            cases[i].run(&queue);
            return EXIT_SUCCESS;
        }
    }
    return EXIT_FAILURE;
}
