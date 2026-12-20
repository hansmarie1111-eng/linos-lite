/* ---------------------------------------------------------------------------
 * PIC remapping: master 0x20-0x27, slave 0x28-0x2F.
 * ------------------------------------------------------------------------- */
#include "pic.h"
#include "io.h"
#include "printf.h"

#define PIC1_CMD  0x20
#define PIC1_DATA 0x21
#define PIC2_CMD  0xA0
#define PIC2_DATA 0xA1

static u8 current_mask = 0xFF;

void pic_init(void)
{
    io_outb(PIC1_CMD, 0x11);
    io_outb(PIC2_CMD, 0x11);
    io_outb(PIC1_DATA, 0x20);
    io_outb(PIC2_DATA, 0x28);
    io_outb(PIC1_DATA, 0x04);
    io_outb(PIC2_DATA, 0x02);
    io_outb(PIC1_DATA, 0x01);
    io_outb(PIC2_DATA, 0x01);

    current_mask = 0xFF;
    io_outb(PIC1_DATA, current_mask);
    io_outb(PIC2_DATA, 0xFF);
    pic_clear_mask(PIC_IRQ_TIMER);
    pic_clear_mask(PIC_IRQ_KEYBOARD);
    kprintf("[M2] pic ok\n");
}

void pic_set_mask(u8 irq)
{
    if (irq < 8) {
        current_mask |= (u8)(1u << irq);
        io_outb(PIC1_DATA, current_mask);
    } else if (irq < 16) {
        io_outb(PIC2_DATA, (u8)(0xFF & ~(1u << (irq - 8))));
    }
}

void pic_clear_mask(u8 irq)
{
    if (irq < 8) {
        current_mask &= (u8)~(1u << irq);
        io_outb(PIC1_DATA, current_mask);
    } else if (irq < 16) {
        io_outb(PIC2_DATA, (u8)(0xFF & ~(1u << (irq - 8))));
    }
}

void pic_eoi(u8 vector)
{
    io_outb(PIC1_CMD, 0x20);
    if (vector >= 0x28)
        io_outb(PIC2_CMD, 0x20);
}
