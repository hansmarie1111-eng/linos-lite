#!/usr/bin/env python3
"""Boot the raw image in QEMU and assert serial markers + clean debug-exit.

QEMU is optional: the default `make test` uses the Unicorn kernel harness,
which works without administrator rights or Smart App Control exceptions.
"""
import os
import shutil
import subprocess
import sys

SUCCESS_CODE = (0x10 << 1) | 1
FAIL_CODE = (0x11 << 1) | 1

EXPECT = [
    'LinOS-Lite booting',
    '[M1] serial ok',
    '[M1] console ok',
    '[M2] gdt ok',
    '[M2] idt ok',
    '[M2] pic ok',
    '[M2] pit ok',
    '[M2] keyboard ok',
    '[M3] paging ok',
    '[M3] null guard ok',
    '[M3] pmm ok',
    '[M3] heap ok',
    '[M3] memory self-test: PASS',
    '[M4] vfs ok',
    '[M4] vfs self-test: PASS',
    '[M4] shell ready',
    '[M4] shell exit ok',
    '[M5] scheduler ok',
    '[M5] scheduler self-test: PASS',
    '[M6] release checks ready',
    'KERNEL READY',
    'LinOS-Lite 1.0 (M6)',
    'selftest: PASS',
]


def resolve_qemu(qemu):
    found = shutil.which(qemu) or qemu
    if os.path.exists(found):
        return found
    candidates = [
        r'C:\Program Files\qemu\qemu-system-x86_64.exe',
        r'C:\Program Files (x86)\qemu\qemu-system-x86_64.exe',
        r'C:\msys64\mingw64\bin\qemu-system-x86_64.exe',
        r'C:\msys64\ucrt64\bin\qemu-system-x86_64.exe',
    ]
    for candidate in candidates:
        if os.path.exists(candidate):
            return candidate
    return None


def main():
    if len(sys.argv) < 3:
        print('usage: test_qemu.py <qemu> <image> [input-file]')
        return 2
    qemu, image = sys.argv[1], sys.argv[2]
    input_file = sys.argv[3] if len(sys.argv) > 3 else 'tools/test_input.txt'
    script = ''
    if os.path.exists(input_file):
        with open(input_file, 'r', encoding='utf-8') as f:
            script = f.read()

    executable = resolve_qemu(qemu)
    if executable is None:
        print('[FAIL] QEMU not found or blocked.')
        print('       Set QEMU=/path/to/qemu-system-x86_64 and ensure it is allowed to run.')
        print('       The default `make test` does not need QEMU.')
        return 2

    cmd = [
        executable, '-m', '256M', '-no-reboot', '-display', 'none',
        '-serial', 'stdio',
        '-drive', f'file={image},format=raw,if=ide',
        '-device', 'isa-debug-exit,iobase=0xf4,iosize=0x04',
    ]
    print('Running:', ' '.join(cmd))
    try:
        result = subprocess.run(cmd, input=script, capture_output=True,
                                text=True, timeout=30)
    except subprocess.TimeoutExpired as exc:
        stdout = exc.stdout or ''
        stderr = exc.stderr or ''
        if isinstance(stdout, bytes):
            stdout = stdout.decode(errors='replace')
        if isinstance(stderr, bytes):
            stderr = stderr.decode(errors='replace')
        print(stdout + stderr)
        print('[FAIL] QEMU timed out; the kernel did not reach the exit command.')
        return 1

    out = (result.stdout or '') + (result.stderr or '')
    print(out)

    ok = True
    for needle in EXPECT:
        if needle in out:
            print(f'[OK]   saw "{needle}"')
        else:
            print(f'[FAIL] missing "{needle}"')
            ok = False
    if result.returncode == SUCCESS_CODE:
        print(f'[OK]   QEMU exit code {result.returncode} (success)')
    else:
        print(f'[FAIL] QEMU exit code {result.returncode} '
              f'(expected {SUCCESS_CODE}, failure is {FAIL_CODE})')
        ok = False

    print('RESULT:', 'PASS' if ok else 'FAIL')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
