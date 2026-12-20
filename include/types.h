/* ---------------------------------------------------------------------------
 * LinOS-Lite core types
 * ------------------------------------------------------------------------- */
#ifndef LINO_TYPES_H
#define LINO_TYPES_H

typedef unsigned char       u8;
typedef unsigned short      u16;
typedef unsigned int        u32;
typedef unsigned long long  u64;

typedef char            i8;
typedef short           i16;
typedef int             i32;
typedef long long       i64;

typedef u8  byte;
typedef u16 word;
typedef u32 dword;
typedef u64 qword;

#define KERNEL_BASE     0x00100000
#define PT_BASE         0x1000000
#define KERNEL_STACK_TOP 0x0009FF00

#endif /* LINO_TYPES_H */
