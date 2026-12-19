/* ---------------------------------------------------------------------------
 * Kernel main (M1): serial + VGA console bring-up, basic self-tests.
 * ------------------------------------------------------------------------- */
#include "types.h"
#include "serial.h"
#include "console.h"
#include "printf.h"
#include "string.h"
#include "exit.h"

static void selftest(void)
{
    int failed = 0;

    /* 1. 64-bit integer formatting. */
    u64 big = 0xDEADBEEFULL;
    kprintf("[test] u64 hex  = 0x%lX  (expect 0xDEADBEEF)\n", (unsigned long long)big);
    if (big != 0xDEADBEEFULL)
        failed++;

    /* 2. signed integers. */
    kprintf("[test] int32    = %d (expect -42), %ld (expect 2000000000)\n",
            (int)-42, (long)2000000000L);

    /* 3. pointer printing. */
    static char probe = 'q';
    kprintf("[test] ptr      = %p (probe=%c)\n", (void *)&probe, probe);

    /* 4. memory helpers. */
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

void kmain(void)
{
    serial_init();
    console_init();

    console_puts("LinOS-Lite booting...\n");
    serial_puts("[M1] serial ok\n");
    console_puts("[M1] console ok\n");
    console_puts("\n");

    kprintf("LinOS-Lite M1 - boot + console + serial\n");
    kprintf("Build: %s %s\n", __DATE__, __TIME__);
    kprintf("\n");

    selftest();

    kprintf("\nKERNEL READY\n");

    /* Exit QEMU cleanly when run under isa-debug-exit. */
    qemu_exit_success();

    /* If not running under QEMU debug-exit, just halt. */
    for (;;) {
        __asm__ __volatile__("hlt");
    }
}
