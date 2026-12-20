#!/usr/bin/env python3
"""Extract a flat binary from an ELF64 image linked at a fixed base.
Usage: elf2flat.py input.elf output.bin --base 0x100000 --linkmap kernel.linkmap --map kernel.map

The bootloader loads the flat image at --base and starts execution there.
The Makefile links with `-n -N -Ttext 0x100000`, so the PT_LOAD segments
are packed contiguously and the flat image is the byte range from the
lowest loadable address to the highest, with .bss zero-filled.
"""
import re
import struct
import sys

PT_LOAD = 1
SHF_ALLOC = 0x2
SHT_STRTAB = 3

SYMBOL_RE = re.compile(r'^\s+0x([0-9a-fA-F]+)\s+([A-Za-z_.$][A-Za-z0-9_.$]*)\s*$')


def parse_elf(d):
    assert d[:4] == b'\x7fELF', 'not an ELF file'
    assert d[4] == 2, 'expected ELF64'
    assert d[5] == 1, 'expected little-endian'
    (e_type, e_machine, _e_ver, e_entry, e_phoff, e_shoff, _e_flags,
     _e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum,
     _e_shstrndx) = struct.unpack_from(
        '<HHIQQQIHHHHHH', d, 16)
    assert e_machine == 0x3E, 'expected x86-64'
    phdrs = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, _p_flags, p_offset, p_vaddr, _p_paddr, p_filesz, p_memsz, _p_align = \
            struct.unpack_from('<IIQQQQQQ', d, off)
        phdrs.append({'type': p_type, 'offset': p_offset, 'vaddr': p_vaddr,
                     'filesz': p_filesz, 'memsz': p_memsz})
    if e_shoff == 0:
        shdrs, shstr_off = [], 0
    else:
        if e_shnum == 0:
            e_shnum = struct.unpack_from('<I', d, e_shoff + 20)[0]
        shdrs = []
        for i in range(e_shnum):
            off = e_shoff + i * e_shentsize
            # ELF64 Shdr: name(4) type(4) flags(8) addr(8) offset(8) size(8)
            #            link(4) info(4) addralign(8) entsize(8)
            fields = struct.unpack_from('<IIQQQQIIQQ', d, off)
            shdrs.append(dict(zip(
                ('name', 'type', 'flags', 'addr', 'offset', 'size',
                 'link', 'info', 'addralign', 'entsize'), fields)))
        shstr_off = 0
        for s in shdrs:
            if s['type'] == SHT_STRTAB:
                shstr_off = s['offset']
                break
    return e_phoff, phdrs, shdrs, shstr_off


def parse_linkmap(path):
    syms = []
    with open(path, 'r', encoding='utf-8', errors='ignore') as f:
        for line in f:
            m = SYMBOL_RE.match(line.rstrip('\n'))
            if not m:
                continue
            addr = int(m.group(1), 16)
            name = m.group(2)
            if name.startswith('__') and name.endswith('__'):
                continue
            syms.append((name, addr))
    return syms


def main():
    inp = sys.argv[1]
    out = sys.argv[2]
    base = 0x100000
    linkmap = None
    map_out = None
    for i, a in enumerate(sys.argv):
        if a == '--base':
            base = int(sys.argv[i + 1], 0)
        elif a == '--linkmap':
            linkmap = sys.argv[i + 1]
        elif a == '--map':
            map_out = sys.argv[i + 1]

    d = open(inp, 'rb').read()
    _phoff, phdrs, shdrs, shstr_off = parse_elf(d)
    loads = [p for p in phdrs if p['type'] == PT_LOAD]
    if not loads:
        print('no PT_LOAD segments')
        sys.exit(1)
    low = min(p['vaddr'] for p in loads)
    high = max(p['vaddr'] + p['memsz'] for p in loads)
    img = bytearray(high - low)
    for p in loads:
        off = p['vaddr'] - low
        data = d[p['offset']:p['offset'] + p['filesz']]
        img[off:off + len(data)] = data
    open(out, 'wb').write(img)

    if linkmap and map_out:
        syms = parse_linkmap(linkmap)
        secnames = {}
        for s in shdrs:
            if s['flags'] & SHF_ALLOC and s['addr'] and s['name']:
                seg = d[shstr_off + s['name']:shstr_off + s['name'] + 64]
                name = seg.split(b'\x00', 1)[0].decode('latin1')
                secnames[s['addr']] = name
        seen = set()
        with open(map_out, 'w', encoding='utf-8') as f:
            f.write(f'BASE {hex(base)} END {hex(base + len(img))} '
                    f'SIZE {len(img)} ENTRY {hex(low)}\n')
            for addr, name in sorted(secnames.items()):
                if low <= addr < high:
                    f.write(f'  SECTION {hex(addr)} {name}\n')
            for name, addr in syms:
                if name in seen:
                    continue
                seen.add(name)
                if low <= addr < high:
                    f.write(f'  SYM {hex(addr)} {name}\n')
    print(f'elf2flat: {inp} -> {out} size={len(img)} low={hex(low)}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
