# usage: fstart.py <exe> <va_hex>... -> guessed function start (after int3/ret padding run) for each site, read-only
import sys, struct
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; ns = struct.unpack_from('<H', d, pe+6)[0]; oh = struct.unpack_from('<H', d, pe+20)[0]
base = 0x140000000
def off(va):
    for i in range(ns):
        s = pe + 24 + oh + i*40; vs, vaddr, rs, ro = struct.unpack_from('<IIII', d, s+8)
        if vaddr <= va-base < vaddr+rs: return ro + va - base - vaddr
for t in sys.argv[2:]:
    va = int(t, 16); o = off(va)
    while not (d[o-1] == 0xcc and d[o-2] == 0xcc): o -= 1; va -= 1
    print(t, hex(va))
