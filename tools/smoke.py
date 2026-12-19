#!/usr/bin/env python3
import sys, os

def main():
    if len(sys.argv) < 3:
        print('usage: smoke.py image map')
        return 2
    img_path, map_path = sys.argv[1], sys.argv[2]
    img = open(img_path,'rb').read()
    ok = True
    def check(name, cond, msg=""):
        nonlocal ok
        if cond:
            print(f'[OK]   {name}')
        else:
            print(f'[FAIL] {name} {msg}')
            ok = False
    check('image exists and >= 1MiB', len(img) >= 1024*1024, f'size={len(img)}')
    check('MBR signature 0x55AA', len(img) >= 512 and img[510]==0x55 and img[511]==0xAA,
          f'got {hex(img[510])} {hex(img[511])}' if len(img)>=512 else 'too small')
    # kernel should start at offset 512 and begin with our entry bytes (cli; mov ax,0x10 ...)
    # entry.asm starts: FA 66 B8 10 00 8E D8 ...
    k = img[512:528]
    check('kernel present at LBA1', k[:1] == b'\xfa', f'first bytes={list(k[:8])}')
    # map checks
    m = open(map_path).read()
    check('map contains kernel_entry', 'SYM 0x100000 kernel_entry' in m or 'kernel_entry' in m)
    check('map contains kmain', 'kmain' in m)
    check('entry is 0x100000', 'ENTRY 0x100000' in m, 'entry not at 0x100000')
    print('RESULT:', 'PASS' if ok else 'FAIL')
    return 0 if ok else 1

if __name__ == '__main__':
    sys.exit(main())
