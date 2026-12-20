# LinOS-Lite architecture

## Memory map

| Physical range | Use |
|---|---|
| `0x00000000-0x000003FF` | Real-mode IVT (BIOS) |
| `0x00007C00-0x00007DFF` | MBR bootloader loaded by BIOS |
| `0x00010000-...` | Temporary kernel load buffer |
| `0x0009F000-0x0009FFFF` | Early kernel stack top (`0x9FF00`) |
| `0x000B8000` | VGA text buffer |
| `0x00100000-...` | Kernel flat image and static data |
| `0x00800000-0x08000000` | PMM bitmap pool (8-128 MiB, 4 KiB pages) |
| `0x01000000` | PML4 |
| `0x01001000` | PDPT |
| `0x01002000-0x01005000` | PD0-PD3, identity map 0-4 GiB with 2 MiB pages |
| `0x01006000` | PT0, first 2 MiB split into 4 KiB pages |

The final paging setup leaves `PT0[0]` empty, so virtual address 0 is unmapped and dereferencing a null pointer raises a page fault. The page fault handler reports CR2, error code, and RIP through serial before panicking.

## Boot flow

1. BIOS loads the MBR to `0x7C00`.
2. The bootloader enables A20 and reads kernel sectors from LBA 1 with INT 13h AH=42h into `0x10000`.
3. A flat GDT is loaded and protected mode is entered.
4. The kernel is copied to `0x00100000` and `kernel_entry` is called.
5. `src/entry.asm` builds the initial identity map, enables PAE/LME/paging, loads the 64-bit GDT, and jumps to long mode.
6. `long_mode` sets the 64-bit stack and calls `kmain`.
7. `kmain` initializes serial/VGA, GDT/IDT, PIC/PIT, keyboard, paging, PMM, heap, VFS, and scheduler.
8. Milestone self-tests run, `KERNEL READY` is printed, and the interactive shell starts.
9. `exit` (or the scripted test input) triggers a clean `isa-debug-exit`.

## Subsystems

### Interrupts

- The PIC is remapped to vectors `0x20-0x2F`.
- The PIT is configured for mode 3 at 100 Hz.
- PS/2 scancodes are queued by IRQ 1 and consumed by the shell and keyboard self-test.
- Exceptions and page faults are reported through a panic path instead of hanging silently.
- Timer ticks wake sleeping scheduler threads; thread switches happen at explicit cooperative yield points.

### Memory

- The PMM uses a bitmap over 8-128 MiB and zeroes every allocated page.
- `paging_map_page`, `paging_unmap_page`, `paging_is_mapped`, and `paging_mapped_physical` operate on the first 2 MiB through PT0.
- The heap allocates one 4 KiB PMM page per chunk and tracks chunks explicitly with `kmalloc`/`kfree`.
- Thread stacks come from the same heap.

### Filesystem and shell

- The VFS is a fixed 64-node in-RAM tree with directories, files, and 256-byte file contents.
- It starts with `/README` and `/docs`; no disk filesystem is used.
- The shell reads from PS/2 or COM1 and mirrors all output to VGA and serial, so the same commands work interactively and in the no-QEMU harness.

### Scheduler

- Up to eight cooperative threads each own a 4 KiB stack.
- `context_switch` in `src/isr.asm` saves/restores callee-saved registers and RSP.
- The PIT tick only changes sleeping threads to ready; `sched_yield` performs the switch.
- Wait queues park threads until `waitqueue_wake` makes them ready again.
- The deterministic self-test verifies the order `ABcab` (start A/B, sleep, timer wake, wait queue wake).

## Milestone status

- **M1** Boot, console, serial, clean exit — complete
- **M2** GDT/IDT, PIC/PIT, PS/2 keyboard, panic handling — complete
- **M3** Bitmap PMM, paging API, null guard, heap, page faults — complete
- **M4** In-RAM VFS and interactive shell — complete
- **M5** Cooperative threads, sleep ticks, wait queues — complete
- **M6** `make test`, static checks, image audit, docs, zero-warning build — complete

## Host toolchain notes

- Windows Smart App Control blocked QEMU and reliable `objcopy` use on the development machine.
- GCC and `ld -m i386pep` produce a PE32+ image; `tools/pe2flat.py` extracts the flat kernel binary.
- QEMU remains an optional real-BIOS test via `make test-qemu`.
- The default `make test` executes the kernel in Unicorn and needs no root or QEMU.
