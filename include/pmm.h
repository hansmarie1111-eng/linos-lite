/* ---------------------------------------------------------------------------
 * Bitmap physical page allocator
 * ------------------------------------------------------------------------- */
#ifndef LINO_PMM_H
#define LINO_PMM_H

#include "types.h"

#define PMM_PAGE_SIZE 4096
#define PMM_POOL_START 0x00800000ULL      /* 8 MiB */
#define PMM_POOL_END   0x08000000ULL      /* 128 MiB */

void pmm_init(void);
u64 pmm_alloc_page(void);
void pmm_free_page(u64 physical);
u64 pmm_total_pages(void);
u64 pmm_used_pages(void);

#endif /* LINO_PMM_H */
