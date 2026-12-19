#!/usr/bin/env python3
import subprocess, sys, os, shutil

def main():
    if len(sys.argv) < 3:
        print('usage: test_qemu.py <qemu> <image>')
        return 2
    qemu, image = sys.argv[1], sys.argv[2]
    # resolve qemu
    q = shutil.which(qemu) or qemu
    if not os.path.exists(q):
        # try common locations
        candidates = [
            r'C:\Program Files\qemu\qemu-system-x86_64.exe',
            r'C:\Program Files (x86)\qemu\qemu-system-x86_64.exe',
            r'C:\msys64\mingw64\bin\qemu-system-x86_64.exe',
            r'C:\msys64\ucrt64\bin\qemu-system-x86_64.exe',
        ]
        for c in candidates:
            if os.path.exists(c):
                q = c
                break
    if not os.path.exists(q):
        print('[FAIL] QEMU not found.')
        print('       Install QEMU and/or set QEMU=qemu-system-x86_64 on PATH.')
        print('       Also note: Smart App Control may block unsigned/new qemu binaries on this system.')
        print('       After disabling SAC / installing a trusted QEMU, run: make test')
        return 2

    cmd = [q, '-m', '256M', '-nographic', '-serial', 'stdio',
           '-drive', f'file={image},format=raw,if=ide',
           '-device', 'isa-debug-exit,iobase=0xf4,iosize=0x04',
           '-no-reboot', '-display', 'none']
    print('Running:', ' '.join(cmd))
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, timeout=20)
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b'').decode(errors='ignore') if isinstance(e.stdout,(bytes,bytearray)) else (e.stdout or '')
        out += (e.stderr or b'').decode(errors='ignore') if isinstance(e.stderr,(bytes,bytearray)) else (e.stderr or '')
        print(out)
        print('[FAIL] QEMU timed out (kernel likely hung before exit).')
        return 1
    out = (p.stdout or '') + (p.stderr or '')
    print(out)
    # isa-debug-exit: writing 0x10 -> exit code (0x10<<1)|1 = 33 means success by our convention
    # we will make kernel write 0x10 for success, 0x11 for fail.
    # QEMU exit code = (value << 1) | 1
    success_code = (0x10 << 1) | 1  # 33
    fail_code = (0x11 << 1) | 1     # 35

    must = [
        'LinOS-Lite booting',
        '[M1] serial ok',
        '[M1] console ok',
        'KERNEL READY',
        'selftest: PASS',
    ]
    ok = True
    for s in must:
        if s in out:
            print(f'[OK]   saw "{s}"')
        else:
            print(f'[FAIL] missing "{s}"')
            ok = False
    if p.returncode == success_code:
        print(f'[OK]   QEMU exit code {p.returncode} (success)')
    else:
        print(f'[FAIL] QEMU exit code {p.returncode} (expected {success_code} for success, {fail_code} for failure)')
        ok = False
    print('RESULT:', 'PASS' if ok else 'FAIL')
    return 0 if ok else 1

if __name__ == '__main__':
    sys.exit(main())
