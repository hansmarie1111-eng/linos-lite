/* ---------------------------------------------------------------------------
 * GDT with flat 64-bit kernel and user descriptors.
 * ------------------------------------------------------------------------- */
#include "gdt.h"
#include "printf.h"

typedef struct __attribute__((packed)) {
    u16 limit;
    u64 base;
} gdtr_t;

extern void gdt_flush(gdtr_t *gdtr);

static u64 gdt_entries[6] = {
    0x0000000000000000ULL,      /* null */
    0x00AF9A000000FFFFULL,      /* 0x08: 64-bit kernel code */
    0x00CF92000000FFFFULL,      /* 0x10: kernel data */
    0x00AFFA000000FFFFULL,      /* 0x18: 64-bit user code */
    0x00CFF2000000FFFFULL,      /* 0x20: user data */
    0x0000000000000000ULL       /* reserved */
};

static gdtr_t gdt_pointer;

void gdt_init(void)
{
    gdt_pointer.limit = (u16)(sizeof(gdt_entries) - 1);
    gdt_pointer.base = (u64)(unsigned long long)gdt_entries;
    gdt_flush(&gdt_pointer);
    kprintf("[M2] gdt ok\n");
}
