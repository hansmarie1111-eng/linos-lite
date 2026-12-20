"""Regression test for tools/elf2flat.py.
Builds a synthetic ELF64 (what `ld -n -N -Ttext 0x100000` would produce:
packed PT_LOAD segments, .bss absent from the file), runs the extractor
on it, and verifies the flat image bytes and the emitted symbol map.
No toolchain or network needed; temp files are created in the system temp
dir and cleaned up on exit."""
import os
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP = tempfile.mkdtemp(prefix='elf2flat-')

# name, flags, vaddr, filesz, memsz, file payload
SECTIONS = [
    ('.text', 0x3, 0x100000, 8, 8, b'\xf9\xff' + b'\x90' * 6),
    ('.rodata', 0x2, 0x100008, 4, 4, b'\xde\xad\xbe\xef'),
    ('.data', 0x3, 0x10000c, 4, 4, b'\x01\x02\x03\x04'),
    ('.bss', 0x3, 0x100010, 0, 16, b''),
]

EHDR = 64
PHENT, PHS = 56, 2
DATA_OFF = EHDR + PHS * PHENT

# section file offsets, in order
sec_offs, off = [], DATA_OFF
for n, flags, vaddr, filesz, memsz, payload in SECTIONS:
    sec_offs.append(off)
    off += filesz
SHSTR_OFF = off

shstr = b'\x00'
name_idx = {}
for n, *_ in SECTIONS + [('.shstrtab',)]:
    name_idx[n] = len(shstr)
    shstr += n.encode() + b'\x00'
assert len(shstr) == 36
SHDR_OFF = SHSTR_OFF + len(shstr)
SHENT, SHNUM = 64, 5 + 1

shdrs = [(0, 0, 0, 0, 0, 0, 0, 0, 0, 0)]
for i, (n, flags, vaddr, filesz, memsz, payload) in enumerate(SECTIONS):
    shdrs.append((name_idx[n], 1, flags, vaddr, sec_offs[i], filesz, 0, 0, 4, 0))
shdrs.append((name_idx['.shstrtab'], 3, 0, 0, SHSTR_OFF, len(shstr),
              1 + len(SECTIONS), 0, 1, 0))

phdrs = [
    # PT_LOAD text+rodata: R-X
    (1, 5, DATA_OFF, 0x100000, 0, 12, 12, 0x1000),
    # PT_LOAD data+bss: RW
    (1, 6, DATA_OFF + 12, 0x10000c, 0, 4, 4 + 16, 0x1000),
]

ident = b'\x7fELF' + bytes([2, 1, 1]) + b'\x00' * 8
ehdr = struct.pack('<16sHHIQQQIHHHHHH',
                   ident, 2, 0x3e, 1, 0x100000, EHDR + 0, SHDR_OFF, 0,
                   64, PHENT, PHS, SHENT, SHNUM, 5)

blob = bytearray(ehdr)
for ph in phdrs:
    blob += struct.pack('<IIQQQQQQ', *ph)
for n, flags, vaddr, filesz, memsz, payload in SECTIONS:
    blob += payload
blob += shstr
for sh in shdrs:
    blob += struct.pack('<IIQQQQIIQQ', *sh)
assert len(blob) == SHDR_OFF + SHNUM * SHENT

elf_path = os.path.join(TMP, 'test_elf2flat_input.elf')
with open(elf_path, 'wb') as f:
    f.write(bytes(blob))

linkmap = os.path.join(TMP, 'test_elf2flat.linkmap')
with open(linkmap, 'w') as f:
    f.write('\n'.join([
        '# 0100000 . + 00000000 .text',
        ' 0x100000 kernel_entry',
        ' 0x100004 console_init',
        ' 0x10000c gdt_desc',
        ' 0x100012 heap_start',
        ' 0x100400 some_global',
        ' 0x101000 out_of_range_sym',
        ' 0x100020 __compiler_dependent__',
    ]))

out_bin = os.path.join(TMP, 'test_elf2flat_out.bin')
out_map = os.path.join(TMP, 'test_elf2flat_out.map')
r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'elf2flat.py'),
                    elf_path, out_bin, '--base', '0x100000',
                    '--linkmap', linkmap, '--map', out_map])
assert r.returncode == 0, r

img = open(out_bin, 'rb').read()
# expected flat: text(8) rodata(4) data(4) bss(16 zeros) = 32
assert len(img) == 32, len(img)
assert img[0] == 0xf9 and img[1] == 0xff, 'text bytes'
assert img[8:12] == b'\xde\xad\xbe\xef', 'rodata bytes'
assert img[12:16] == b'\x01\x02\x03\x04', 'data bytes'
assert img[16:] == b'\x00' * 16, 'bss zeros'

mp = open(out_map).read()
print(mp)
assert 'BASE 0x100000 END 0x100020 SIZE 32 ENTRY 0x100000' in mp
assert '  SYM 0x100000 kernel_entry' in mp
assert '  SYM 0x100012 heap_start' in mp
assert '  SYM 0x10000c gdt_desc' in mp
assert 'out_of_range_sym' not in mp
assert 'some_global' not in mp
assert '__compiler_dependent__' not in mp
assert '  SECTION 0x100000 .text' in mp

for p in (elf_path, linkmap, out_bin, out_map):
    os.remove(p)
shutil.rmtree(TMP)
print('elf2flat synthetic test: OK')
