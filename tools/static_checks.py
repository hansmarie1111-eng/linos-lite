#!/usr/bin/env python3
"""Minimal static checks for the kernel/boot sources (no QEMU)."""
import sys, os, glob

def main():
    root = sys.argv[1] if len(sys.argv) > 1 else '.'
    ok = True
    def check(name, cond, msg=''):
        nonlocal ok
        print(('[OK]   ' if cond else '[FAIL] ') + name + ('' if cond else f'  ({msg})'))
        if not cond: ok=False

    # banned patterns in C/ASM (not docs)
    banned = ['TODO', 'FIXME', 'stub', 'not implemented']
    for path in glob.glob(os.path.join(root,'src','*')) + glob.glob(os.path.join(root,'boot','*')):
        txt = open(path,'r',encoding='utf-8',errors='ignore').read().lower()
        for b in banned:
            check(f'no "{b}" in {os.path.basename(path)}', b.lower() not in txt)

    # required files
    for p in ['Makefile','README.md','docs/ARCHITECTURE.md','docs/FLASHING.md','docs/BUILD_AND_TEST.md','tools/mkimg.py','tools/linkflat.py']:
        check(f'file exists: {p}', os.path.exists(os.path.join(root,p)))

    # Makefile has raw image targets
    mk = open(os.path.join(root,'Makefile'),'r',encoding='utf-8',errors='ignore').read()
    check('Makefile has usb target', '\nusb:' in mk)
    check('Makefile has smoke target', '\nsmoke:' in mk)
    check('Makefile uses -ffreestanding', '-ffreestanding' in mk)
    check('Makefile uses -mno-red-zone', '-mno-red-zone' in mk)

    print('RESULT:', 'PASS' if ok else 'FAIL')
    return 0 if ok else 1

if __name__ == '__main__':
    sys.exit(main())
