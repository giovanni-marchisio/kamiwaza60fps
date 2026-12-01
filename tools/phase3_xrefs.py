#!/usr/bin/env python3
"""Find all direct `call rel32` instructions targeting FUN_140e099e0 (RVA 0xE099E0).

Scans every section of the PE linearly (no disasm) for the 5-byte pattern
E8 <rel32> where (VA_of_instruction + 5 + rel32) == 0x140000000 + 0xE099E0.
"""
import struct
import sys

EXE = sys.argv[1] if len(sys.argv) > 1 else \
    "game/Kamiwaza/Binaries/Win64/backup/junk/Kamiwaza.exe.bak"

TARGET_RVA = 0xE099E0
IMAGE_BASE = 0x140000000
TARGET_VA = IMAGE_BASE + TARGET_RVA

# --- minimal PE section parser ---
data = open(EXE, "rb").read()
assert data[0:2] == b"MZ", "not a PE"
e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
assert data[e_lfanew:e_lfanew + 4] == b"PE\0\0"
# COFF header starts at e_lfanew+4
off = e_lfanew + 4
machine, nsec, _timestamp, _symtab, _nsym, size_opt, _flags = \
    struct.unpack_from("<HHIIIHH", data, off)
opt_off = off + 20
magic = struct.unpack_from("<H", data, opt_off)[0]
if magic == 0x20B:      # PE32+
    num_rva_size = struct.unpack_from("<H", data, opt_off + 112)[0]
    sec_off = opt_off + size_opt
elif magic == 0x10B:    # PE32
    num_rva_size = struct.unpack_from("<H", data, opt_off + 92)[0]
    sec_off = opt_off + size_opt
else:
    raise SystemExit("unknown magic")

sections = []
for i in range(nsec):
    s = sec_off + i * 40
    name = data[s:s + 8].rstrip(b"\0").decode(errors="replace")
    vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", data, s + 8)
    sections.append((name, vaddr, vsize, roff, rsize))

print("== sections ==")
for name, vaddr, vsize, roff, rsize in sections:
    print(f"  {name:8} VA={vaddr:#010x} vsize={vsize:#010x}  fileoff={roff:#010x} rsize={rsize:#010x}")

def va_to_off(va):
    for name, vaddr, vsize, roff, rsize in sections:
        if vaddr <= va < vaddr + max(vsize, rsize):
            return name, roff + (va - vaddr)
    return None, None

print(f"\nScanning for call -> {TARGET_VA:#x} ...")
hits = []
for name, vaddr, vsize, roff, rsize in sections:
    base = data[roff:roff + rsize]
    for i in range(len(base) - 5):
        if base[i] == 0xE8:
            rel = struct.unpack_from("<i", base, i + 1)[0]
            ins_va = vaddr + i
            tgt = ins_va + 5 + rel
            if tgt == TARGET_VA:
                fname, _ = va_to_off(ins_va)
                hits.append((ins_va, fname, i))

print(f"\n== {len(hits)} direct call site(s) ==")
for ins_va, fname, i in sorted(hits):
    print(f"  call at VA {ins_va:#010x}  (section {fname}, file byte {i:#08x})")
