/* ---------------------------------------------------------------------------
 * PS/2 keyboard: scancode set 1 to ASCII, buffered for the shell.
 * ------------------------------------------------------------------------- */
#include "keyboard.h"
#include "io.h"
#include "printf.h"

#define KB_DATA 0x60
#define KB_CMD  0x64
#define KB_QUEUE_SIZE 64

static char queue[KB_QUEUE_SIZE];
static volatile u32 queue_head;
static volatile u32 queue_tail;
static volatile u64 pressed_count;

static char scancode_to_ascii(u8 code)
{
    switch (code) {
    case 0x02: return '1';
    case 0x03: return '2';
    case 0x04: return '3';
    case 0x05: return '4';
    case 0x06: return '5';
    case 0x07: return '6';
    case 0x08: return '7';
    case 0x09: return '8';
    case 0x0A: return '9';
    case 0x0B: return '0';
    case 0x0C: return '-';
    case 0x0D: return '=';
    case 0x0E: return '\b';
    case 0x0F: return '\t';
    case 0x10: return 'q';
    case 0x11: return 'w';
    case 0x12: return 'e';
    case 0x13: return 'r';
    case 0x14: return 't';
    case 0x15: return 'y';
    case 0x16: return 'u';
    case 0x17: return 'i';
    case 0x18: return 'o';
    case 0x19: return 'p';
    case 0x1A: return '[';
    case 0x1B: return ']';
    case 0x1C: return '\n';
    case 0x1D: return 0;         /* left control */
    case 0x1E: return 'a';
    case 0x1F: return 's';
    case 0x20: return 'd';
    case 0x21: return 'f';
    case 0x22: return 'g';
    case 0x23: return 'h';
    case 0x24: return 'j';
    case 0x25: return 'k';
    case 0x26: return 'l';
    case 0x27: return ';';
    case 0x28: return '\'';
    case 0x29: return '`';
    case 0x2A: return 0;         /* left shift */
    case 0x2B: return '\\';
    case 0x2C: return 'z';
    case 0x2D: return 'x';
    case 0x2E: return 'c';
    case 0x2F: return 'v';
    case 0x30: return 'b';
    case 0x31: return 'n';
    case 0x32: return 'm';
    case 0x33: return ',';
    case 0x34: return '.';
    case 0x35: return '/';
    case 0x36: return 0;         /* right shift */
    case 0x39: return ' ';
    case 0x1C + 0x80: return 0;
    default: return 0;
    }
}

static void enqueue(char c)
{
    u32 next = (queue_tail + 1) % KB_QUEUE_SIZE;

    if (c == 0 || next == queue_head)
        return;
    queue[queue_tail] = c;
    queue_tail = next;
}

void keyboard_init(void)
{
    queue_head = 0;
    queue_tail = 0;
    pressed_count = 0;

    /* Keep controller setup non-blocking: no status-register polling. */
    io_outb(KB_CMD, 0xAD);       /* disable keyboard */
    io_outb(KB_CMD, 0xAE);       /* enable keyboard */
    kprintf("[M2] keyboard ok\n");
}

void keyboard_on_irq(void)
{
    u8 scancode = io_inb(KB_DATA);

    if (scancode & 0x80)
        return;
    pressed_count++;
    enqueue(scancode_to_ascii(scancode));
}

void keyboard_inject(u8 scancode)
{
    pressed_count++;
    enqueue(scancode_to_ascii(scancode));
}

int keyboard_available(void)
{
    return queue_head != queue_tail;
}

char keyboard_getc(void)
{
    char c;

    if (!keyboard_available())
        return 0;
    c = queue[queue_head];
    queue_head = (queue_head + 1) % KB_QUEUE_SIZE;
    return c;
}

u64 keyboard_pressed_count(void)
{
    return pressed_count;
}
