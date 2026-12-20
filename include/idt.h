/* ---------------------------------------------------------------------------
 * Interrupt Descriptor Table and register frame
 * ------------------------------------------------------------------------- */
#ifndef LINO_IDT_H
#define LINO_IDT_H

#include "types.h"

/* Layout pushed by src/isr.asm before calling isr_handler(). */
typedef struct {
    u64 r15, r14, r13, r12;
    u64 r11, r10, r9, r8;
    u64 rbp, rdi, rsi, rdx;
    u64 rcx, rbx, rax;
    u64 vector, error;
    u64 rip, cs, rflags, rsp, ss;
} isr_regs_t;

extern u64 isr_gates[256];

void idt_init(void);
void isr_handler(isr_regs_t *regs);
u64 idt_last_exception(void);

#endif /* LINO_IDT_H */
