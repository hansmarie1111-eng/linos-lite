/* ---------------------------------------------------------------------------
 * VGA 80x25 text-mode console at 0xB8000, mirrored to COM1 serial.
 * ------------------------------------------------------------------------- */
#include "console.h"
#include "serial.h"

#define VGA_BASE ((volatile u16 *)0xB8000)
#define WHITE    0x0F

static u8 attr = WHITE;
static u8 col;
static u8 row;

static void vga_scroll(void)
{
    for (u16 r = 1; r < CONSOLE_ROWS; r++) {
        for (u16 c = 0; c < CONSOLE_COLS; c++) {
            VGA_BASE[(r - 1) * CONSOLE_COLS + c] = VGA_BASE[r * CONSOLE_COLS + c];
        }
    }
    for (u16 c = 0; c < CONSOLE_COLS; c++) {
        VGA_BASE[(CONSOLE_ROWS - 1) * CONSOLE_COLS + c] = (u16)(' ') | ((u16)attr << 8);
    }
    row = CONSOLE_ROWS - 1;
    col = 0;
}

void console_init(void)
{
    attr = WHITE;
    col = 0;
    row = 0;
    console_clear();
}

void console_putc(char c)
{
    serial_putc(c);

    if (c == '\n') {
        col = 0;
        row++;
    } else if (c == '\r') {
        col = 0;
        return;
    } else if (c == '\b') {
        if (col > 0) col--;
        return;
    } else {
        VGA_BASE[row * CONSOLE_COLS + col] = (u16)((u8)c) | ((u16)attr << 8);
        col++;
        if (col >= CONSOLE_COLS) {
            col = 0;
            row++;
        }
    }

    while (row >= CONSOLE_ROWS) {
        vga_scroll();
    }
    console_sync_cursor();
}

void console_puts(const char *s)
{
    while (*s)
        console_putc(*s++);
}

void console_clear(void)
{
    for (u16 i = 0; i < CONSOLE_COLS * CONSOLE_ROWS; i++)
        VGA_BASE[i] = (u16)(' ') | ((u16)attr << 8);
    col = 0;
    row = 0;
    console_sync_cursor();
}

void console_sync_cursor(void)
{
    u16 pos = (u16)row * CONSOLE_COLS + col;
    serial_out(0x3D4, 0x0F);
    serial_out(0x3D5, (u8)(pos & 0xFF));
    serial_out(0x3D4, 0x0E);
    serial_out(0x3D5, (u8)((pos >> 8) & 0xFF));
}
