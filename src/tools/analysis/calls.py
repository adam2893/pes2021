# usage: calls.py <exe> <target_va_hex> [...] -> sites of E8/E9 rel32 to each target (read-only, executable sections)
import sys, struct, re
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; ns = struct.unpack_from('<H', d, pe+6)[0]; oh = struct.unpack_from('<H', d, pe+20)[0]
base = 0x140000000
for t in sys.argv[2:]:
    tgt = int(t, 16)
    for i in range(ns):
        s = pe + 24 + oh + i*40
        vs, vaddr, rs, ro = struct.unpack_from('<IIII', d, s+8); ch = struct.unpack_from('<I', d, s+36)[0]
        if not ch & 0x20000000: continue
        for m in re.finditer(rb'[\xe8\xe9]', d[ro:ro+rs]):
            o = m.start(); va = base + vaddr + o
            if o + 5 <= rs and va + 5 + struct.unpack_from('<i', d, ro+o+1)[0] == tgt:
                print(t, hex(va), 'call' if d[ro+o] == 0xe8 else 'jmp')
