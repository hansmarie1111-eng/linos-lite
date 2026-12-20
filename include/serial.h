/* ---------------------------------------------------------------------------
 * COM1 serial port (UART) driver, mirrored console output
 * ------------------------------------------------------------------------- */
#ifndef LINO_SERIAL_H
#define LINO_SERIAL_H

#include "types.h"

/* Initialise COM1 (0x3F8) at 115200 8N1. Call once before first use. */
void serial_init(void);

/* Put a single byte on COM1, blocking until the transmitter is ready. */
void serial_putc(char c);

/* Put a NUL-terminated string on COM1. */
void serial_puts(const char *s);

/* Read one byte from COM1. Returns 0 if no byte arrives before the poll limit. */
char serial_getc(void);

/* Low-level helpers, exposed for self-tests and the exit path. */
void serial_out(u16 port, u32 val);

#endif /* LINO_SERIAL_H */
