/* ---------------------------------------------------------------------------
 * x86 I/O port and CPU flag helpers
 * ------------------------------------------------------------------------- */
#ifndef LINO_IO_H
#define LINO_IO_H

#include "types.h"

static inline u8 io_inb(u16 port)
{
    u8 value;
    __asm__ __volatile__("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void io_outb(u16 port, u8 value)
{
    __asm__ __volatile__("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline void io_wait(void)
{
    io_outb(0x80, 0);
}

static inline void cpu_cli(void)
{
    __asm__ __volatile__("cli" ::: "memory");
}

static inline void cpu_sti(void)
{
    __asm__ __volatile__("sti" ::: "memory");
}

static inline u64 cpu_read_cr0(void)
{
    u64 value;
    __asm__ __volatile__("mov %%cr0, %0" : "=r"(value));
    return value;
}

static inline u64 cpu_read_cr3(void)
{
    u64 value;
    __asm__ __volatile__("mov %%cr3, %0" : "=r"(value));
    return value;
}

#endif /* LINO_IO_H */
