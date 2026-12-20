# LinOS-Lite

LinOS-Lite 1.0 is a small freestanding x86_64 hobby OS. It boots from a raw MBR disk image, prints to VGA text mode and COM1 serial, exposes an interactive shell, and includes a host-side test gate that works without QEMU or administrator rights.

## What works

- M1: custom 16-bit NASM MBR bootloader, A20, protected-mode copy, long-mode entry
- M1: VGA text console (80x25), COM1 serial mirror (115200 8N1), `kprintf`, clean `isa-debug-exit`
- M2: GDT/IDT, PIC remap, PIT 100 Hz tick, PS/2 keyboard queue, panic/exception reporting
- M3: bitmap PMM, 4-level paging maintenance, unmapped null guard page, page faults, page-backed heap
- M4: in-RAM VFS and shell (`help`, `ls`, `cat`, `touch`, `mkdir`, `write`, `rm`, `clear`, `mem`, `uptime`, `version`, `test`, `sched`, `ps`, `exit`)
- M5: cooperative kernel threads, timer-driven sleep, wait queues, deterministic scheduler self-test
- M6: zero-warning build, static source checks, image audit, Unicorn serial test, synced distributable raw images

## Quick start

```sh
make clean
make
make test
```

`make` produces the bootable images in `build/` and copies them to `dist/`. `make test` runs the full no-QEMU validation: image smoke test, static checks, flashable-image audit, and the Unicorn kernel/serial test with scripted shell input.

## Prerequisites

Validated on Windows with MSYS2/GNU Make:

- GCC and `ld` for x86_64 PE32+ objects (`C:/msys64/ucrt64/bin` by default)
- NASM (`C:/msys64/clang64/bin/nasm.exe` by default)
- Python 3 with the `unicorn` package for `make test`
- GNU Make (`C:/msys64/usr/bin/make.exe` works here)

Override the defaults if needed:

```sh
make TOOLBIN=/path/to/tool/bin NASM=/path/to/nasm PYTHON=python3
```

The kernel itself is freestanding C17 plus NASM; Python is only used by host-side build and test helpers.

## Build outputs

- `build/linos-lite.img` - raw bootable disk image (MBR + kernel at LBA 1)
- `build/linos-lite-usb.img` - 4 MiB padded raw image for USB flashing
- `dist/linos-lite.img` - distributable raw image, kept in sync by `make`
- `dist/linos-lite-usb.img` - distributable padded raw image, kept in sync by `make`
- `build/kernel.bin` - flat kernel binary
- `build/kernel.map` - linked symbol map
- `build/boot.bin` - 512-byte boot sector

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

Type `help` at the `lino$` prompt. Type `exit` to shut down cleanly through `isa-debug-exit`.

Expected serial output includes:

```text
LinOS-Lite booting...
[M1] serial ok
[M1] console ok
[M2] gdt ok
[M2] idt ok
[M2] pic ok
[M2] pit ok
[M3] paging ok
[M3] pmm ok
[M3] memory self-test: PASS
[M4] vfs ok
[M5] scheduler ok
[M5] scheduler self-test: PASS
[M6] release checks ready
KERNEL READY
selftest: PASS
```

## Test

```sh
make test       # default; no QEMU, no root
make audit      # static checks + image audit
make smoke      # image/symbol smoke checks
make selftest   # no toolchain: full gate against the dist/ artifacts
make test-qemu  # optional real BIOS/QEMU boot test on the host
```

### No toolchain, no admin (any machine with Python 3)

`make selftest` (or `python3 tools/selftest.py`) runs the complete test gate
— static checks, image audit, smoke, and the Unicorn serial/scripted-shell
kernel test — against the committed `dist/` artifacts. Only Python 3 and the
`unicorn` package are required:

```sh
pip install --user unicorn    # no admin needed
python3 tools/selftest.py     # Windows: py -3 tools\selftest.py
```

`make test-qemu` expects `qemu-system-x86_64` on PATH, or pass `QEMU=/path/to/qemu-system-x86_64`. On the development machine, Windows Smart App Control blocked QEMU, so the default test path executes the 64-bit kernel in Unicorn and verifies serial markers, device port writes, scheduler ordering, VFS commands, and clean exit. This is the supported no-root validation path.

If QEMU is blocked but you have a container runtime, `make test-docker` runs the real BIOS/QEMU boot test inside a Docker container (`ubuntu:24.04` by default, QEMU installed on first use; override with `--container` via `tools/test_docker.py`). `make test-wsl` does the same inside WSL2 via `/mnt/c/...` paths. Both exit `33` (the `isa-debug-exit` success value) and print the same marker assertions as `make test-qemu`.

## Test on another machine (no admin, no QEMU)

**Fastest path — no compiler at all.** The repo ships the test artifacts
(`dist/linos-lite.img`, `dist/linos-lite-usb.img`, `dist/kernel.bin`,
`dist/kernel.map`). With only Python 3 and the `unicorn` package
(`pip install --user unicorn`, no admin needed) the full gate runs:

```sh
python3 tools/selftest.py     # Windows: py -3 tools\selftest.py
```

It runs the static source checks, the image audit, the smoke test, and the
Unicorn serial/scripted-shell kernel test against the bundled artifacts.

**Full rebuild on the target machine (optional).** `make test` works
without QEMU or root given a toolchain. On Linux/macOS the build switches to
the native ELF pipeline automatically:

- **Debian/Ubuntu**: `sudo apt install gcc nasm make python3-pip`, then
  `make clean && make && make test` (or `./run-tests.sh`)
- **Windows without admin**: MSYS2 into a user-writable folder, then
  `run-tests.ps1`

To publish a version of this repo (GitHub Releases + assets), see
`docs/RELEASE.md`.

`make bundle` creates `linos-lite-src.tar.gz` — the whole repo including the
`dist/` artifacts. On the target machine:

```sh
tar xzf linos-lite-src.tar.gz
cd linos-lite
python3 tools/selftest.py     # no toolchain needed
./run-tests.sh                # optional: full rebuild + test (Linux/macOS/WSL)
```

## Flash to USB

`dist/linos-lite-usb.img` is a raw, partitionless MBR image for legacy BIOS/CSM boot. It is not an ISO and has no UEFI loader.

- Linux: `sudo dd if=dist/linos-lite-usb.img of=/dev/sdX bs=1M conv=fsync status=progress`
- Windows: use Rufus in **DD image mode**, USBImager, or Win32DiskImager with `dist/linos-lite-usb.img`
- macOS: `sudo dd if=dist/linos-lite-usb.img of=/dev/rdiskN bs=1m`

This wipes the target device. Double-check the target before writing. See `docs/FLASHING.md` for details and `docs/BUILD_AND_TEST.md` for the full test matrix.

## Project layout

```text
boot/bootloader.asm     MBR bootloader (LBA load, A20, protected mode)
src/entry.asm           32-bit entry, early paging, long mode
src/isr.asm             interrupt gates and context_switch
src/kmain.c             init order and milestone self-tests
src/gdt.c src/idt.c     descriptor and interrupt tables
src/pic.c src/pit.c     interrupt controller and timer
src/keyboard.c          PS/2 keyboard queue
src/pmm.c src/paging.c  bitmap PMM and paging API
src/heap.c              page-backed kernel heap
src/vfs.c src/shell.c   RAM filesystem and interactive shell
src/sched.c             threads, sleep, wait queues
src/serial.c src/console.c src/printf.c
tools/pe2flat.py        PE32+ to flat binary extractor
tools/mkimg.py          raw disk image packer
tools/smoke.py          image/symbol smoke test
tools/static_checks.py  source/build configuration checks
tools/image_audit.py    flashable raw image audit
tools/test_kernel_unicorn.py  no-QEMU kernel/serial test
tools/test_qemu.py      optional real QEMU boot test on the host
tools/test_docker.py    QEMU boot test in a Docker/WSL container
run-tests.sh            portable no-QEMU test gate (Linux/macOS/WSL)
run-tests.ps1           portable no-QEMU test gate (Windows, no admin)
docs/                   architecture, build/test, flashing, roadmap
```

## Design notes

- The bootloader reads `KERNEL_SECTORS` sectors from LBA 1 into `0x10000`, then copies the kernel to `0x00100000` after entering protected mode.
- `entry.asm` builds identity-mapped 2 MiB pages for the first 4 GiB at `0x01000000`, enables PAE/LME/paging, loads the long-mode GDT, and calls `kmain`.
- `paging_init()` later splits the first 2 MiB into 4 KiB pages at `0x01006000`; page 0 stays unmapped as a null pointer guard.
- The release build avoids embedded timestamps, so repeated clean builds produce byte-identical images.
- PE32+ objects are extracted with `tools/pe2flat.py` instead of `objcopy`
  (Windows Smart App Control blocks the MSYS2 binutils on some hosts); on
  Linux/macOS the ELF pipeline uses `tools/elf2flat.py`.

## License

MIT — see [LICENSE](LICENSE). Hobby/educational project, provided as-is.
