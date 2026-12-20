/* ---------------------------------------------------------------------------
 * 4-level paging helpers (identity-mapped kernel)
 * ------------------------------------------------------------------------- */
#ifndef LINO_PAGING_H
#define LINO_PAGING_H

#include "types.h"
#include "idt.h"

#define PAGE_PRESENT 0x1
#define PAGE_RW      0x2
#define PAGE_USER    0x4

#define PML4_ADDR 0x01000000ULL
#define PDPT_ADDR 0x01001000ULL
#define PD0_ADDR  0x01002000ULL
#define PT0_ADDR  0x01006000ULL

void paging_init(void);
int paging_map_page(u64 virtual_addr, u64 physical_addr, u64 flags);
int paging_unmap_page(u64 virtual_addr);
int paging_is_mapped(u64 virtual_addr);
u64 paging_mapped_physical(u64 virtual_addr);
int paging_null_guard_ok(void);
void page_fault_handler(isr_regs_t *regs);

#endif /* LINO_PAGING_H */
