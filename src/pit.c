/* ---------------------------------------------------------------------------
 * PIT channel 0 in rate generator mode, driven at PIT_HZ.
 * ------------------------------------------------------------------------- */
#include "pit.h"
#include "io.h"
#include "printf.h"

#define PIT_CMD   0x43
#define PIT_CH0   0x40
#define PIT_DIVISOR 11931        /* 1193182 Hz / ~100 Hz */

static volatile u64 ticks;

void pit_init(void)
{
    u16 divisor = PIT_DIVISOR;

    ticks = 0;
    io_outb(PIT_CMD, 0x36);      /* channel 0, lo/hi, mode 3, binary */
    io_outb(PIT_CH0, (u8)(divisor & 0xFF));
    io_outb(PIT_CH0, (u8)(divisor >> 8));
    kprintf("[M2] pit ok (%u Hz)\n", (unsigned)PIT_HZ);
}

void pit_on_tick(void)
{
    ticks++;
}

u64 pit_ticks(void)
{
    return ticks;
}
