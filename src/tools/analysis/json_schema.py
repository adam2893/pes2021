#!/usr/bin/env python3
"""Reader catalogue of the match-constant JSON readers (FINDINGS 2026-11-21, docs/gameplay-discovery-2026-11-21.md).

usage: json_schema.py <exe> <graph_dir> <out.tsv> [--lo 0x141E50000 --hi 0x141EA0000]

Read-only. For every .pdata function in [lo, hi) that calls the JSON member accessor, a linear symbolic walk:
  - `lea rdx, [rip+s]` gives a key string; `call 0x1403842A0` (member) / `0x1403841E0` (index, edx) extend a JSON path held in rax;
  - a call to any other function with a JSON node in rcx is a conversion: its result (rax / xmm0) carries the path and the callee;
  - cvtsd2ss / cvttsd2si / movzx and register moves carry it on;
  - a store of a carried value to [reg + disp] is a field: path, conversion callee, conversion instructions, store width, the base
    register's origin (arg0 / arg1 / a register loaded from them + offset), displacement, instruction address;
  - a call with a JSON node in rdx (or r8) and a struct pointer in rcx is a sub-reader call: callee, the struct pointer's origin and
    offset, the node path.
Volatile registers are dropped at every other call. Branches are walked linearly (no path merging), so a field read on two paths is
listed twice; every row carries its instruction address as evidence. This catalogue is the first step only: which module a reader
belongs to, and how the shipped .o sections lay out the values, are separate questions (see the docs).
Output: TSV rows `kind` = field | subreader | unresolved (a carried value stored to memory the walk cannot attribute).
"""
import bisect, csv, struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG, X86_REG_RIP

exe, graph, out = sys.argv[1], sys.argv[2], sys.argv[3]
lo = int(sys.argv[sys.argv.index('--lo') + 1], 16) if '--lo' in sys.argv else 0x141E50000
hi = int(sys.argv[sys.argv.index('--hi') + 1], 16) if '--hi' in sys.argv else 0x141EA0000
GET_MEMBER, GET_INDEX = 0x1403842A0, 0x1403841E0
d = open(exe, 'rb').read()
pe = struct.unpack_from('<I', d, 0x3C)[0]
ns, oh = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
B = struct.unpack_from('<Q', d, pe + 24 + 24)[0]
secs = [struct.unpack_from('<8sIIIIIIHHI', d, pe + 24 + oh + 40 * i) for i in range(ns)]


def off(va):
    r = va - B
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]) and r - s[2] < s[3]:
            return s[4] + r - s[2]
    return None


def cstr(va):
    o = off(va)
    if o is None:
        return None
    s = d[o:o + 96].split(b'\0')[0]
    return s.decode() if s and all(32 <= c < 127 for c in s) else None


funcs = {}
for r in csv.DictReader(open(graph + '/functions.tsv'), delimiter='\t'):
    va = int(r['va'], 16)
    if lo <= va < hi:
        funcs[va] = int(r['end'], 16)
md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
VOL = {'rax', 'rcx', 'rdx', 'r8', 'r9', 'r10', 'r11'}
XVOL = {'xmm%d' % i for i in range(6)}
FAM = {}
for a, b4, b2, b1 in [('rax', 'eax', 'ax', 'al'), ('rbx', 'ebx', 'bx', 'bl'), ('rcx', 'ecx', 'cx', 'cl'), ('rdx', 'edx', 'dx', 'dl'),
                      ('rsi', 'esi', 'si', 'sil'), ('rdi', 'edi', 'di', 'dil'), ('rbp', 'ebp', 'bp', 'bpl'), ('rsp', 'esp', 'sp', 'spl')] + \
                     [('r%d' % k, 'r%dd' % k, 'r%dw' % k, 'r%db' % k) for k in range(8, 16)]:
    for x in (a, b4, b2, b1):
        FAM[x] = a
for k in range(16):
    FAM['xmm%d' % k] = 'xmm%d' % k
fam = lambda r: FAM.get(md.reg_name(r), md.reg_name(r))

rows = []
for va, end in sorted(funcs.items()):
    o = off(va)
    if o is None:
        continue
    code = d[o:o + (end - va)]
    if struct.pack('<i', 0) is None:
        continue
    st = {'rcx': ('ptr', 'arg0', 0), 'rdx': ('ptr', 'arg1', 0), 'r8': ('ptr', 'arg2', 0), 'r9': ('ptr', 'arg3', 0)}
    calls_member = False
    for ins in md.disasm(code, va):
        m, ops = ins.mnemonic, ins.operands
        try:
            if m == 'call' and ops and ops[0].type == X86_OP_IMM:
                t = ops[0].imm
                rc, rd = st.get('rcx'), st.get('rdx')
                res = None
                if t == GET_MEMBER and rc and rc[0] in ('node', 'ptr') and rd and rd[0] == 'str':
                    base = rc[1] if rc[0] == 'node' else rc
                    res = ('node', (base if isinstance(base, tuple) and base[0] == 'ptr' else None) or (rc[1] if rc[0] == 'node' else None), (rc[2] if rc[0] == 'node' else ()) + (rd[1],))
                    calls_member = True
                    res = ('node', rc[1] if rc[0] == 'node' else rc[1], (rc[2] if rc[0] == 'node' else ()) + (rd[1],))
                elif t == GET_INDEX and rc and rc[0] in ('node', 'ptr'):
                    idx = st.get('rdx')
                    tag = '[%s]' % (idx[1] if idx and idx[0] == 'imm' else '?')
                    res = ('node', rc[1], (rc[2] if rc[0] == 'node' else ()) + (tag,))
                elif rc and rc[0] == 'node':
                    res = ('val', rc[2], hex(t), ())
                elif rd and rd[0] == 'node' and rc and rc[0] == 'ptr':
                    rows.append(('subreader', hex(va), hex(ins.address), hex(t), '%s+%#x' % (rc[1], rc[2]), '.'.join(rd[2]), '', '', ''))
                for r in VOL | XVOL:
                    st.pop(r, None)
                if res is not None:
                    st['rax'] = res
                    if res[0] == 'val':
                        st['xmm0'] = res
                continue
            if m == 'lea' and len(ops) == 2 and ops[1].type == X86_OP_MEM and ops[1].mem.base == X86_REG_RIP:
                s = cstr(ins.address + ins.size + ops[1].mem.disp)
                dst = fam(ops[0].reg)
                if s is not None:
                    st[dst] = ('str', s)
                else:
                    st.pop(dst, None)
                continue
            if m == 'lea' and len(ops) == 2 and ops[1].type == X86_OP_MEM:
                b = st.get(fam(ops[1].mem.base)) if ops[1].mem.base else None
                dst = fam(ops[0].reg)
                if b and b[0] == 'ptr' and ops[1].mem.index == 0:
                    st[dst] = ('ptr', b[1], b[2] + ops[1].mem.disp)
                else:
                    st.pop(dst, None)
                continue
            if m in ('mov', 'movsd', 'movss', 'movzx', 'movsx', 'movsxd', 'cvtsd2ss', 'cvttsd2si', 'cvtss2sd', 'movaps', 'movq', 'movd') and len(ops) == 2:
                a, b = ops
                if a.type == X86_OP_MEM:
                    src = st.get(fam(b.reg)) if b.type == X86_OP_REG else None
                    if src and src[0] == 'val':
                        base = st.get(fam(a.mem.base)) if a.mem.base else None
                        width = a.size
                        conv = ' '.join(src[3])
                        if base and base[0] == 'ptr' and a.mem.index == 0:
                            rows.append(('field', hex(va), hex(ins.address), src[2], '%s+%#x' % (base[1], base[2] + a.mem.disp), '.'.join(src[1]),
                                         conv, str(width), m))
                        else:
                            rows.append(('unresolved', hex(va), hex(ins.address), src[2], md.reg_name(a.mem.base) if a.mem.base else '?', '.'.join(src[1]),
                                         conv, str(width), m))
                    continue
                if a.type == X86_OP_REG:
                    dst = fam(a.reg)
                    if b.type == X86_OP_REG:
                        v = st.get(fam(b.reg))
                        if v and v[0] == 'val' and m != 'mov':
                            v = (v[0], v[1], v[2], v[3] + (m,))
                        if v is None:
                            st.pop(dst, None)
                        else:
                            st[dst] = v
                    elif b.type == X86_OP_IMM:
                        st[dst] = ('imm', b.imm)
                    elif b.type == X86_OP_MEM:
                        base = st.get(fam(b.mem.base)) if b.mem.base else None
                        if base and base[0] == 'ptr' and m == 'mov' and b.mem.index == 0:
                            st[dst] = ('ptr', '%s+%#x*' % (base[1], base[2] + b.mem.disp), 0)  # a pointer loaded from the struct
                        else:
                            st.pop(dst, None)
                    continue
            if m in ('xorps', 'pxor', 'xor') and len(ops) == 2 and ops[0].type == X86_OP_REG and ops[1].type == X86_OP_REG and fam(ops[0].reg) == fam(ops[1].reg):
                st.pop(fam(ops[0].reg), None)
                continue
            if ops and ops[0].type == X86_OP_REG and m not in ('cmp', 'test', 'push', 'ucomiss', 'comiss', 'ucomisd', 'comisd', 'bt'):
                st.pop(fam(ops[0].reg), None)
        except Exception:
            pass
with open(out, 'w') as f:
    f.write('kind\tfunction\taddress\tconversion_or_callee\tdestination\tjson_path\tconv_instructions\tstore_width\tstore_instruction\n')
    for r in rows:
        f.write('\t'.join(r) + '\n')
from collections import Counter
c = Counter(r[0] for r in rows)
print('functions scanned', len(funcs), 'rows', dict(c), 'functions with fields', len({r[1] for r in rows if r[0] == 'field'}))
print('conversions', Counter(r[3] for r in rows if r[0] == 'field').most_common(10))
print('widths', Counter((r[8], r[7]) for r in rows if r[0] == 'field').most_common(10))
