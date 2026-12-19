/* ---------------------------------------------------------------------------
 * Clean termination helpers for QEMU (isa-debug-exit device).
 * Configure QEMU with: -device isa-debug-exit,iobase=0xf4,iosize=0x04
 * Exit code seen by host is (value << 1) | 1.
 * ------------------------------------------------------------------------- */
#ifndef LINO_EXIT_H
#define LINO_EXIT_H

#include "types.h"

void qemu_exit(u8 code);
void qemu_exit_success(void);
void qemu_exit_fail(void);
void kernel_exit(u32 code);
void kernel_fatal(const char *msg);

#endif
