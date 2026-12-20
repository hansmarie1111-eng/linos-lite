/* ---------------------------------------------------------------------------
 * Fatal error reporting. Panics are terminal: report, then signal QEMU.
 * ------------------------------------------------------------------------- */
#include "panic.h"
#include "exit.h"
#include "printf.h"

void panic(const char *message)
{
    kprintf("\n[PANIC] %s\n", message);
    qemu_exit_fail();
    for (;;)
        __asm__ __volatile__("hlt");
}

void panic_exception(isr_regs_t *regs)
{
    kprintf("\n[PANIC] exception vector=%u error=0x%lX rip=0x%lX\n",
            (unsigned)regs->vector,
            (unsigned long long)regs->error,
            (unsigned long long)regs->rip);
    qemu_exit_fail();
    for (;;)
        __asm__ __volatile__("hlt");
}
