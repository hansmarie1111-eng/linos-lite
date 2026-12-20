/* ---------------------------------------------------------------------------
 * Kernel main (M2): console/serial, descriptor tables, PIC/PIT, keyboard.
 * ------------------------------------------------------------------------- */
#include "types.h"
#include "serial.h"
#include "console.h"
#include "printf.h"
#include "string.h"
#include "exit.h"
#include "io.h"
#include "gdt.h"
#include "idt.h"
#include "pic.h"
#include "pit.h"
#include "keyboard.h"
#include "pmm.h"
#include "paging.h"
#include "heap.h"
#include "vfs.h"
#include "shell.h"
#include "sched.h"

static void selftest(void)
{
    int failed = 0;

    u64 big = 0xDEADBEEFULL;
    kprintf("[test] u64 hex  = 0x%lX  (expect 0xDEADBEEF)\n", (unsigned long long)big);
    if (big != 0xDEADBEEFULL)
        failed++;

    kprintf("[test] int32    = %d (expect -42), %ld (expect 2000000000)\n",
            (int)-42, (long long)2000000000LL);

    static char probe = 'q';
    kprintf("[test] ptr      = %p (probe=%c)\n", (void *)&probe, probe);

    char buf[32];
    memset(buf, 0, sizeof(buf));
    memcpy(buf, "hello", 5);
    if (strcmp(buf, "hello") != 0 || strlen(buf) != 5)
        failed++;
    kprintf("[test] string   = '%s' len=%u\n", buf, (unsigned)strlen(buf));

    if (failed == 0)
        kprintf("selftest: PASS\n");
    else
        kprintf("selftest: FAIL (%d)\n", failed);
}

static void m2_selftest(void)
{
    int failed = 0;

    keyboard_inject(0x1E);      /* scancode for 'a' */
    if (keyboard_getc() != 'a')
        failed++;
    if (keyboard_available())
        failed++;
    if (idt_last_exception() != 0)
        failed++;

    kprintf("[M2] keyboard queue test: %s\n", failed ? "FAIL" : "PASS");
}

static void m3_selftest(void)
{
    int failed = 0;
    const u64 test_virtual = 0x001FF000ULL;

    u64 physical = pmm_alloc_page();
    if (physical == 0 || !paging_is_mapped(physical))
        failed++;
    if (!paging_map_page(test_virtual, physical, PAGE_PRESENT | PAGE_RW))
        failed++;

    if (paging_mapped_physical(test_virtual) != physical)
        failed++;

    /* Only exercise CPU translation when paging is actually enabled. The
     * Unicorn harness starts at kmain with flat addressing for portability. */
    if ((cpu_read_cr0() & 0x80000000ULL) != 0) {
        volatile u64 *mapped = (volatile u64 *)(unsigned long long)test_virtual;
        volatile u64 *direct = (volatile u64 *)(unsigned long long)physical;
        *mapped = 0xABCDEF0123456789ULL;
        if (*direct != 0xABCDEF0123456789ULL)
            failed++;
    }

    paging_unmap_page(test_virtual);
    if (paging_is_mapped(test_virtual))
        failed++;
    paging_map_page(test_virtual, test_virtual, PAGE_PRESENT | PAGE_RW);
    pmm_free_page(physical);

    u8 *a = (u8 *)kmalloc(16);
    u8 *b = (u8 *)kmalloc(64);
    if (a == 0 || b == 0)
        failed++;
    else {
        memset(a, 0x5A, 16);
        memset(b, 0xA5, 64);
        if (a[0] != 0x5A || a[15] != 0x5A || b[0] != 0xA5 || b[63] != 0xA5)
            failed++;
        kfree(a);
        kfree(b);
    }
    if (heap_allocations() != 0)
        failed++;
    if (!paging_null_guard_ok())
        failed++;

    kprintf("[M3] memory self-test: %s\n", failed ? "FAIL" : "PASS");
}

void kmain(void)
{
    serial_init();
    console_init();

    console_puts("LinOS-Lite booting...\n");
    serial_puts("[M1] serial ok\n");
    console_puts("[M1] console ok\n");
    console_puts("\n");

    kprintf("LinOS-Lite 1.0 - full milestone build\n");
    kprintf("Build: reproducible release\n");
    kprintf("\n");

    gdt_init();
    idt_init();
    pic_init();
    pit_init();
    keyboard_init();
    paging_init();
    pmm_init();
    heap_init();
    vfs_init();
    sched_init();
    cpu_sti();

    selftest();
    m2_selftest();
    m3_selftest();

    kprintf("\nKERNEL READY\n");
    kprintf("[M6] release checks ready\n");
    shell_run();

    for (;;)
        __asm__ __volatile__("hlt");
}
