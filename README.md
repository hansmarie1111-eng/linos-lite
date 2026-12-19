# LinOS-Lite

A small freestanding x86_64 hobby OS that boots from a raw disk image, prints to VGA text mode and COM1 serial, and runs a built-in shell. Designed for QEMU first, but the generated image is a raw bootable disk image you can also flash to a USB drive.

## What works (M1 foundation in this build)

- Custom 16-bit MBR bootloader (NASM), BIOS LBA disk read (INT 13h AH=42h)
- Loads kernel to physical `0x00100000` (1 MiB)
- 32-bit protected mode transition, then 64-bit long mode enable (PAE + EFER.LME + paging)
- Identity-mapped first 4 GiB via 2 MiB pages
- VGA text console (80x25, 0xB8000) + COM1 serial mirror (115200 8N1)
- `kprintf` (`%c %s %d %i %u %x %X %p %ld %lu %lx %lX %%`)
- Basic self-tests and clean QEMU exit via `isa-debug-exit`

> Status note: M2-M6 (IDT/PIC/PIT/keyboard, PMM/paging/heap, VFS/shell, scheduler, full QEMU test gate) are the target milestones. This repository is structured so they build on the same boot + console + serial foundation. See `docs/ROADMAP.md`.

## Build

### Prerequisites (Windows, the environment this was built in)

- NASM
- Clang with x86_64-elf target support (WinLibs LLVM used here)
- Python 3 (host-side image/link helper)
- GNU Make (`C:\msys64\usr\bin\make.exe` works)

The Makefile defaults to the WinLibs toolchain path used in this workspace. Override if needed:

```sh
make TOOLBIN=/path/to/bin PYTHON=python
```

### Build the bootable image

```sh
make clean
make
```

Outputs:

- `build/linos-lite.img` - raw bootable disk image (MBR + kernel)
- `build/linos-lite-usb.img` - 4 MiB padded raw image (convenient for USB flashing) via `make usb`
- `build/kernel.bin` - flat kernel binary
- `build/kernel.map` - symbol/map output
- `build/boot.bin` - 512-byte boot sector

### Create the flashable USB image

```sh
make usb
```

This produces `build/linos-lite-usb.img` (raw, MBR-bootable). 

Flash it to a USB drive (DANGEROUS: wipes the target device):

- Linux: `sudo dd if=build/linos-lite-usb.img of=/dev/sdX bs=1M conv=fsync status=progress`
- Windows (PowerShell, admin): use Rufus in **DD mode** or `usbimager` / `Win32DiskImager` with the `.img` file
- macOS: `sudo dd if=build/linos-lite-usb.img of=/dev/rdiskN bs=1m`

The image is a raw MBR disk image (like a tiny Linux hybrid image in spirit: just write it to the disk). It boots on BIOS/legacy-boot machines or QEMU. It does **not** include a UEFI loader.

## Run in QEMU

```sh
make run
```

Manual:

```sh
qemu-system-x86_64 -m 256M -nographic -serial stdio \
  -drive file=build/linos-lite.img,format=raw,if=ide \
  -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot
```

Expected serial output includes:

```text
LinOS-Lite booting...
[M1] serial ok
[M1] console ok
LinOS-Lite M1 - boot + console + serial
...
selftest: PASS
KERNEL READY
```

## Test

```sh
make smoke   # host-side image sanity checks (no QEMU required)
make test    # boots in QEMU and checks serial markers (requires QEMU)
```

`make test` fails with a clear message if QEMU is not installed/available. On this development machine, Smart App Control (Windows SAC) blocked `qemu-system-x86_64.exe`; the build and smoke test still pass, but QEMU runtime verification must be run on a machine with QEMU allowed.

## Project layout

```text
boot/bootloader.asm   - 16-bit MBR bootloader (LBA load, A20, PM switch)
src/entry.asm         - 32-bit entry -> paging/long mode -> kmain
src/kmain.c           - kernel main
src/serial.c          - COM1 serial driver
src/console.c         - VGA text console + serial mirror
src/printf.c          - minimal kprintf
src/string.c          - minimal memset/memcpy/strcmp/...
src/exit.c            - isa-debug-exit / QEMU exit helpers
include/              - freestanding headers
kernel.ld             - linker script (reference)
tools/linkflat.py     - links ELF64 ET_REL objects into a flat kernel binary
tools/mkimg.py        - assembles boot.bin + kernel.bin into raw disk image
tools/smoke.py        - host-side image validation
tools/test_qemu.py    - QEMU boot/serial marker test
docs/                 - design notes / roadmap
```

## Design notes

- The bootloader reads `KERNEL_SECTORS` sectors from LBA 1 to a real-mode buffer at `0x10000`, then copies to `0x100000` after entering protected mode.
- The kernel is linked as a flat binary at `0x00100000`. A small Python linker (`tools/linkflat.py`) performs ELF64 relocations and emits a flat image (works around missing/unblocked objcopy/PE-ELF toolchain quirks on this host).
- `entry.asm` builds identity-mapped 2 MiB pages for the first 4 GiB at `0x01000000`, enables long mode, and calls `kmain`.
- No libc, no host headers in the kernel build; freestanding C17.

## License

Hobby/educational project. See source files.
