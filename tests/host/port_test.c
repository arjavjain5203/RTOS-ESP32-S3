#define _XOPEN_SOURCE 700

#include "port.h"
#include "port_test.h"
#include "task.h"
#include "test.h"

#include <ucontext.h>

typedef struct {
    ucontext_t context;
    void *frame;
    void (*entry)(void);
    _Alignas(16) unsigned char stack[65536];
} TestContext;

static TestContext contexts[READY_CAPACITY + 1];
static TestContext *running;
static PortMask masked;

static TestContext *find_context(void *frame)
{
    for (size_t i = 0; i < sizeof(contexts) / sizeof(contexts[0]); ++i) {
        if (contexts[i].frame == frame) {
            return &contexts[i];
        }
    }
    return NULL;
}

static void enter(void)
{
    running->entry();
    port_panic();
}

void *port_prepare_stack(void *base, size_t size, void (*entry)(void))
{
    void *frame = (unsigned char *)base + size - 16;
    TestContext *existing = find_context(frame);
    TestContext *volatile slot = existing != NULL ? existing : find_context(NULL);
    CHECK(slot != NULL && slot != running);
    CHECK(getcontext(&slot->context) == 0);
    slot->frame = frame;
    slot->entry = entry;
    slot->context.uc_stack.ss_sp = slot->stack;
    slot->context.uc_stack.ss_size = sizeof(slot->stack);
    slot->context.uc_link = NULL;
    makecontext(&slot->context, enter, 0);
    return frame;
}

PortMask port_lock(void)
{
    PortMask previous = masked;
    masked = 1;
    return previous;
}

void port_unlock(PortMask mask)
{
    masked = mask;
}

static void dispatch(PortMask mask, bool tick)
{
    CHECK(masked && running != NULL);
    TestContext *previous = running;
    running = find_context(kernel_switch(previous->frame, tick));
    CHECK(running != NULL);
    port_unlock(mask);
    if (running != previous) {
        CHECK(swapcontext(&previous->context, &running->context) == 0);
    }
}

void port_switch(PortMask mask)
{
    dispatch(mask, false);
}

void test_tick(void)
{
    CHECK(!masked);
    dispatch(port_lock(), true);
}

_Noreturn void port_start(void *frame)
{
    CHECK(masked);
    running = find_context(frame);
    CHECK(running != NULL);
    port_unlock(0);
    setcontext(&running->context);
    port_panic();
}

_Noreturn void port_panic(void)
{
    fprintf(stderr, "Unexpected kernel panic\n");
    exit(EXIT_FAILURE);
}

_Noreturn void port_stack_fault(const void *frame)
{
    (void)frame;
    port_panic();
}

void port_idle(void)
{
    port_panic();
}
