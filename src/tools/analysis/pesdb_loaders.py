#!/usr/bin/env python3
"""Read-only: every call to Pesdb_GetTableData (0x14125F290) / Pesdb_GetTableCount (0x14125F2C0), the containing function (from .pdata)
and the table index in edx, resolved by a forward constant walk over the function (mov imm, xor self, lea [reg+imm], mov reg, reg,
add/sub/inc imm). Index names from the file name table 0x1434D66F0. usage: pesdb_loaders.py <exe>"""
import struct, sys
from collections import defaultdict
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_REG, X86_OP_IMM, X86_OP_MEM
X = sys.argv[1]
d = open(X, 'rb').read()
pe = struct.unpack_from('<I', d, 0x3C)[0]; ns = struct.unpack_from('<H', d, pe + 6)[0]; oh = struct.unpack_from('<H', d, pe + 20)[0]
secs = [struct.unpack_from('<8sIIIIIIHHI', d, pe + 24 + oh + 40 * i) for i in range(ns)]
B = 0x140000000
def off(va):
    r = va - B
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]) and r - s[2] < s[3]: return s[4] + r - s[2]
def cstr(va):
    o = off(va); return None if o is None else d[o:o + 64].split(b'\0')[0].decode(errors='replace')
names = {}
tab = 0x1434D66F0 - 24 * 8
for i in range(40):
    p = struct.unpack_from('<Q', d, off(tab + 8 * i))[0]
    s = cstr(p) if p else None
    if s and s.endswith('.bin'): names[i] = s
# .pdata
ddir = pe + 24 + (0x70 if struct.unpack_from('<H', d, pe + 24)[0] == 0x20B else 0x60)
exc_rva, exc_sz = struct.unpack_from('<II', d, ddir + 8 * 3)
funcs = []
o = off(B + exc_rva)
for i in range(exc_sz // 12):
    b, e, _ = struct.unpack_from('<III', d, o + 12 * i)
    funcs.append((B + b, B + e))
funcs.sort()
import bisect
starts = [f[0] for f in funcs]
def func_of(va):
    i = bisect.bisect_right(starts, va) - 1
    return funcs[i] if i >= 0 and funcs[i][0] <= va < funcs[i][1] else None
T = {0x14125F290: 'data', 0x14125F2C0: 'count'}
sites = []
for s in secs:
    if not s[9] & 0x20000000: continue
    base, raw, n = B + s[2], s[4], s[3]
    blob = d[raw:raw + n]; i = blob.find(b'\xe8')
    while i != -1 and i + 5 <= n:
        t = base + i + 5 + struct.unpack_from('<i', blob, i + 1)[0]
        if t in T: sites.append((base + i, T[t]))
        i = blob.find(b'\xe8', i + 1)
md = Cs(CS_ARCH_X86, CS_MODE_64); md.detail = True
R32 = lambda r: md.reg_name(r)
FAM = {}
for a, b4, b2, b1 in [('rax', 'eax', 'ax', 'al'), ('rbx', 'ebx', 'bx', 'bl'), ('rcx', 'ecx', 'cx', 'cl'), ('rdx', 'edx', 'dx', 'dl'), ('rsi', 'esi', 'si', 'sil'),
                      ('rdi', 'edi', 'di', 'dil'), ('rbp', 'ebp', 'bp', 'bpl')] + [('r%d' % k, 'r%dd' % k, 'r%dw' % k, 'r%db' % k) for k in range(8, 16)]:
    for x in (a, b4, b2, b1): FAM[x] = a
res = defaultdict(list)  # function -> [(site, kind, index)]
byfunc = defaultdict(list)
for va, kind in sites: byfunc[func_of(va)].append((va, kind))
for f, ss in byfunc.items():
    if f is None:
        for va, kind in ss: res[None].append((va, kind, None))
        continue
    code = d[off(f[0]):off(f[0]) + (f[1] - f[0])]
    want = {va for va, _ in ss}
    st = {}
    for ins in md.disasm(code, f[0]):
        if ins.address in want:
            res[f].append((ins.address, dict(ss)[ins.address], st.get('rdx')))
        m = ins.mnemonic; ops = ins.operands
        try:
            if m == 'call':
                for r in ('rax', 'rcx', 'rdx', 'r8', 'r9', 'r10', 'r11'): st.pop(r, None)
                continue
            if len(ops) >= 1 and ops[0].type == X86_OP_REG:
                dst = FAM.get(R32(ops[0].reg))
                if dst is None: continue
                v = None
                if m == 'xor' and len(ops) == 2 and ops[1].type == X86_OP_REG and FAM.get(R32(ops[1].reg)) == dst: v = 0
                elif m == 'mov' and ops[1].type == X86_OP_IMM: v = ops[1].imm & 0xFFFFFFFF
                elif m == 'mov' and ops[1].type == X86_OP_REG: v = st.get(FAM.get(R32(ops[1].reg)))
                elif m == 'lea' and ops[1].type == X86_OP_MEM and ops[1].mem.index == 0 and ops[1].mem.base != 0:
                    bv = st.get(FAM.get(R32(ops[1].mem.base)))
                    v = None if bv is None else (bv + ops[1].mem.disp) & 0xFFFFFFFF
                elif m in ('add', 'sub') and ops[1].type == X86_OP_IMM and dst in st:
                    v = (st[dst] + (ops[1].imm if m == 'add' else -ops[1].imm)) & 0xFFFFFFFF
                elif m == 'inc' and dst in st: v = st[dst] + 1
                if v is None: st.pop(dst, None)
                else: st[dst] = v
            if m in ('jmp', 'ret') or m.startswith('j'):
                pass  # linear walk: values carried across branches (checked by hand where it matters)
        except Exception:
            pass
out = defaultdict(set)
for f, v in res.items():
    for va, kind, idx in v:
        out[idx].add((f[0] if f else None, kind))
for idx in sorted(out, key=lambda x: (x is None, x if x is not None else 0)):
    fs = sorted({hex(a) if a else '?' for a, _ in out[idx]})
    print('%-4s %-34s %s' % (idx, names.get(idx, '?') if idx is not None else 'unresolved', ' '.join(fs)))
print('sites', len(sites), 'functions', len(byfunc))
