#!/usr/bin/env python3
"""Extract a flat binary from a PE32+ image linked at a fixed RVA.
Usage: pe2flat.py input.pe output.bin --base 0x100000 --linkmap kernel.linkmap --map kernel.map

The bootloader loads the flat image at --base and starts execution at offset 0.
GNU ld with i386pep places the first section at RVA 0x1000, so sections are
written relative to the lowest allocated section RVA and the symbol map is
rebased by the same amount.
"""
import re
import struct
import sys


SYMBOL_RE = re.compile(r'^\s+0x([0-9a-fA-F]+)\s+([A-Za-z_.$][A-Za-z0-9_.$]*)\s*$')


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
    peoff = struct.unpack_from('<I', d, 0x3C)[0]
    sig, machine, nsec, ts, symptr, nsyms, ophsz, chars = struct.unpack_from('<IHHIIIHH', d, peoff)
    op = peoff + 24
    magic = struct.unpack_from('<H', d, op)[0]
    assert magic == 0x20b, hex(magic)
    (magic, maj, minv, szcode, szidata, szudata, ep, rva_code, rva_data, imgbase,
     sec_align, file_align, osmaj, osmin, imgmaj, imgmin, submaj, submin, win32ver,
     imgsz, hdrsz, cksum, subsys, dllchars, ssres, sscom, shres, shcom, ldrflags, ndrva) = struct.unpack_from('<HBBIIIIIIQIIHHHHHHIIIIHHQQQQII', d, op)
    sec_off = op + ophsz
    secs = []
    for i in range(nsec):
        name = d[sec_off:sec_off + 8].rstrip(b'\x00')
        vsize, va, rawsize, rawptr, relptr, lnnoptr, nrel, nlno, schars = struct.unpack_from('<IIIIIIHHI', d, sec_off + 8)
        secs.append({'name': name, 'va': va, 'vsize': vsize, 'rawptr': rawptr, 'rawsize': rawsize, 'chars': schars})
        sec_off += 40

    load = [s for s in secs if s['va'] > 0 and s['vsize'] > 0 and s['name'] not in (b'.reloc',)]
    if not load:
        print('no allocatable sections')
        sys.exit(1)
    base_rva = min(s['va'] for s in load)
    end_rva = max(s['va'] + max(s['vsize'], s['rawsize']) for s in load)
    img = bytearray(end_rva - base_rva)
    for s in load:
        off = s['va'] - base_rva
        data = d[s['rawptr']:s['rawptr'] + s['rawsize']] if s['rawptr'] > 0 else b''
        img[off:off + len(data)] = data
    open(out, 'wb').write(img)

    entry = base + (ep - base_rva)
    if ep != base_rva:
        print('WARNING: PE entry RVA != first section RVA:', hex(ep), hex(base_rva))

    if linkmap and map_out:
        syms = parse_linkmap(linkmap)
        seen = set()
        with open(map_out, 'w', encoding='utf-8') as f:
            f.write(f'BASE {hex(base)} END {hex(base + len(img))} SIZE {len(img)} ENTRY {hex(entry)}\n')
            for s in load:
                f.write(f"  SECTION {hex(base + s['va'] - base_rva)} {s['name'].decode('latin1')}\n")
            for name, addr in syms:
                if name in seen:
                    continue
                seen.add(name)
                flat_addr = addr - base_rva
                if base <= flat_addr < base + len(img):
                    f.write(f'  SYM {hex(flat_addr)} {name}\n')
    print(f'pe2flat: {inp} -> {out} size={len(img)} base_rva={hex(base_rva)} entry={hex(entry)}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
