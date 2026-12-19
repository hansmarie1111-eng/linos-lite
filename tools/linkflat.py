#!/usr/bin/env python3
"""Minimal ELF64 ET_REL linker -> flat binary for LinOS-Lite.
Supports x86_64 reloc types needed by our freestanding kernel.
"""
import struct, sys, os

ELF_MAGIC = b'\x7fELF'
SHT_PROGBITS, SHT_SYMTAB, SHT_STRTAB, SHT_RELA, SHT_NOBITS, SHT_REL = 1,2,3,4,8,9
STB_LOCAL, STB_GLOBAL, STB_WEAK = 0,1,2
SHN_UNDEF, SHN_ABS, SHN_COMMON = 0, 0xfff1, 0xfff2

R_X86_64_64 = 1
R_X86_64_PC32 = 2
R_X86_64_32 = 10
R_X86_64_32S = 11
R_X86_64_PLT32 = 4

class Section:
    def __init__(self, name, sh_type, sh_flags, sh_addralign, data, sh_size):
        self.name=name; self.type=sh_type; self.flags=sh_flags; self.addralign=max(sh_addralign,1)
        self.data=bytearray(data); self.size=sh_size; self.vaddr=0
        self.relas=[] # (offset, type, sym_idx, addend)

class Symbol:
    def __init__(self, name, st_shndx, st_value, st_size, st_bind, st_type):
        self.name=name; self.shndx=st_shndx; self.value=st_value; self.size=st_size
        self.bind=st_bind; self.type=st_type; self.resolved=None

class Obj:
    def __init__(self, path):
        d = open(path,'rb').read()
        assert d[:4]==ELF_MAGIC and d[4]==2 and d[5]==1
        (ei,etype,machine,ver,entry,phoff,shoff,flags,ehsize,phentsize,phnum,shentsize,shnum,shstrndx) = struct.unpack_from('<16sHHIQQQIHHHHHH', d, 0)
        assert etype in (1,3) # REL or DYN? we want REL
        shdrs=[]
        for i in range(shnum):
            off=shoff+i*shentsize
            sh_name,sh_type,sh_flags,sh_addr,sh_offset,sh_size,sh_link,sh_info,sh_addralign,sh_entsize = struct.unpack_from('<IIQQQQIIQQ', d, off)
            shdrs.append((sh_name,sh_type,sh_flags,sh_addr,sh_offset,sh_size,sh_link,sh_info,sh_addralign,sh_entsize))
        # section name string table
        _,_,_,_,stroff,strsize,_,_,_,_ = shdrs[shstrndx]
        shstr = d[stroff:stroff+strsize]
        def get_name(off):
            end = shstr.find(b'\x00', off)
            return shstr[off:end].decode('latin1')
        self.sections=[]
        for i,(sh_name,sh_type,sh_flags,sh_addr,sh_offset,sh_size,sh_link,sh_info,sh_addralign,sh_entsize) in enumerate(shdrs):
            name=get_name(sh_name)
            if sh_type == SHT_NOBITS:
                data=b'\x00'*sh_size
            else:
                data=d[sh_offset:sh_offset+sh_size]
            sec=Section(name,sh_type,sh_flags,sh_addralign,data,sh_size)
            sec._link=sh_link; sec._info=sh_info; sec._entsize=sh_entsize; sec._index=i
            self.sections.append(sec)
        # parse symtabs and relas
        self.symbols=[]
        self._symsec_index=None
        for sec in self.sections:
            if sec.type == SHT_SYMTAB:
                self._symsec_index = sec._index
                strsec = self.sections[sec._link]
                strtab = bytes(strsec.data)
                n = len(sec.data)//sec._entsize
                for i in range(n):
                    st_name,st_info,st_other,st_shndx,st_value,st_size = struct.unpack_from('<IBBHQQ', sec.data, i*sec._entsize)
                    nm_end=strtab.find(b'\x00', st_name)
                    nm=strtab[st_name:nm_end].decode('latin1')
                    bind=st_info>>4; typ=st_info&0xf
                    self.symbols.append(Symbol(nm,st_shndx,st_value,st_size,bind,typ))
        for sec in self.sections:
            if sec.type == SHT_RELA:
                target = self.sections[sec._info]
                n = len(sec.data)//sec._entsize
                for i in range(n):
                    r_offset,r_info,r_addend = struct.unpack_from('<QQq', sec.data, i*sec._entsize)
                    sym_idx = r_info >> 32
                    r_type = r_info & 0xffffffff
                    target.relas.append((r_offset,r_type,sym_idx,r_addend))

def align(x,a):
    return (x + a - 1) & ~(a-1)

def link(objs, entry_name, out_bin, out_map=None, base=0x100000):
    # collect sections by category
    cats = [('.text', lambda n,f: n.startswith('.text')),
            ('.rodata', lambda n,f: n.startswith('.rodata') or n.startswith('.rdata')),
            ('.data', lambda n,f: n.startswith('.data')),
            ('.bss', lambda n,f: n.startswith('.bss') or n.startswith('COMMON'))]
    # assign vaddrs
    placed = [] # (cat_name, obj, sec)
    for cat_name, pred in cats:
        for o in objs:
            for s in o.sections:
                if s.type in (SHT_PROGBITS, SHT_NOBITS) and (s.flags & 0x2 or s.type==SHT_NOBITS): # SHF_ALLOC
                    if pred(s.name, s.flags):
                        placed.append((cat_name,o,s))
    # Also catch any alloc sections not matched
    for o in objs:
        for s in o.sections:
            if s.type in (SHT_PROGBITS, SHT_NOBITS) and (s.flags & 0x2):
                if not any(s is p[2] for p in placed):
                    # put in text by default
                    placed.append(('.text',o,s))
    cur = base
    cat_order = ['.text','.rodata','.data','.bss']
    layout = []
    for cat in cat_order:
        # align start of category to 16
        cur = align(cur, 16)
        for cn,o,s in placed:
            if cn != cat: continue
            cur = align(cur, s.addralign)
            s.vaddr = cur
            cur += s.size
            layout.append(s)
    image_size = cur - base
    # second pass: bss doesn't occupy file bytes but occupies memory; for flat binary we include it as zeros
    # Build global symbol table
    globalsyms = {}
    for o in objs:
        for sym in o.symbols:
            if sym.name == '' or sym.shndx == SHN_UNDEF: continue
            if sym.bind == STB_LOCAL: continue
            sec = o.sections[sym.shndx] if sym.shndx < len(o.sections) else None
            if sec is None: continue
            if sec.vaddr == 0 and not (sec.flags & 0x2) and sec.name not in ('.text','.rodata','.data','.bss'):
                # non-alloc like .comment; skip
                pass
            val = sec.vaddr + sym.value
            if sym.name in globalsyms:
                # keep first strong def
                pass
            else:
                globalsyms[sym.name]=val
    # Also add section symbols / locals resolution helper
    def resolve(o, sym_idx):
        sym = o.symbols[sym_idx]
        if sym.name in globalsyms:
            return globalsyms[sym.name]
        if sym.shndx == SHN_UNDEF:
            # undefined - maybe weak
            if sym.bind == STB_WEAK: return 0
            raise RuntimeError(f'Undefined symbol: {sym.name}')
        if sym.shndx in (SHN_ABS,):
            return sym.value
        sec = o.sections[sym.shndx]
        return sec.vaddr + sym.value
    # Apply relocations
    for o in objs:
        for sec in o.sections:
            if not sec.relas: continue
            for r_offset,r_type,sym_idx,r_addend in sec.relas:
                S = resolve(o, sym_idx)
                P = sec.vaddr + r_offset
                A = r_addend
                if r_type == R_X86_64_64:
                    val = (S + A) & 0xffffffffffffffff
                    struct.pack_into('<Q', sec.data, r_offset, val)
                elif r_type in (R_X86_64_PC32, R_X86_64_PLT32):
                    val = S + A - P
                    if not (-2**31 <= val < 2**31):
                        raise RuntimeError(f'PC32 overflow for {o.symbols[sym_idx].name}: {val}')
                    struct.pack_into('<i', sec.data, r_offset, val)
                elif r_type == R_X86_64_32:
                    val = S + A
                    if val > 0xffffffff:
                        raise RuntimeError(f'R_X86_64_32 overflow for {o.symbols[sym_idx].name}: {hex(val)}')
                    struct.pack_into('<I', sec.data, r_offset, val & 0xffffffff)
                elif r_type == R_X86_64_32S:
                    val = S + A
                    if not (-2**31 <= val < 2**31):
                        raise RuntimeError(f'R_X86_64_32S overflow for {o.symbols[sym_idx].name}: {val}')
                    struct.pack_into('<i', sec.data, r_offset, val)
                else:
                    raise RuntimeError(f'Unsupported reloc type {r_type} in {sec.name} sym {o.symbols[sym_idx].name}')

    # Emit flat binary
    # find max end
    end = base
    for s in layout:
        end = max(end, s.vaddr + s.size)
    img = bytearray(end - base)
    for s in layout:
        off = s.vaddr - base
        img[off:off+len(s.data)] = s.data
    open(out_bin,'wb').write(img)
    entry = globalsyms.get(entry_name)
    if entry is None:
        raise RuntimeError(f'Entry symbol {entry_name} not found')
    # map
    if out_map:
        with open(out_map,'w') as f:
            f.write(f'BASE {hex(base)} END {hex(end)} SIZE {end-base} ENTRY {hex(entry)}\n')
            for s in layout:
                f.write(f'  {hex(s.vaddr)}..{hex(s.vaddr+s.size)} {s.name}\n')
            for k,v in sorted(globalsyms.items(), key=lambda x:x[1]):
                f.write(f'  SYM {hex(v)} {k}\n')
    print(f'Linked {out_bin}: {end-base} bytes, entry {hex(entry)}')
    return entry

if __name__ == '__main__':
    # args: -o out.bin -e entry -Tbase 0x100000 -map out.map inputs...
    out='kernel.bin'; entry='kernel_entry'; base=0x100000; mapf=None; inputs=[]
    i=1
    while i < len(sys.argv):
        a=sys.argv[i]
        if a=='-o': i+=1; out=sys.argv[i]
        elif a=='-e': i+=1; entry=sys.argv[i]
        elif a=='--base': i+=1; base=int(sys.argv[i],0)
        elif a=='-map': i+=1; mapf=sys.argv[i]
        else: inputs.append(a)
        i+=1
    objs=[Obj(p) for p in inputs]
    link(objs, entry, out, mapf, base)
