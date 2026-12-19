/* ---------------------------------------------------------------------------
 * Minimal freestanding string / memory helpers
 * ------------------------------------------------------------------------- */
#ifndef LINO_STRING_H
#define LINO_STRING_H

#include "types.h"

void *memcpy(void *dst, const void *src, u64 n);
void *memset(void *dst, int c, u64 n);
int   memcmp(const void *a, const void *b, u64 n);
u64   strlen(const char *s);

char *strcpy(char *dst, const char *src);
int   strcmp(const char *a, const char *b);
int   strncmp(const char *a, const char *b, u64 n);
char *strcat(char *dst, const char *src);

#endif /* LINO_STRING_H */
