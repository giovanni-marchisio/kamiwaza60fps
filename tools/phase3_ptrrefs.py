#!/usr/bin/env python3
"""Search .data/.rdata/_RDATA for 8-byte stores of the absolute address
0x140000000 + 0xE099E0 (i.e. places that hold a pointer to FUN_140e099e0).

Also reports the 8-byte LE pattern for any nearby function so we can
recognise function-pointer tables.
"""
import struct
import sys

EXE = sys.argv[1] if len(sys.argv) > 1 else \
    "game/Kamiwaza/Binaries/Win64/backup/junk/Kamiwaza.exe.bak"

IMAGE_BASE = 0x140000000
TARGET_RVA = 0xE099E0
TARGET_VA = IMAGE_BASE + TARGET_RVA
TARGET_BYTES = struct.pack("<Q", TARGET_VA)

data = open(EXE, "rb").read()
e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
off = e_lfanew + 4
nsec = struct.unpack_from("<H", data, off + 2)[0]
size_opt = struct.unpack_from("<H", data, off + 16)[0]
opt_off = off + 20
sec_off = opt_off + size_opt

sections = []
for i in range(nsec):
    s = sec_off + i * 40
    name = data[s:s + 8].rstrip(b"\0").decode(errors="replace")
    vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", data, s + 8)
    sections.append((name, vaddr, vsize, roff, rsize))

def va_to_off(va):
    for name, vaddr, vsize, roff, rsize in sections:
        if vaddr <= va < vaddr + max(vsize, rsize):
            return name, roff + (va - vaddr)
    return None, None

print(f"Looking for pointer value {TARGET_VA:#010x} ({TARGET_BYTES.hex()}) in data sections...\n")
found = []
for name, vaddr, vsize, roff, rsize in sections:
    base = data[roff:roff + rsize]
    idx = 0
    while True:
        idx = base.find(TARGET_BYTES, idx)
        if idx == -1:
            break
        file_off = roff + idx
        # The VA of the location holding the pointer:
        loc_va = vaddr + idx
        fname, _ = va_to_off(loc_va)
        found.append((name, loc_va, file_off))
        idx += 1

print(f"== {len(found)} data reference(s) to {TARGET_VA:#010x} ==")
for secname, loc_va, file_off in sorted(found):
    print(f"  section={secname:8}  holds pointer at VA {loc_va:#010x} (file {file_off:#010x})")

# --- Now: look for the *thunk* pattern. In UE4, a function is often
# referenced via a small thunk:  <bytes that are the func start> ...
# Instead, let's find where the original function's FIRST bytes appear
# as a data blob (function-pointer tables sometimes store raw code).
# More useful: find all `jmp rel32` / `call` that could be thunks TO this
# function by scanning for the 5-byte E9/E8 we already did. Since that
# found nothing, the reference must be an absolute pointer in data.
#
# Let's also dump the 32 bytes around each data hit for context.
print("\n== context (32 bytes) around each hit ==")
for secname, loc_va, file_off in sorted(found):
    lo = max(0, file_off - 16)
    chunk = data[lo:file_off + 16]
    print(f"  VA {loc_va:#010x}: {chunk.hex(' ')}")
