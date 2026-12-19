/* ---------------------------------------------------------------------------
 * VGA text-mode console (80x25 @ 0xB8000) with COM1 serial mirroring
 * ------------------------------------------------------------------------- */
#ifndef LINO_CONSOLE_H
#define LINO_CONSOLE_H

#include "types.h"

#define CONSOLE_COLS 80
#define CONSOLE_ROWS 25

/* Initialise the text console and reset the cursor. */
void console_init(void);

/* Write one character, mirroring to the serial port. */
void console_putc(char c);

/* Write a NUL-terminated string, mirroring to the serial port. */
void console_puts(const char *s);

/* Clear the whole screen (and cursor). */
void console_clear(void);

/* Force a cursor paint to hardware. */
void console_sync_cursor(void);

#endif /* LINO_CONSOLE_H */
