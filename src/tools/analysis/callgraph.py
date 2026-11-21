#!/usr/bin/env python3
"""Executable-wide caller/callee graph of PES2021.exe from the exception directory (.pdata) and a linear disassembly of each function.

usage: callgraph.py <exe> <out_dir> [--seeds db/seeds]

Read-only. Writes (derived from the exe: keep under private-reference/):
  functions.tsv  va, end, size, kind (pdata | fragment), name, confidence, seed file   one row per .pdata entry
  edges.tsv      caller_va, callee_va, site_va, type (call | tailjmp), callee_known (pdata start or not)
  indirect.tsv   caller_va, site_va, form (reg | mem | rip_mem), operand text   calls the graph cannot resolve statically
  summary.txt    counts and the limits below

Limits (stated in summary.txt):
  - .pdata rows are unwind ranges, not always whole functions: a row whose start is inside another row's range, or that has a chained
    unwind (UNW_FLAG_CHAININFO), is marked `fragment`. Edges into fragments are kept with callee_known = fragment.
  - Indirect calls (vtables, function-pointer tables, task callbacks) are listed, not resolved. A later RTTI/vtable pass can add them.
  - Code outside .pdata (stubs without unwind data, protected sections without entries) is not disassembled. No protected start-up code
    is read or emulated by this tool.
  - Tail jumps: a `jmp rel32` whose target is another .pdata start is recorded as type tailjmp.
"""
import bisect, glob, os, struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG, X86_REG_RIP

exe, out = sys.argv[1], sys.argv[2]
seeds_dir = sys.argv[sys.argv.index('--seeds') + 1] if '--seeds' in sys.argv else os.path.join(os.path.dirname(__file__), '../../../db/seeds')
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


def sec_name(va):
    r = va - B
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]):
            return s[0].rstrip(b'\0').decode(errors='replace')
    return '?'


exc_rva, exc_size = struct.unpack_from('<II', d, pe + 24 + 0x70 + 8 * 3)
o = off(B + exc_rva)
rows = []
for i in range(exc_size // 12):
    b, e, u = struct.unpack_from('<III', d, o + 12 * i)
    if b == 0:
        continue
    chained = False
    uo = off(B + (u & ~1))
    if uo is not None and not (u & 1):
        chained = bool((d[uo] >> 3) & 0x4)  # UNW_FLAG_CHAININFO
    rows.append((B + b, B + e, chained))
rows.sort()
starts = [r[0] for r in rows]
kind = {}
max_end = 0
for va, end, chained in rows:
    kind[va] = 'fragment' if (chained or va < max_end) else 'pdata'
    max_end = max(max_end, end)

names = {}
for p in sorted(glob.glob(os.path.join(seeds_dir, '*.tsv'))):
    for line in open(p, encoding='utf-8', errors='replace'):
        c = line.rstrip('\n').split('\t')
        if len(c) >= 3 and c[0].startswith('0x'):
            try:
                names.setdefault(int(c[0], 16), (c[1], c[2], os.path.basename(p)))
            except ValueError:
                pass

md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
os.makedirs(out, exist_ok=True)
fe = open(os.path.join(out, 'edges.tsv'), 'w')
fi = open(os.path.join(out, 'indirect.tsv'), 'w')
fe.write('caller_va\tcallee_va\tsite_va\ttype\tcallee_known\n')
fi.write('caller_va\tsite_va\tform\toperand\n')
n_edges = n_ind = n_unknown = 0
for va, end, _ in rows:
    co = off(va)
    if co is None:
        continue
    for ins in md.disasm(d[co:co + (end - va)], va):
        m = ins.mnemonic
        if m != 'call' and m != 'jmp':
            continue
        op = ins.operands[0] if ins.operands else None
        if op is None:
            continue
        if op.type == X86_OP_IMM:
            t = op.imm
            if m == 'jmp' and va <= t < end:
                continue  # jump inside the function
            k = bisect.bisect_right(starts, t) - 1
            known = kind.get(t, 'no')
            if m == 'jmp' and known == 'no':
                continue  # a jump into the middle of something: not a tail call
            fe.write('%#x\t%#x\t%#x\t%s\t%s\n' % (va, t, ins.address, 'call' if m == 'call' else 'tailjmp', known))
            n_edges += 1
            n_unknown += known == 'no'
        elif m == 'call':
            form = 'reg' if op.type == X86_OP_REG else ('rip_mem' if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP else 'mem')
            fi.write('%#x\t%#x\t%s\t%s\n' % (va, ins.address, form, ins.op_str))
            n_ind += 1
fe.close()
fi.close()
with open(os.path.join(out, 'functions.tsv'), 'w') as ff:
    ff.write('va\tend\tsize\tkind\tsection\tname\tconfidence\tseed_file\n')
    for va, end, _ in rows:
        n = names.get(va, ('', '', ''))
        ff.write('%#x\t%#x\t%d\t%s\t%s\t%s\t%s\t%s\n' % (va, end, end - va, kind[va], sec_name(va), n[0], n[1], n[2]))
named = sum(1 for va, _, _ in rows if va in names)
with open(os.path.join(out, 'summary.txt'), 'w') as fs:
    fs.write('pdata rows %d (fragments %d), named from seeds %d\n' % (len(rows), sum(1 for v in kind.values() if v == 'fragment'), named))
    fs.write('direct edges %d (callee not a pdata start: %d), indirect calls %d\n' % (n_edges, n_unknown, n_ind))
    fs.write(__doc__.split('Limits (stated in summary.txt):')[1])
print(open(os.path.join(out, 'summary.txt')).read().splitlines()[0:2])
