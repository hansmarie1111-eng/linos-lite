/* ---------------------------------------------------------------------------
 * 4-level paging maintenance. The 32-bit entry code builds the initial
 * identity map; this module splits the first 2 MiB into 4 KiB pages to create
 * an unmapped null guard and exposes page map/unmap helpers.
 * ------------------------------------------------------------------------- */
#include "paging.h"
#include "panic.h"
#include "printf.h"
#include "string.h"

#define PML4 ((volatile u64 *)(unsigned long long)PML4_ADDR)
#define PDPT ((volatile u64 *)(unsigned long long)PDPT_ADDR)
#define PD0  ((volatile u64 *)(unsigned long long)PD0_ADDR)
#define PT0  ((volatile u64 *)(unsigned long long)PT0_ADDR)

static void flush_tlb(void)
{
    __asm__ __volatile__("mov %%cr3, %%rax; mov %%rax, %%cr3" ::: "rax", "memory");
}

void paging_init(void)
{
    volatile u64 *pd0 = PD0;
    volatile u64 *pt0 = PT0;

    /* On the real boot path the 32-bit entry code already built these tables.
     * When the harness starts at kmain they are empty, so initialise them
     * here. Never clear live tables while paging is active. */
    if ((PML4[0] & PAGE_PRESENT) == 0) {
        memset((void *)(unsigned long long)PML4_ADDR, 0, 6 * 4096);
        PML4[0] = (u64)(unsigned long long)PDPT_ADDR | PAGE_PRESENT | PAGE_RW;
        for (u64 index = 0; index < 4; index++) {
            u64 table = PD0_ADDR + index * 4096;
            PDPT[index] = table | PAGE_PRESENT | PAGE_RW;
            volatile u64 *pd = (volatile u64 *)(unsigned long long)table;
            for (u64 entry = 0; entry < 2048; entry++)
                pd[entry] = index * 0x40000000ULL + entry * 0x200000ULL + 0x83ULL;
        }
    }

    memset((void *)(unsigned long long)PT0_ADDR, 0, 4096);
    for (u64 index = 1; index < 512; index++)
        pt0[index] = (index << 12) | PAGE_PRESENT | PAGE_RW;

    /* Replace the 2 MiB mapping of 0-2 MiB with a 4 KiB page table. */
    pd0[0] = (u64)(unsigned long long)PT0_ADDR | PAGE_PRESENT | PAGE_RW;
    flush_tlb();

    kprintf("[M3] paging ok\n");
    if (paging_null_guard_ok())
        kprintf("[M3] null guard ok\n");
    else
        panic("null guard page is mapped");
}

int paging_map_page(u64 virtual_addr, u64 physical_addr, u64 flags)
{
    if ((virtual_addr & 0xFFF) != 0 || virtual_addr >= 0x200000)
        return 0;

    PT0[virtual_addr >> 12] =
        (physical_addr & ~0xFFFULL) | (flags & 0xFFFULL) | PAGE_PRESENT;
    flush_tlb();
    return 1;
}

int paging_unmap_page(u64 virtual_addr)
{
    if ((virtual_addr & 0xFFF) != 0 || virtual_addr >= 0x200000)
        return 0;

    PT0[virtual_addr >> 12] = 0;
    flush_tlb();
    return 1;
}

int paging_is_mapped(u64 virtual_addr)
{
    if (virtual_addr < 0x200000)
        return (PT0[virtual_addr >> 12] & PAGE_PRESENT) != 0;

    u64 pml4_index = (virtual_addr >> 39) & 0x1FF;
    u64 pdpt_index = (virtual_addr >> 30) & 0x1FF;
    u64 pd_index = (virtual_addr >> 21) & 0x1FF;

    if ((PML4[pml4_index] & PAGE_PRESENT) == 0)
        return 0;
    volatile u64 *pdpt = (volatile u64 *)(unsigned long long)(PML4[pml4_index] & ~0xFFFULL);
    if ((pdpt[pdpt_index] & PAGE_PRESENT) == 0)
        return 0;
    volatile u64 *pd = (volatile u64 *)(unsigned long long)(pdpt[pdpt_index] & ~0xFFFULL);
    return (pd[pd_index] & PAGE_PRESENT) != 0;
}

u64 paging_mapped_physical(u64 virtual_addr)
{
    if ((virtual_addr & 0xFFF) != 0 || virtual_addr >= 0x200000)
        return 0;
    if ((PT0[virtual_addr >> 12] & PAGE_PRESENT) == 0)
        return 0;
    return PT0[virtual_addr >> 12] & ~0xFFFULL;
}

int paging_null_guard_ok(void)
{
    return PT0[0] == 0 && (PD0[0] & 0x80) == 0;
}

void page_fault_handler(isr_regs_t *regs)
{
    u64 address;

    __asm__ __volatile__("mov %%cr2, %0" : "=r"(address));
    kprintf("\n[PANIC] page fault at 0x%lX error=0x%lX rip=0x%lX\n",
            (unsigned long long)address,
            (unsigned long long)regs->error,
            (unsigned long long)regs->rip);
    panic("page fault");
}
