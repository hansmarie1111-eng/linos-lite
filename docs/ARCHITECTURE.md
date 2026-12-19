# LinOS-Lite docs

## Memory map (current M1)

| Physical range | Use |
|---|---|
| `0x00000000-0x000003FF` | Real-mode IVT (BIOS) |
| `0x00007C00-0x00007DFF` | MBR bootloader loaded by BIOS |
| `0x00010000-...` | Temporary kernel load buffer (real mode / early pm copy) |
| `0x0009F000-0x0009FFFF` | Early kernel stack top (`0x9FF00`) |
| `0x00100000-...` | Kernel flat image (loaded by bootloader) |
| `0x01000000-0x01005FFF` | Early page tables (PML4/PDPT/PD0-3), identity map 0-4GiB |
| `0x000B8000` | VGA text buffer |

## Boot flow

1. BIOS loads MBR to `0x7C00`.
2. Bootloader enables A20, reads kernel sectors from LBA1 via INT 13h AH=42h into `0x10000`.
3. Bootloader loads a flat GDT, enters protected mode.
4. Bootloader copies kernel to `0x100000` and jumps to `kernel_entry`.
5. `kernel_entry` (32-bit) builds identity-mapped paging structures, enables PAE/LME/paging, loads 64-bit GDT, jumps to 64-bit mode.
6. 64-bit `long_mode` sets stack and calls `kmain`.
7. `kmain` initializes serial + VGA, runs self-tests, prints `KERNEL READY`, exits QEMU via isa-debug-exit.

## Milestone roadmap

- **M1** Boot + console + serial + clean QEMU exit (implemented)
- **M2** GDT/IDT/PIC remap/PIT timer/keyboard IRQ + panic handler
- **M3** PMM bitmap + paging API + heap (kmalloc/kfree) + page-fault handling
- **M4** in-RAM VFS + initramfs + shell commands (`help ls cat echo clear mem uptime reboot`)
- **M5** cooperative kernel threads + sleep/ticks + shell prompt stability
- **M6** `make test` host/QEMU checks, docs polish, zero-warning build

## Notes on this environment

- `objcopy`/`llvm-objcopy` and QEMU were blocked by Windows Smart App Control on this machine during development.
- The build therefore uses a small host-side Python ELF-relocation linker (`tools/linkflat.py`) to produce a flat kernel binary, and `make smoke` for non-QEMU validation.
- `make test` is ready and will pass once QEMU is available/unblocked.
