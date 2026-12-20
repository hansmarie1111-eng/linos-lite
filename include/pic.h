/* ---------------------------------------------------------------------------
 * 8259A PIC (IRQs remapped to vectors 0x20-0x2F)
 * ------------------------------------------------------------------------- */
#ifndef LINO_PIC_H
#define LINO_PIC_H

#include "types.h"

#define PIC_IRQ_TIMER    0
#define PIC_IRQ_KEYBOARD 1

void pic_init(void);
void pic_set_mask(u8 irq);
void pic_clear_mask(u8 irq);
void pic_eoi(u8 vector);

#endif /* LINO_PIC_H */
