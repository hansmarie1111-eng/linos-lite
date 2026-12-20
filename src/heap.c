/* ---------------------------------------------------------------------------
 * Page-backed kernel heap: fixed-size 4 KiB chunks with explicit free.
 * ------------------------------------------------------------------------- */
#include "heap.h"
#include "pmm.h"
#include "printf.h"
#include "string.h"

#define HEAP_CAPACITY 128

static u64 pages[HEAP_CAPACITY];
static u8 used[HEAP_CAPACITY];
static u64 allocations;

void heap_init(void)
{
    memset(pages, 0, sizeof(pages));
    memset(used, 0, sizeof(used));
    allocations = 0;
    kprintf("[M3] heap ok (%u chunks)\n", (unsigned)HEAP_CAPACITY);
}

void *kmalloc(u64 size)
{
    if (size == 0 || size > PMM_PAGE_SIZE)
        return 0;

    for (u64 index = 0; index < HEAP_CAPACITY; index++) {
        if (used[index])
            continue;
        u64 physical = pmm_alloc_page();
        if (physical == 0)
            return 0;
        pages[index] = physical;
        used[index] = 1;
        allocations++;
        return (void *)(unsigned long long)physical;
    }
    return 0;
}

void kfree(void *ptr)
{
    if (ptr == 0)
        return;

    u64 address = (u64)(unsigned long long)ptr;
    for (u64 index = 0; index < HEAP_CAPACITY; index++) {
        if (!used[index] || pages[index] != address)
            continue;
        pmm_free_page(address);
        used[index] = 0;
        pages[index] = 0;
        allocations--;
        return;
    }
}

u64 heap_allocations(void)
{
    return allocations;
}

u64 heap_capacity(void)
{
    return HEAP_CAPACITY;
}
