/* ---------------------------------------------------------------------------
 * Minimal freestanding string / memory helpers (no libc).
 * ------------------------------------------------------------------------- */
#include "string.h"

void *memcpy(void *dst, const void *src, u64 n)
{
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;

    /* Fast path: align the copy to 8 bytes. */
    while (((u64)(unsigned long long)d & 7) && n) {
        *d++ = *s++;
        n--;
    }
    while (n >= 8) {
        *(u64 *)d = *(const u64 *)s;
        d += 8;
        s += 8;
        n -= 8;
    }
    while (n) {
        *d++ = *s++;
        n--;
    }
    return dst;
}

void *memset(void *dst, int c, u64 n)
{
    u8 *d = (u8 *)dst;
    u8 b = (u8)c;

    while (n) {
        *d++ = b;
        n--;
    }
    return dst;
}

int memcmp(const void *a, const void *b, u64 n)
{
    const u8 *pa = (const u8 *)a;
    const u8 *pb = (const u8 *)b;

    while (n) {
        if (*pa != *pb)
            return *pa - *pb;
        pa++;
        pb++;
        n--;
    }
    return 0;
}

u64 strlen(const char *s)
{
    u64 n = 0;
    while (s[n])
        n++;
    return n;
}

char *strcpy(char *dst, const char *src)
{
    char *start = dst;
    while ((*dst++ = *src++))
        ;
    return start;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (u8)*a - (u8)*b;
}

int strncmp(const char *a, const char *b, u64 n)
{
    while (n && *a && *a == *b) {
        a++;
        b++;
        n--;
    }
    if (n == 0)
        return 0;
    return (u8)*a - (u8)*b;
}

char *strcat(char *dst, const char *src)
{
    char *start = dst;
    while (*dst)
        dst++;
    while ((*dst++ = *src++))
        ;
    return start;
}
