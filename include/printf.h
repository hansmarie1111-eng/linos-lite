/* ---------------------------------------------------------------------------
 * Freestanding printf-style formatting to the console
 * ------------------------------------------------------------------------- */
#ifndef LINO_PRINTF_H
#define LINO_PRINTF_H

#include "types.h"

/* Print a formatted string to the console.
 * Supported conversions: %c %s %d %i %u %x %X %p %l (length modifier for
 * 64-bit) and %% for a literal percent.
 * Returns the number of characters that would have been written. */
int kprintf(const char *fmt, ...);

#endif /* LINO_PRINTF_H */
