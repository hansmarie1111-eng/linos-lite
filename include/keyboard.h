/* ---------------------------------------------------------------------------
 * PS/2 keyboard (scancode set 1) driver
 * ------------------------------------------------------------------------- */
#ifndef LINO_KEYBOARD_H
#define LINO_KEYBOARD_H

#include "types.h"

void keyboard_init(void);
void keyboard_on_irq(void);
void keyboard_inject(u8 scancode);
int keyboard_available(void);
char keyboard_getc(void);
u64 keyboard_pressed_count(void);

#endif /* LINO_KEYBOARD_H */
