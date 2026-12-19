#!/usr/bin/env python3
import os, sys, math

def main():
    if len(sys.argv) < 4:
        print('usage: mkimg.py boot.bin kernel.bin out.img', file=sys.stderr)
        sys.exit(2)
    boot_path, kernel_path, out_path = sys.argv[1:4]
    boot = open(boot_path, 'rb').read()
    kernel = open(kernel_path, 'rb').read()
    if len(boot) != 512:
        raise SystemExit(f'boot sector must be 512 bytes, got {len(boot)}')
    if boot[510] != 0x55 or boot[511] != 0xAA:
        raise SystemExit('boot sector missing 0x55AA signature')
    # pad kernel to sector boundary
    kpad = int(math.ceil(len(kernel) / 512.0) * 512)
    kernel_padded = kernel + b'\x00' * (kpad - len(kernel))
    img = boot + kernel_padded
    # pad image to at least 1MiB for nicer flashing/usb tooling
    min_size = 1024 * 1024
    if len(img) < min_size:
        img += b'\x00' * (min_size - len(img))
    os.makedirs(os.path.dirname(out_path) or '.', exist_ok=True)
    with open(out_path, 'wb') as f:
        f.write(img)
    sectors = len(kernel_padded) // 512
    print(f'mkimg: boot=512B kernel={len(kernel)}B ({sectors} sectors) image={len(img)}B -> {out_path}')

if __name__ == '__main__':
    main()
