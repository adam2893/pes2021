# usage: imm_scan.py <PES2021.exe> <hex imm32> [...]  -> VA of every little-endian occurrence in the .trace code section
import struct, sys
b = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', b, 0x3C)[0]
ns, oh = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]
base = struct.unpack_from('<Q', b, pe + 24 + 24)[0]
for i in range(ns):
    s = pe + 24 + oh + 40 * i
    if b[s:s + 8].rstrip(b'\0') != b'.trace': continue
    va, raw_size, raw = struct.unpack_from('<I', b, s + 12)[0], struct.unpack_from('<I', b, s + 16)[0], struct.unpack_from('<I', b, s + 20)[0]
    for imm in sys.argv[2:]:
        pat, j = struct.pack('<I', int(imm, 16)), raw
        while (j := b.find(pat, j, raw + raw_size)) >= 0:
            print(imm, hex(base + va + j - raw)); j += 1
