#!/usr/bin/env python3
"""Static source/tooling checks for LinOS-Lite (no QEMU, no root)."""
import glob
import os
import sys


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else '.'
    ok = True

    def check(name, cond, msg=''):
        nonlocal ok
        print(('[OK]   ' if cond else '[FAIL] ') + name + ('' if cond else f'  ({msg})'))
        if not cond:
            ok = False

    banned = ['TODO', 'FIXME', 'stub', 'not implemented']
    sources = glob.glob(os.path.join(root, 'src', '*')) + glob.glob(os.path.join(root, 'boot', '*'))
    for path in sources:
        txt = open(path, 'r', encoding='utf-8', errors='ignore').read().lower()
        for item in banned:
            check(f'no "{item}" in {os.path.basename(path)}', item.lower() not in txt)

    required = [
        'Makefile', 'README.md',
        'docs/ARCHITECTURE.md', 'docs/FLASHING.md', 'docs/BUILD_AND_TEST.md',
        'docs/ROADMAP.md', 'docs/RELEASE.md',
        'tools/mkimg.py', 'tools/pe2flat.py', 'tools/elf2flat.py',
        'tools/test_kernel_unicorn.py', 'tools/test_input.txt',
        'tools/image_audit.py', 'tools/static_checks.py',
        'tools/test_qemu.py', 'tools/selftest.py',
        'dist/linos-lite.img', 'dist/linos-lite-usb.img',
        'dist/kernel.bin', 'dist/kernel.map',
    ]
    for path in required:
        check(f'file exists: {path}', os.path.exists(os.path.join(root, path)))

    makefile = open(os.path.join(root, 'Makefile'), 'r', encoding='utf-8', errors='ignore').read()
    for target in ['all:', 'clean:', 'image:', 'usb:', 'dist:',
                   'smoke:', 'audit:', 'test:', 'test-kernel:', 'test-qemu:',
                   'selftest:']:
        check(f'Makefile has {target} target', '\n' + target in makefile)
    for flag in ['-ffreestanding', '-mno-red-zone', '-Wall', '-Wextra', '-Werror']:
        check(f'Makefile uses {flag}', flag in makefile)

    kernel_text = ''.join(
        open(path, 'r', encoding='utf-8', errors='ignore').read()
        for path in glob.glob(os.path.join(root, 'src', '*'))
    )
    for marker in ['[M1] serial ok', '[M2] gdt ok', '[M3] pmm ok',
                   '[M4] vfs ok', '[M5] scheduler ok', '[M6] release checks ready']:
        check(f'kernel contains milestone marker {marker}', marker in kernel_text)

    print('RESULT:', 'PASS' if ok else 'FAIL')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
