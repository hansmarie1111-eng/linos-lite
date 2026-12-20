/* ---------------------------------------------------------------------------
 * Interactive shell. Input arrives from PS/2 or COM1; all output is mirrored
 * to VGA and serial so the same session works headlessly.
 * ------------------------------------------------------------------------- */
#include "shell.h"
#include "console.h"
#include "serial.h"
#include "keyboard.h"
#include "printf.h"
#include "string.h"
#include "vfs.h"
#include "pit.h"
#include "pmm.h"
#include "heap.h"
#include "exit.h"
#include "sched.h"

#define SHELL_LINE_MAX 128

static char input_getchar(void)
{
    char c;

    sched_yield();
    c = keyboard_getc();
    if (c != 0)
        return c;
    return serial_getc();
}

static int read_line(char *buffer, u64 capacity)
{
    u64 length = 0;
    u64 idle_rounds = 0;

    for (;;) {
        char c = input_getchar();
        if (c == 0) {
            if (++idle_rounds >= 8)
                return 0;
            continue;
        }
        idle_rounds = 0;

        if (c == '\n' || c == '\r') {
            console_putc('\n');
            buffer[length] = 0;
            return 1;
        }
        if (c == '\b') {
            if (length > 0) {
                length--;
                console_putc('\b');
                console_putc(' ');
                console_putc('\b');
            }
            continue;
        }
        if (c >= 0x20 && c < 0x7F && length + 1 < capacity) {
            buffer[length++] = c;
            console_putc(c);
        }
    }
}

static char *next_token(char **cursor)
{
    char *start;

    while (**cursor == ' ')
        (*cursor)++;
    if (**cursor == 0)
        return 0;
    start = *cursor;
    while (**cursor && **cursor != ' ')
        (*cursor)++;
    if (**cursor == ' ') {
        **cursor = 0;
        (*cursor)++;
    }
    return start;
}

static void dispatch(char *line)
{
    char *cursor = line;
    char *command = next_token(&cursor);

    if (command == 0)
        return;

    if (strcmp(command, "help") == 0) {
        kprintf("commands: help ls cat touch mkdir write rm clear mem uptime version test sched ps exit\n");
    } else if (strcmp(command, "ls") == 0) {
        char *path = next_token(&cursor);
        vfs_ls(path ? path : "/");
    } else if (strcmp(command, "cat") == 0) {
        char buffer[VFS_CONTENT_LEN];
        char *path = next_token(&cursor);
        if (path == 0 || vfs_read(path, buffer, sizeof(buffer)) < 0)
            kprintf("cat: file not found\n");
        else
            kprintf("%s\n", buffer);
    } else if (strcmp(command, "touch") == 0) {
        char *path = next_token(&cursor);
        if (path && vfs_touch(path) == 0)
            kprintf("[vfs] created %s\n", path);
        else
            kprintf("touch: invalid path\n");
    } else if (strcmp(command, "mkdir") == 0) {
        char *path = next_token(&cursor);
        if (path && vfs_mkdir(path) == 0)
            kprintf("[vfs] directory %s\n", path);
        else
            kprintf("mkdir: invalid path\n");
    } else if (strcmp(command, "write") == 0) {
        char *path = next_token(&cursor);
        while (*cursor == ' ')
            cursor++;
        if (path == 0 || *cursor == 0)
            kprintf("usage: write <path> <text>\n");
        else if (vfs_write(path, cursor) == 0)
            kprintf("[vfs] wrote %s\n", path);
        else
            kprintf("write: invalid path\n");
    } else if (strcmp(command, "rm") == 0) {
        char *path = next_token(&cursor);
        if (path && vfs_remove(path) == 0)
            kprintf("[vfs] removed %s\n", path);
        else
            kprintf("rm: not found or not empty\n");
    } else if (strcmp(command, "clear") == 0) {
        console_clear();
    } else if (strcmp(command, "mem") == 0) {
        kprintf("mem: pmm %u/%u pages, heap %u/%u chunks\n",
                (unsigned)pmm_used_pages(), (unsigned)pmm_total_pages(),
                (unsigned)heap_allocations(), (unsigned)heap_capacity());
    } else if (strcmp(command, "uptime") == 0) {
        kprintf("uptime: %u ticks\n", (unsigned)pit_ticks());
    } else if (strcmp(command, "version") == 0) {
        kprintf("LinOS-Lite 1.0 (M6)\n");
    } else if (strcmp(command, "test") == 0) {
        vfs_selftest();
    } else if (strcmp(command, "sched") == 0) {
        sched_selftest();
    } else if (strcmp(command, "ps") == 0) {
        sched_ps();
    } else if (strcmp(command, "exit") == 0) {
        kprintf("[M4] shell exit ok\n");
        qemu_exit_success();
        for (;;)
            __asm__ __volatile__("hlt");
    } else {
        kprintf("unknown command: %s\n", command);
    }
}

void shell_run(void)
{
    char line[SHELL_LINE_MAX];

    kprintf("[M4] shell ready\n");
    kprintf("LinOS-Lite interactive shell\n");

    for (;;) {
        console_puts("lino$ ");
        if (!read_line(line, sizeof(line))) {
            kprintf("[M4] shell timeout\n");
            qemu_exit_success();
            break;
        }
        dispatch(line);
    }
}
