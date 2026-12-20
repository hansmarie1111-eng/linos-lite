#!/usr/bin/env python3
"""No-toolchain self-test: run the full test gate against the committed
dist/ artifacts using only Python 3 and the unicorn package.

No make, no gcc, no QEMU, no admin rights required. Intended for machines
where the toolchain is unavailable (see docs/BUILD_AND_TEST.md,
"Portable test gate").

Usage:
  python3 tools/selftest.py        # or: py -3 tools\\selftest.py on Windows

Exit codes:
  0  all checks pass
  1  a check failed
  2  missing prerequisite (artifacts or unicorn package)
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

ARTIFACTS = [
    'dist/linos-lite.img',
    'dist/linos-lite-usb.img',
    'dist/kernel.bin',
    'dist/kernel.map',
]

STEPS = [
    ('static source checks', ['tools/static_checks.py', '.']),
    ('image audit (MBR, kernel layout, sizes)', ['tools/image_audit.py',
     'dist/linos-lite.img', 'dist/linos-lite-usb.img']),
    ('smoke test (boot signature, map)', ['tools/smoke.py',
     'dist/linos-lite.img', 'dist/kernel.map']),
    ('unicorn kernel test (serial + scripted shell)',
     ['tools/test_kernel_unicorn.py', 'dist/kernel.bin', 'dist/kernel.map',
      '--input-file', 'tools/test_input.txt']),
]


def main():
    missing = [p for p in ARTIFACTS
               if not os.path.isfile(os.path.join(ROOT, p))]
    if missing:
        print('[FAIL] missing committed artifacts: ' + ', '.join(missing))
        print('Run `make dist` on a machine with a toolchain, commit the')
        print('dist/ files (they are git-tracked), and re-run this test.')
        return 2

    try:
        import unicorn  # noqa: F401
    except ImportError:
        print('[FAIL] unicorn package not importable.')
        print('Install it without admin rights: pip install --user unicorn')
        print('  (Linux: python3 -m pip install --user unicorn)')
        print('  (Windows: py -3 -m pip install --user unicorn)')
        return 2

    for name, args in STEPS:
        print(f'=== {name} ===')
        # Option flags must not be joined to the repo root (Windows
        # os.path.join would mangle `--input-file` into `ROOT\--input-file`).
        cmd = [sys.executable] + [os.path.join(ROOT, a) if not a.startswith('-')
                                  else a for a in args]
        r = subprocess.run(cmd, cwd=ROOT)
        if r.returncode != 0:
            print(f'[FAIL] {name} (exit {r.returncode})')
            return 1

    print()
    print('SELFTEST PASS: all checks OK with Python + unicorn only')
    print('(full rebuild + QEMU boot test need a toolchain: see run-tests.sh)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
