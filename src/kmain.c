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

void kmain(void)
{
    serial_init();
    console_init();

    console_puts("LinOS-Lite booting...\n");
    serial_puts("[M1] serial ok\n");
    console_puts("[M1] console ok\n");
    console_puts("\n");

    kprintf("LinOS-Lite M2 - interrupts and devices\n");
    kprintf("Build: %s %s\n", __DATE__, __TIME__);
    kprintf("\n");

    gdt_init();
    idt_init();
    pic_init();
    pit_init();
    keyboard_init();
    cpu_sti();

    selftest();
    m2_selftest();

    kprintf("\nKERNEL READY\n");
    qemu_exit_success();

    for (;;)
        __asm__ __volatile__("hlt");
}
