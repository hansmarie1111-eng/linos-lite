/* ---------------------------------------------------------------------------
 * Cooperative kernel threads.
 *
 * Threads keep their own stacks and are switched by src/isr.asm:context_switch.
 * The PIT tick only wakes sleepers; switching happens at explicit yield points,
 * which keeps the scheduler deterministic under both QEMU and the Unicorn test.
 * ------------------------------------------------------------------------- */
#include "sched.h"
#include "pit.h"
#include "heap.h"
#include "io.h"
#include "printf.h"
#include "string.h"

enum {
    THREAD_FREE,
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_SLEEPING,
    THREAD_WAITING,
    THREAD_DONE
};

typedef struct {
    int state;
    char name[24];
    u64 rsp;
    u64 stack_base;
    u64 wake_tick;
    thread_entry_t entry;
    void *arg;
} thread_t;

extern void context_switch(u64 *old_rsp, u64 new_rsp);

static thread_t threads[SCHED_MAX_THREADS];
static int current_thread;
static u64 thread_count;

static const char *state_name(int state)
{
    switch (state) {
    case THREAD_FREE:    return "free";
    case THREAD_READY:   return "ready";
    case THREAD_RUNNING: return "running";
    case THREAD_SLEEPING:return "sleeping";
    case THREAD_WAITING: return "waiting";
    case THREAD_DONE:    return "done";
    default:             return "unknown";
    }
}

static int find_next_ready(int current)
{
    for (u64 offset = 1; offset < SCHED_MAX_THREADS; offset++) {
        int index = (int)((current + offset) % SCHED_MAX_THREADS);
        if (threads[index].state == THREAD_READY)
            return index;
    }
    return -1;
}

void sched_init(void)
{
    memset(threads, 0, sizeof(threads));
    current_thread = 0;
    thread_count = 1;
    strcpy(threads[0].name, "main");
    threads[0].state = THREAD_RUNNING;
    kprintf("[M5] scheduler ok\n");
}

static void thread_trampoline(void)
{
    thread_t *thread = &threads[current_thread];

    if (thread->entry)
        thread->entry(thread->arg);
    if (thread_count > 1)
        thread_count--;
    thread->state = THREAD_DONE;
    for (;;)
        sched_yield();
}

int sched_create(const char *name, thread_entry_t entry, void *arg)
{
    int slot = -1;

    for (int index = 1; index < SCHED_MAX_THREADS; index++) {
        if (threads[index].state == THREAD_FREE || threads[index].state == THREAD_DONE) {
            slot = index;
            break;
        }
    }
    if (slot < 0)
        return -1;

    if (threads[slot].state == THREAD_DONE && threads[slot].stack_base != 0)
        kfree((void *)(unsigned long long)threads[slot].stack_base);

    u64 base = (u64)(unsigned long long)kmalloc(4096);
    if (base == 0)
        return -1;

    u64 *stack = (u64 *)(unsigned long long)(base + 4096);
    stack -= 9;                 /* eight saved registers + trampoline address */
    for (u64 index = 0; index < 8; index++)
        stack[index] = 0;
    stack[8] = (u64)(unsigned long long)thread_trampoline;

    memset(&threads[slot], 0, sizeof(threads[slot]));
    u64 name_length = strlen(name);
    if (name_length >= sizeof(threads[slot].name))
        name_length = sizeof(threads[slot].name) - 1;
    for (u64 index = 0; index < name_length; index++)
        threads[slot].name[index] = name[index];
    threads[slot].name[name_length] = 0;
    threads[slot].state = THREAD_READY;
    threads[slot].rsp = (u64)(unsigned long long)stack;
    threads[slot].stack_base = base;
    threads[slot].entry = entry;
    threads[slot].arg = arg;
    thread_count++;
    return slot;
}

void sched_yield(void)
{
    thread_t *old = &threads[current_thread];
    int next;

    if (old->state == THREAD_RUNNING)
        old->state = THREAD_READY;
    next = find_next_ready(current_thread);
    if (next < 0) {
        old->state = THREAD_RUNNING;
        return;
    }

    current_thread = next;
    threads[next].state = THREAD_RUNNING;
    context_switch(&old->rsp, threads[next].rsp);
    current_thread = (int)(old - threads);
}

void sched_sleep(u64 ticks)
{
    threads[current_thread].wake_tick = pit_ticks() + ticks;
    threads[current_thread].state = THREAD_SLEEPING;
    sched_yield();
}

void sched_tick(void)
{
    u64 now = pit_ticks();

    for (int index = 0; index < SCHED_MAX_THREADS; index++) {
        if (threads[index].state == THREAD_SLEEPING &&
            threads[index].wake_tick <= now)
            threads[index].state = THREAD_READY;
    }
}

void waitqueue_init(wait_queue_t *queue)
{
    memset(queue, 0, sizeof(*queue));
}

void waitqueue_wait(wait_queue_t *queue)
{
    if (queue->count >= SCHED_MAX_THREADS)
        return;
    queue->waiters[queue->count++] = current_thread;
    threads[current_thread].state = THREAD_WAITING;
    sched_yield();
}

void waitqueue_wake(wait_queue_t *queue)
{
    for (u32 index = 0; index < queue->count; index++) {
        int thread = queue->waiters[index];
        if (threads[thread].state == THREAD_WAITING)
            threads[thread].state = THREAD_READY;
    }
    queue->count = 0;
}

u64 sched_thread_count(void)
{
    return thread_count;
}

void sched_ps(void)
{
    for (int index = 0; index < SCHED_MAX_THREADS; index++) {
        if (threads[index].state == THREAD_FREE)
            continue;
        kprintf("%d %s %s\n", index, threads[index].name,
                state_name(threads[index].state));
    }
}

static wait_queue_t test_queue;
static char test_log[32];
static u64 test_log_length;

static void test_log_char(char c)
{
    if (test_log_length + 1 < sizeof(test_log))
        test_log[test_log_length++] = c;
}

static void thread_a(void *arg)
{
    (void)arg;
    test_log_char('A');
    sched_sleep(2);
    test_log_char('a');
    waitqueue_wait(&test_queue);
    test_log_char('b');
}

static void thread_b(void *arg)
{
    (void)arg;
    test_log_char('B');
    sched_yield();
    test_log_char('c');
}

void sched_selftest(void)
{
    int failed = 0;

    cpu_cli();
    memset(test_log, 0, sizeof(test_log));
    test_log_length = 0;
    waitqueue_init(&test_queue);

    int a = sched_create("test-a", thread_a, 0);
    int b = sched_create("test-b", thread_b, 0);
    if (a < 0 || b < 0)
        failed++;
    else {
        sched_yield();
        sched_yield();
        pit_on_tick();
        sched_tick();
        pit_on_tick();
        sched_tick();
        sched_yield();
        waitqueue_wake(&test_queue);
        sched_yield();
    }

    test_log[test_log_length] = 0;
    if (strcmp(test_log, "ABcab") != 0)
        failed++;
    kprintf("[M5] scheduler self-test: %s (order=%s)\n",
            failed ? "FAIL" : "PASS", test_log);
    cpu_sti();
}
