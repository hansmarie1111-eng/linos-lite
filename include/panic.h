/* ---------------------------------------------------------------------------
 * Kernel panic reporting
 * ------------------------------------------------------------------------- */
#ifndef LINO_PANIC_H
#define LINO_PANIC_H

#include "types.h"
#include "idt.h"

void panic(const char *message);
void panic_exception(isr_regs_t *regs);

#endif /* LINO_PANIC_H */
