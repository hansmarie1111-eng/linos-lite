/* ---------------------------------------------------------------------------
 * Cooperative kernel scheduler, sleep and wait queues
 * ------------------------------------------------------------------------- */
#ifndef LINO_SCHED_H
#define LINO_SCHED_H

#include "types.h"

#define SCHED_MAX_THREADS 8

typedef void (*thread_entry_t)(void *arg);

typedef struct {
    int waiters[SCHED_MAX_THREADS];
    u32 count;
} wait_queue_t;

void sched_init(void);
int sched_create(const char *name, thread_entry_t entry, void *arg);
void sched_yield(void);
void sched_sleep(u64 ticks);
void sched_tick(void);
void sched_selftest(void);
void sched_ps(void);
u64 sched_thread_count(void);

void waitqueue_init(wait_queue_t *queue);
void waitqueue_wait(wait_queue_t *queue);
void waitqueue_wake(wait_queue_t *queue);

#endif /* LINO_SCHED_H */
