/* ---------------------------------------------------------------------------
 * IDT, ISR dispatch and exception reporting.
 * ------------------------------------------------------------------------- */
#include "idt.h"
#include "io.h"
#include "pic.h"
#include "pit.h"
#include "keyboard.h"
#include "paging.h"
#include "sched.h"
#include "panic.h"
#include "printf.h"
#include "string.h"

typedef struct __attribute__((packed)) {
    u16 offset_low;
    u16 selector;
    u8 ist;
    u8 flags;
    u16 offset_mid;
    u32 offset_high;
    u32 reserved;
} idt_entry_t;

typedef struct __attribute__((packed)) {
    u16 limit;
    u64 base;
} idtr_t;

extern void idt_flush(idtr_t *idtr);

static idt_entry_t idt[256] __attribute__((aligned(16)));
static idtr_t idt_pointer;

static volatile u64 last_exception;

static void idt_set_gate(u8 vector, u64 address, u8 selector, u8 flags)
{
    idt_entry_t *gate = &idt[vector];

    gate->offset_low = (u16)(address & 0xFFFF);
    gate->offset_mid = (u16)((address >> 16) & 0xFFFF);
    gate->offset_high = (u32)(address >> 32);
    gate->selector = selector;
    gate->ist = 0;
    gate->flags = flags;
    gate->reserved = 0;
}

void idt_init(void)
{
    memset(idt, 0, sizeof(idt));
    for (u16 vector = 0; vector < 256; vector++)
        idt_set_gate((u8)vector, isr_gates[vector], 0x08, 0x8E);
    idt_pointer.limit = (u16)(sizeof(idt) - 1);
    idt_pointer.base = (u64)(unsigned long long)idt;
    idt_flush(&idt_pointer);
    kprintf("[M2] idt ok\n");
}

u64 idt_last_exception(void)
{
    return last_exception;
}

void isr_handler(isr_regs_t *regs)
{
    u64 vector = regs->vector;

    if (vector == 0x20) {
        pit_on_tick();
        sched_tick();
        pic_eoi(PIC_IRQ_TIMER);
        return;
    }
    if (vector == 0x21) {
        keyboard_on_irq();
        pic_eoi(PIC_IRQ_KEYBOARD);
        return;
    }
    if (vector >= 0x20 && vector < 0x30) {
        kprintf("[M2] unexpected irq %u\n", (unsigned)vector);
        pic_eoi((u8)(vector - 0x20));
        return;
    }
    if (vector == 14) {
        last_exception = vector;
        page_fault_handler(regs);
        return;
    }

    last_exception = vector;
    panic_exception(regs);
}
