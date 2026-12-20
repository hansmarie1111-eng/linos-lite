/* ---------------------------------------------------------------------------
 * Bitmap PMM. The pool is a fixed 8-128 MiB region of physical RAM; the early
 * identity mapping already covers it, so allocated pages are usable directly.
 * ------------------------------------------------------------------------- */
#include "pmm.h"
#include "printf.h"
#include "string.h"

#define PAGE_COUNT ((PMM_POOL_END - PMM_POOL_START) / PMM_PAGE_SIZE)
#define BITMAP_BYTES ((PAGE_COUNT + 7) / 8)

static u8 bitmap[BITMAP_BYTES];
static u64 used_pages;

static int bit_get(u64 index)
{
    return (bitmap[index >> 3] >> (index & 7)) & 1;
}

static void bit_set(u64 index)
{
    bitmap[index >> 3] |= (u8)(1u << (index & 7));
}

static void bit_clear(u64 index)
{
    bitmap[index >> 3] &= (u8)~(1u << (index & 7));
}

void pmm_init(void)
{
    memset(bitmap, 0, sizeof(bitmap));
    used_pages = 0;
    kprintf("[M3] pmm ok (%u pages)\n", (unsigned)PAGE_COUNT);
}

u64 pmm_alloc_page(void)
{
    for (u64 index = 0; index < PAGE_COUNT; index++) {
        if (bit_get(index))
            continue;
        bit_set(index);
        used_pages++;
        u64 physical = PMM_POOL_START + index * PMM_PAGE_SIZE;
        memset((void *)(unsigned long long)physical, 0, PMM_PAGE_SIZE);
        return physical;
    }
    return 0;
}

void pmm_free_page(u64 physical)
{
    if (physical < PMM_POOL_START || physical >= PMM_POOL_END)
        return;
    if (((physical - PMM_POOL_START) & (PMM_PAGE_SIZE - 1)) != 0)
        return;

    u64 index = (physical - PMM_POOL_START) / PMM_PAGE_SIZE;
    if (!bit_get(index))
        return;
    bit_clear(index);
    used_pages--;
}

u64 pmm_total_pages(void)
{
    return PAGE_COUNT;
}

u64 pmm_used_pages(void)
{
    return used_pages;
}
