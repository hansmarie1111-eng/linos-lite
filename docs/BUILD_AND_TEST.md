# Build & test

## Toolchain

The Makefile defaults to the Windows/MSYS2 toolchain used during development:

- `C:/msys64/ucrt64/bin/gcc.exe`
- `C:/msys64/ucrt64/bin/ld.exe`
- `C:/msys64/clang64/bin/nasm.exe`
- `py -3` with the `unicorn` package

Override as needed:

```sh
make TOOLBIN=/path/to/bin NASM=/path/to/nasm PYTHON=python3
```

Kernel compilation uses `-std=gnu17 -Wall -Wextra -Werror -ffreestanding -fno-stack-protector -mno-red-zone -mno-sse -mno-mmx -mno-sse2 -mno-80387 -m64 -fno-pic -fno-pie -O2`.

## Build

```sh
make clean
make
```

`make` is equivalent to `make all` and refreshes the distributable images in `dist/`.

Outputs:

- `build/boot.bin` - 512-byte MBR boot sector
- `build/kernel.bin` - flat kernel binary
- `build/kernel.map` - linked symbol map
- `build/kernel.linkmap` - linker map
- `build/linos-lite.img` - 1 MiB raw bootable image
- `build/linos-lite-usb.img` - 4 MiB padded raw image
- `dist/linos-lite.img` - distributable copy
- `dist/linos-lite-usb.img` - distributable padded copy

## Tests

```sh
make test       # full default test; no QEMU and no root
```

This runs:

1. `tools/smoke.py` — MBR signature, kernel at LBA 1, expected entry bytes, symbol map.
2. `tools/static_checks.py` — banned placeholder text, required files/targets/flags, milestone markers.
3. `tools/image_audit.py` — 512-byte alignment, empty partition table, 1 MiB/4 MiB sizes, zero padding, dist/build equality, no host-path leaks, SHA256 output.
4. `tools/test_kernel_unicorn.py` — executes the 64-bit kernel, feeds `tools/test_input.txt` to COM1, checks serial markers, PIC/PIT port writes, VFS commands, scheduler order, and clean `isa-debug-exit`.

Useful individual targets:

```sh
make smoke
make audit
make test-kernel
make test-qemu
make test-docker
make test-wsl
```

`make test-qemu` is optional and needs QEMU:

```sh
make test-qemu QEMU=/path/to/qemu-system-x86_64
```

On the development host QEMU was blocked by Windows Smart App Control, so `make test-qemu` cannot run there. `make test` is the supported no-root verification path and passes without QEMU.

## Container QEMU test (Docker / WSL)

When QEMU is blocked on the host but a container runtime is available, the same
BIOS boot test can run inside a Linux container. The container only hosts
plain TCG QEMU; the kernel boots from the raw image and shuts down through
`isa-debug-exit` (exit code 33).

```sh
make test-docker   # docker run -v <repo>:/work ubuntu:24.04
make test-wsl      # wsl -e bash -lc ... via /mnt/<drive>/...
```

Notes:

- The repository root is bind-mounted at `/work` (Docker) or reached through
  `/mnt/<drive>` (WSL); `tools/test_input.txt` is piped to COM1.
- First run pulls the container image (default `ubuntu:24.04`) and installs
  `qemu-system-x86`; later runs reuse the installed package.
- WSL needs root/sudo for the one-time install, or run once as
  `wsl -u root` before using `make test-wsl`.
- `tools/test_docker.py` supports `--backend docker|wsl`, `--container <image>`,
  and `--timeout <seconds>`, and honors a `DOCKER` environment variable for
  the docker CLI.
- Exit codes: `0` all markers + clean exit, `1` boot/assertion failure,
  `2` runtime unavailable (Docker daemon stopped, WSL not installed).

## Expected QEMU serial markers

- `LinOS-Lite booting...`
- `[M1] serial ok`
- `[M1] console ok`
- `[M2] gdt ok`
- `[M2] idt ok`
- `[M2] pic ok`
- `[M2] pit ok`
- `[M2] keyboard ok`
- `[M3] paging ok`
- `[M3] null guard ok`
- `[M3] pmm ok`
- `[M3] heap ok`
- `[M3] memory self-test: PASS`
- `[M4] vfs ok`
- `[M4] vfs self-test: PASS`
- `[M4] shell ready`
- `[M4] shell exit ok`
- `[M5] scheduler ok`
- `[M5] scheduler self-test: PASS (order=ABcab)`
- `[M6] release checks ready`
- `KERNEL READY`
- `selftest: PASS`
- `LinOS-Lite 1.0 (M6)`

The kernel signals success through `isa-debug-exit` with value `0x10`; QEMU reports exit code `(0x10 << 1) | 1`, which is `33`.
