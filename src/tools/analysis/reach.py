#!/usr/bin/env python3
"""Read-only: the functions reachable from a root by direct calls (.pdata bounds, linear disassembly), with every RIP-relative data
reference (section, read/write), indirect call and import call they make. Used to plan an emulation run: what memory beyond the
arguments the code touches. usage: reach.py <exe> <root_va> [--depth N] [--stop va,va]"""
import bisect, struct, sys
from collections import defaultdict
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_REG_RIP

exe, root = sys.argv[1], int(sys.argv[2], 16)
depth = int(sys.argv[sys.argv.index('--depth') + 1]) if '--depth' in sys.argv else 6
stop = {int(x, 16) for x in sys.argv[sys.argv.index('--stop') + 1].split(',')} if '--stop' in sys.argv else set()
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


def sec(va):
    r = va - B
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]):
            return s[0].rstrip(b'\0').decode(errors='replace') + ('(bss)' if r - s[2] >= s[3] else '')
    return 'unmapped'


er, es = struct.unpack_from('<II', d, pe + 24 + 0x70 + 24)
o = off(B + er)
funcs = sorted((B + struct.unpack_from('<I', d, o + 12 * i)[0], B + struct.unpack_from('<I', d, o + 12 * i + 4)[0]) for i in range(es // 12))
starts = [f[0] for f in funcs]
ends = dict(funcs)
md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
seen, order = {}, []
data = defaultdict(set)
ind = defaultdict(list)
todo = [(root, 0)]
def leaf_end(va):  # a leaf without unwind data: up to the first ret (or an unconditional jmp out), at most 4 KB
    co = off(va)
    if co is None:
        return None
    for ins in md.disasm(d[co:co + 4096], va):
        if ins.mnemonic == 'ret' or (ins.mnemonic == 'jmp' and ins.operands and ins.operands[0].type == X86_OP_IMM
                                     and not va <= ins.operands[0].imm < ins.address):
            return ins.address + ins.size
    return None


leaves = set()
while todo:
    va, lv = todo.pop()
    if va in seen:
        continue
    if va not in ends:
        e = leaf_end(va)
        if e is None:
            seen[va] = 'not a pdata start'
            continue
        ends[va] = e
        leaves.add(va)
    seen[va] = lv
    order.append(va)
    co = off(va)
    if co is None:
        continue
    for ins in md.disasm(d[co:co + ends[va] - va], va):
        for i, op in enumerate(ins.operands):
            if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP:
                t = ins.address + ins.size + op.mem.disp
                rw = 'w' if i == 0 and ins.mnemonic.startswith(('mov', 'add', 'sub', 'or', 'and', 'xor', 'inc', 'dec', 'lock')) and len(ins.operands) > 1 else 'r'
                if ins.mnemonic == 'call':
                    ind[va].append('call [%#x] %s' % (t, sec(t)))
                elif ins.mnemonic != 'lea':
                    data[va].add((t, sec(t), rw))
                else:
                    data[va].add((t, sec(t), 'lea'))
        if ins.mnemonic == 'call' and ins.operands:
            op = ins.operands[0]
            if op.type == X86_OP_IMM:
                if lv < depth and op.imm not in stop:
                    todo.append((op.imm, lv + 1))
            elif not (op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP):
                ind[va].append('call %s' % ins.op_str)
for va in order:
    print('%s%#x size %d' % ('  ' * seen[va], va, ends[va] - va))
    for t, s, rw in sorted(data[va]):
        print('%s    data %#x %s %s' % ('  ' * seen[va], t, s, rw))
    for x in ind[va]:
        print('%s    %s' % ('  ' * seen[va], x))
bad = [hex(v) for v, l in seen.items() if l == 'not a pdata start']
print('functions', len(order), 'targets without pdata', bad)
