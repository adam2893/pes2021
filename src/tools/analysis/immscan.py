# usage: immscan.py <exe> <imm32_hex> -> executable-section VAs where the little-endian imm32 occurs (read-only)
import sys, struct
d = open(sys.argv[1], 'rb').read(); pat = struct.pack('<I', int(sys.argv[2], 16))
pe = struct.unpack_from('<I', d, 0x3c)[0]; ns = struct.unpack_from('<H', d, pe+6)[0]; oh = struct.unpack_from('<H', d, pe+20)[0]
for i in range(ns):
    s = pe + 24 + oh + i*40; vs, vaddr, rs, ro = struct.unpack_from('<IIII', d, s+8); ch = struct.unpack_from('<I', d, s+36)[0]
    if not ch & 0x20000000: continue
    o = d.find(pat, ro, ro+rs)
    while o != -1: print(hex(0x140000000 + vaddr + o - ro)); o = d.find(pat, o+1, ro+rs)
