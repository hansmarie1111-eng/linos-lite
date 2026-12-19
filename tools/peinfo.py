import struct
p = r'C:\Projekte\LinOS-Lite\build\kernel.pe'
d = open(p,'rb').read()
peoff = struct.unpack_from('<I', d, 0x3c)[0]
coff = peoff+4
machine, nsec, ts, symptr, nsyms, optsz, chars = struct.unpack_from('<HHIIIHH', d, coff)
opt = coff+20
magic = struct.unpack_from('<H', d, opt)[0]
if magic == 0x20b:
    entry_rva = struct.unpack_from('<I', d, opt+16)[0]
    image_base = struct.unpack_from('<Q', d, opt+24)[0]
    sec_align = struct.unpack_from('<I', d, opt+32)[0]
    file_align = struct.unpack_from('<I', d, opt+36)[0]
    print('entry_rva', hex(entry_rva), 'image_base', hex(image_base), 'sec_align', hex(sec_align), 'file_align', hex(file_align))
else:
    print('magic', hex(magic))
sec_off = opt + optsz
secs=[]
for i in range(nsec):
    name = d[sec_off:sec_off+8].rstrip(b'\x00')
    vsize, va, rsize, rptr, _,_,_,_,schars = struct.unpack_from('<IIIIIIHHI', d, sec_off)
    secs.append((name, va, vsize, rptr, rsize, schars))
    print(' sec', name.decode(), 'va', hex(va), 'vsize', hex(vsize), 'rptr', hex(rptr), 'rsize', hex(rsize))
    sec_off += 40
