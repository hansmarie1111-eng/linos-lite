/* ---------------------------------------------------------------------------
 * Freestanding kprintf() -> console. Supports %c %s %d %i %u %x %X %p %%%
 * and the 'l' length modifier for 64-bit integers.
 * ------------------------------------------------------------------------- */
#include "printf.h"
#include "console.h"
#include "string.h"
#include "types.h"

#include <stdarg.h>

/* Convert an unsigned 64-bit value into digits in [buf], return length. */
static u64 u64_to_str(char *buf, u64 v, u8 base, int upper)
{
    char tmp[24];
    u64 n = 0;
    const char *digits = upper ? "0123456789ABCDEF"
                               : "0123456789abcdef";

    do {
        u32 rem = (u32)(v % base);
        tmp[n++] = digits[rem];
        v /= base;
    } while (v);

    for (u64 i = 0; i < n; i++)
        buf[i] = tmp[n - 1 - i];
    buf[n] = 0;
    return n;
}

int kprintf(const char *fmt, ...)
{
    va_list ap;
    u64 written = 0;

    va_start(ap, fmt);
    while (*fmt) {
        char c = *fmt++;
        if (c != '%') {
            console_putc(c);
            written++;
            continue;
        }

        int upper = 0;
        int is_long = 0;
        char conv = *fmt++;
        if (conv == 'l') {
            is_long = 1;
            conv = *fmt++;
        }
        if (conv == 'X') {
            upper = 1;
            conv = 'x';
        }

        char numbuf[24];
        switch (conv) {
        case 'c':
            console_putc((char)va_arg(ap, int));
            written++;
            break;

        case 's': {
            const char *s = va_arg(ap, const char *);
            while (*s) {
                console_putc(*s++);
                written++;
            }
            break;
        }

        case 'd':
        case 'i': {
            i64 v = is_long
                ? (i64)va_arg(ap, long long)
                : (i32)va_arg(ap, int);
            if (v < 0) {
                console_putc('-');
                written++;
                v = -v;
            }
            u64 n = u64_to_str(numbuf, (u64)v, 10, 0);
            for (u64 i = 0; i < n; i++) {
                console_putc(numbuf[i]);
                written++;
            }
            break;
        }

        case 'u': {
            u64 v = is_long ? (u64)va_arg(ap, unsigned long long)
                            : (u32)va_arg(ap, unsigned);
            u64 n = u64_to_str(numbuf, v, 10, 0);
            for (u64 i = 0; i < n; i++) {
                console_putc(numbuf[i]);
                written++;
            }
            break;
        }

        case 'x': {
            u64 v = is_long ? (u64)va_arg(ap, unsigned long long)
                            : (u32)va_arg(ap, unsigned);
            u64 n = u64_to_str(numbuf, v, 16, upper);
            for (u64 i = 0; i < n; i++) {
                console_putc(numbuf[i]);
                written++;
            }
            break;
        }

        case 'p': {
            u64 v = va_arg(ap, u64);
            console_puts("0x");
            written += 2;
            u64 n = u64_to_str(numbuf, v, 16, 0);
            for (u64 i = 0; i < n; i++) {
                console_putc(numbuf[i]);
                written++;
            }
            break;
        }

        case '%':
            console_putc('%');
            written++;
            break;

        default:
            console_putc('%');
            console_putc(conv);
            written += 2;
            break;
        }
    }
    va_end(ap);
    return (int)written;
}
