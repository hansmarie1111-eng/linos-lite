/* ---------------------------------------------------------------------------
 * COM1 serial (UART) driver — mirrored console output, 115200 8N1.
 * ------------------------------------------------------------------------- */
#include "serial.h"

#define COM1_BASE 0x3F8

static u16 in_port(u16 port)
{
    u8 val;
    __asm__ __volatile__("inb %1, %0" : "=a"(val) : "Nd"(port));
    return (u16)val;
}

void serial_out(u16 port, u32 val)
{
    __asm__ __volatile__("outb %0, %1" : : "a"((u8)val), "Nd"(port));
}

void serial_init(void)
{
    /* Disable interrupts and the receiver FIFO, set the divisor. */
    serial_out(COM1_BASE + 1, 0x00);
    serial_out(COM1_BASE + 3, 0x80);          /* DLAB high bit set          */
    serial_out(COM1_BASE + 0, 0x01);          /* divisor = 1  (115200)     */
    serial_out(COM1_BASE + 1, 0x00);
    serial_out(COM1_BASE + 3, 0x03);          /* 8 data, no parity, 1 stop */
}

void serial_putc(char c)
{
    if (c == '\n')
        serial_putc('\r');

    /* Wait until the transmitter holding register is empty (LSR bit 5). */
    while ((in_port(COM1_BASE + 5) & 0x20) == 0)
        ;
    serial_out(COM1_BASE + 0, (u32)(u8)c);
}

void serial_puts(const char *s)
{
    while (*s)
        serial_putc(*s++);
}

char serial_getc(void)
{
    u32 guard = 0;

    while ((in_port(COM1_BASE + 5) & 0x01) == 0) {
        if (++guard >= 200000000u)
            return 0;
    }
    return (char)in_port(COM1_BASE);
}
