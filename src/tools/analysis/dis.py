# usage: dis.py <exe> <va_hex> <nbytes>   (x64 disassembly via capstone, read-only)
import sys, struct
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
exe, va, n = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3])
d = open(exe, 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; ns = struct.unpack_from('<H', d, pe+6)[0]; oh = struct.unpack_from('<H', d, pe+20)[0]
base = 0x140000000
for i in range(ns):
    s = pe + 24 + oh + i*40
    vs, vaddr, rs, ro = struct.unpack_from('<IIII', d, s+8)
    if vaddr <= va-base < vaddr+max(vs, rs):
        off = ro + va - base - vaddr; break
for ins in Cs(CS_ARCH_X86, CS_MODE_64).disasm(d[off:off+n], va):
    print(f"{ins.address:x}  {ins.mnemonic} {ins.op_str}")
