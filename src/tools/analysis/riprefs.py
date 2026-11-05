# usage: riprefs.py <exe> <target_va_hex>  -> code sites with a rip-relative reference to target (mov/lea forms)
import sys, struct, re
d = open(sys.argv[1], 'rb').read(); tgt = int(sys.argv[2], 16)
pe = struct.unpack_from('<I', d, 0x3c)[0]; ns = struct.unpack_from('<H', d, pe+6)[0]; oh = struct.unpack_from('<H', d, pe+20)[0]
pat = re.compile(rb'[\x48\x4c](?:\x89|\x8b|\x8d)[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]', re.S)
for i in range(ns):
    s = pe+24+oh+i*40; name = d[s:s+8].rstrip(b'\0').decode(); vs, va, rs, ro = struct.unpack_from('<IIII', d, s+8); ch = struct.unpack_from('<I', d, s+36)[0]
    if not ch & 0x20000000: continue
    for m in pat.finditer(d, ro, ro+rs):
        p = m.start(); disp = struct.unpack_from('<i', d, p+3)[0]; ins_va = 0x140000000 + va + p - ro
        if ins_va + 7 + disp == tgt:
            op = {0x89: 'store', 0x8b: 'load', 0x8d: 'lea'}[d[p+1]]
            print(name, hex(ins_va), op)
