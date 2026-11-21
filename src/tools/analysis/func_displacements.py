#!/usr/bin/env python3
"""Read-only: large memory displacements (EditData field offsets, >= 0x10000) each listed function uses, with the instruction kind.
usage: func_displacements.py <exe> <va> ..."""
import struct, sys, bisect
from collections import Counter
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_MEM
X = sys.argv[1]
d = open(X, 'rb').read()
pe = struct.unpack_from('<I', d, 0x3C)[0]; ns = struct.unpack_from('<H', d, pe + 6)[0]; oh = struct.unpack_from('<H', d, pe + 20)[0]
secs = [struct.unpack_from('<8sIIIIIIHHI', d, pe + 24 + oh + 40 * i) for i in range(ns)]
B = 0x140000000
def off(va):
    r = va - B
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]) and r - s[2] < s[3]: return s[4] + r - s[2]
ddir = pe + 24 + 0x70
er, es = struct.unpack_from('<II', d, ddir + 24)
o = off(B + er)
funcs = sorted((B + struct.unpack_from('<I', d, o + 12 * i)[0], B + struct.unpack_from('<I', d, o + 12 * i + 4)[0]) for i in range(es // 12))
starts = [f[0] for f in funcs]
md = Cs(CS_ARCH_X86, CS_MODE_64); md.detail = True
for a in sys.argv[2:]:
    va = int(a, 16); i = bisect.bisect_right(starts, va) - 1; f = funcs[i]
    c = Counter()
    for ins in md.disasm(d[off(f[0]):off(f[0]) + f[1] - f[0]], f[0]):
        for op in ins.operands:
            if op.type == X86_OP_MEM and op.mem.base not in (0,) and abs(op.mem.disp) >= 0x10000 and md.reg_name(op.mem.base) != 'rip':
                c[(hex(op.mem.disp), 'w' if ins.operands[0].type == X86_OP_MEM and ins.mnemonic.startswith('mov') else 'r')] += 1
    print(hex(f[0]), hex(f[1] - f[0]), ' '.join('%s%s' % (k[0], k[1]) for k, _ in sorted(c.items())))
