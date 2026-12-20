#!/usr/bin/env python3
"""Execute the flat kernel in Unicorn as a no-QEMU serial test.

This validates the 64-bit kernel path (serial/VGA, descriptor tables, PIC/PIT,
keyboard queue, memory management, VFS shell and scheduler) without needing
QEMU or administrator rights. Scripted input is fed to COM1.

Usage:
  test_kernel_unicorn.py <kernel.bin> <kernel.map> [--input TEXT]
                         [--expect TEXT] [--max-instructions N]
"""
import sys
from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UC_HOOK_INSN, UC_HOOK_MEM_UNMAPPED, UC_HOOK_INTR
from unicorn.x86_const import (
    UC_X86_REG_RSP, UC_X86_REG_RBP, UC_X86_REG_RFLAGS, UC_X86_REG_RIP,
    UC_X86_REG_RAX,
    UC_X86_INS_OUT, UC_X86_INS_IN,
)

COM1 = 0x3F8
DEBUG_EXIT = 0xF4
DEFAULT_EXPECT = [
    'LinOS-Lite booting',
    '[M1] serial ok',
    '[M1] console ok',
    '[M2] gdt ok',
    '[M2] idt ok',
    '[M2] pic ok',
    '[M2] pit ok',
    '[M2] keyboard ok',
    '[M2] keyboard queue test: PASS',
    '[M3] paging ok',
    '[M3] null guard ok',
    '[M3] pmm ok',
    '[M3] heap ok',
    '[M3] memory self-test: PASS',
    '[M5] scheduler ok',
    '[M5] scheduler self-test: PASS',
    '[M4] vfs ok',
    '[M4] vfs self-test: PASS',
    '[M4] shell ready',
    '[M4] shell exit ok',
    '[vfs] created /hello',
    '[vfs] wrote /hello',
    '[M6] release checks ready',
    'LinOS-Lite RAM filesystem',
    'LinOS-Lite 1.0 (M6)',
    'selftest: PASS',
    'KERNEL READY',
]


def parse_args(argv):
    args = {'input': '', 'expect': [], 'max': 20_000_000}
    i = 3
    while i < len(argv):
        a = argv[i]
        if a == '--input':
            args['input'] = argv[i + 1].replace('\\n', '\n')
            i += 2
        elif a == '--input-file':
            with open(argv[i + 1], 'r', encoding='utf-8') as f:
                args['input'] = f.read()
            i += 2
        elif a == '--expect':
            args['expect'].append(argv[i + 1].replace('\\n', '\n'))
            i += 2
        elif a == '--max-instructions':
            args['max'] = int(argv[i + 1], 0)
            i += 2
        else:
            raise SystemExit(f'unknown option: {a}')
    return args


def parse_map(path):
    syms = {}
    with open(path, 'r', encoding='utf-8', errors='ignore') as f:
        for line in f:
            parts = line.split()
            if len(parts) >= 3 and parts[0] == 'SYM':
                try:
                    syms[parts[2]] = int(parts[1], 16)
                except ValueError:
                    pass
    return syms


def main():
    if len(sys.argv) < 3:
        print('usage: test_kernel_unicorn.py <kernel.bin> <kernel.map> [options]')
        return 2
    args = parse_args(sys.argv)
    kbin, kmap = sys.argv[1], sys.argv[2]

    syms = parse_map(kmap)
    if 'kmain' not in syms:
        print('FAIL: kmain not found in map')
        return 2

    img = open(kbin, 'rb').read()
    mu = Uc(UC_ARCH_X86, UC_MODE_64)
    mu.mem_map(0x0, 0x10000000)          # 256 MiB, covers RAM used by PMM
    mu.mem_write(0x100000, img)
    mu.reg_write(UC_X86_REG_RSP, 0x0009FFF0)
    mu.reg_write(UC_X86_REG_RBP, 0)
    mu.reg_write(UC_X86_REG_RFLAGS, 0x2)

    serial = bytearray()
    rx = bytearray(args['input'].encode('latin1', errors='replace'))
    ports = {}
    state = {'exit': None, 'reason': None}

    def hook_out(uc, port, size, value, user):
        val = value & 0xFF
        ports.setdefault(port, []).append(val)
        if port == COM1 and size == 1:
            serial.append(val)
        if port == DEBUG_EXIT:
            state['exit'] = val
            state['reason'] = 'debug-exit'
            uc.emu_stop()

    def hook_in(uc, port, size, user):
        value = 0xFF
        if COM1 <= port < COM1 + 8:
            off = port - COM1
            if off == 0:
                value = rx.pop(0) if rx else 0
            elif off == 5:
                value = 0x20 | (0x01 if rx else 0)
        elif port == 0x60:
            value = 0
        uc.reg_write(UC_X86_REG_RAX, value)
        return value

    def hook_unmapped(uc, access, address, size, value, user):
        base = address & ~0xFFF
        if address < 0x10000000:
            try:
                uc.mem_map(base, 0x1000)
                return True
            except Exception:
                pass
        state['reason'] = (
            f'unmapped access={access} addr={hex(address)} '
            f'rip={hex(uc.reg_read(UC_X86_REG_RIP))}'
        )
        uc.emu_stop()
        return False

    def hook_intr(uc, intno, user):
        state['reason'] = f'unexpected interrupt {intno}'
        uc.emu_stop()

    mu.hook_add(UC_HOOK_INSN, hook_out, None, 1, 0, UC_X86_INS_OUT)
    mu.hook_add(UC_HOOK_INSN, hook_in, None, 1, 0, UC_X86_INS_IN)
    mu.hook_add(UC_HOOK_MEM_UNMAPPED, hook_unmapped)
    mu.hook_add(UC_HOOK_INTR, hook_intr)

    try:
        mu.emu_start(syms['kmain'], 0, count=args['max'])
    except Exception as e:
        if not state['reason']:
            state['reason'] = f'exception: {e} rip={hex(mu.reg_read(UC_X86_REG_RIP))}'

    out = serial.decode('latin1', errors='replace')
    print('--- SERIAL ---')
    print(out)
    print('--- END SERIAL ---')
    print('exit=', state['exit'], 'reason=', state['reason'])

    ok = True

    def check(name, cond):
        nonlocal ok
        print(('[OK]   ' if cond else '[MISS] ') + name)
        if not cond:
            ok = False

    for needle in DEFAULT_EXPECT + args['expect']:
        check(f'serial contains {needle!r}', needle in out)

    check('PIC master initialized (0x11)', 0x11 in ports.get(0x20, []))
    check('PIC slave initialized (0x11)', 0x11 in ports.get(0xA0, []))
    check('PIC master remapped to 0x20', 0x20 in ports.get(0x21, []))
    check('PIC slave remapped to 0x28', 0x28 in ports.get(0xA1, []))
    check('PIT mode 3 configured (0x36)', 0x36 in ports.get(0x43, []))
    check('debug-exit success (0x10)', state['exit'] == 0x10)

    print('RESULT:', 'PASS' if ok else 'FAIL')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
