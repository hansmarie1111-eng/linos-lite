/* ---------------------------------------------------------------------------
 * Page-backed kernel heap
 * ------------------------------------------------------------------------- */
#ifndef LINO_HEAP_H
#define LINO_HEAP_H

#include "types.h"

void heap_init(void);
void *kmalloc(u64 size);
void kfree(void *ptr);
u64 heap_allocations(void);
u64 heap_capacity(void);

#endif /* LINO_HEAP_H */
