/* ---------------------------------------------------------------------------
 * Clean-termination helpers for QEMU (isa-debug-exit).
 * ------------------------------------------------------------------------- */
#include "exit.h"
#include "serial.h"
#include "printf.h"

#define ISA_DEBUG_EXIT_PORT 0xF4

void qemu_exit(u8 code)
{
    /* isa-debug-exit: host exit code becomes (code << 1) | 1 */
    serial_out(ISA_DEBUG_EXIT_PORT, code);
    for (;;) {
        __asm__ __volatile__("hlt");
    }
}

void qemu_exit_success(void)
{
    qemu_exit(0x10);
}

void qemu_exit_fail(void)
{
    qemu_exit(0x11);
}

void kernel_exit(u32 code)
{
    qemu_exit((u8)code);
}

void kernel_fatal(const char *msg)
{
    kprintf("\n[!!] FATAL: %s\n", msg);
    qemu_exit_fail();
}
