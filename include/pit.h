/* ---------------------------------------------------------------------------
 * Programmable Interval Timer (channel 0, periodic mode)
 * ------------------------------------------------------------------------- */
#ifndef LINO_PIT_H
#define LINO_PIT_H

#include "types.h"

#define PIT_HZ 100

void pit_init(void);
u64 pit_ticks(void);
void pit_on_tick(void);

#endif /* LINO_PIT_H */
