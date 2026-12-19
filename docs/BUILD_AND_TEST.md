# Build & Test

## Build

```sh
make clean
make
```

Toolchain defaults are set in `Makefile` for the WinLibs LLVM toolchain on this machine. Override:

```sh
make TOOLBIN=/path/to/tool/bin PYTHON=python
```

Required tools:

- `clang` (x86_64 freestanding target)
- `nasm`
- `python` (3.x)
- `make`

## Outputs

- `build/linos-lite.img` - raw bootable image
- `build/linos-lite-usb.img` - 4 MiB padded raw image (`make usb`)
- `build/kernel.bin` - flat kernel binary
- `build/kernel.map` - symbol/section map
- `build/boot.bin` - MBR boot sector

## Tests

```sh
make smoke     # host-side image/layout/symbol checks, no QEMU
make test      # runs smoke (default safe test)
make test-qemu # boots image in QEMU and checks serial markers
```

`make test-qemu` expects `qemu-system-x86_64` on PATH (or `make test-qemu QEMU=/path/to/qemu-system-x86_64`).

## Expected QEMU serial markers

- `LinOS-Lite booting...`
- `[M1] serial ok`
- `[M1] console ok`
- `KERNEL READY`
- `selftest: PASS`

The kernel also signals success to QEMU via `isa-debug-exit` (iobase `0xF4`, success value `0x10`).
