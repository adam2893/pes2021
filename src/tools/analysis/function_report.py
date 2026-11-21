#!/usr/bin/env python3
"""One report per function: bounds, seed name and notes, port status, callers and callees with names, indirect calls, RIP-relative data
and strings, struct fields it touches (large displacements matched against db/seeds/structs), FINDINGS lines and saved decompiles.
Joins existing outputs only (callgraph.py's graph, db/seeds, FINDINGS.md, ghidra_batch JSON/C under private-reference); no Ghidra run.

usage: function_report.py <exe> <va> [--graph private-reference/callgraph] [--max-lines N]
Read-only. Output goes to stdout (derived from the exe: keep saved copies under private-reference/)."""
import bisect, csv, glob, os, re, struct, sys
from collections import defaultdict
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_MEM, X86_REG_RIP

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../..'))
exe, va = sys.argv[1], int(sys.argv[2], 16)
graph = sys.argv[sys.argv.index('--graph') + 1] if '--graph' in sys.argv else os.path.join(ROOT, 'private-reference/callgraph')
maxl = int(sys.argv[sys.argv.index('--max-lines') + 1]) if '--max-lines' in sys.argv else 25
d = open(exe, 'rb').read()
pe = struct.unpack_from('<I', d, 0x3C)[0]
ns, oh = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
B = struct.unpack_from('<Q', d, pe + 24 + 24)[0]
secs = [struct.unpack_from('<8sIIIIIIHHI', d, pe + 24 + oh + 40 * i) for i in range(ns)]


def off(a):
    r = a - B
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]) and r - s[2] < s[3]:
            return s[4] + r - s[2]


def sec(a):
    r = a - B
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]):
            return s[0].rstrip(b'\0').decode(errors='replace')
    return '-'


# seeds: functions/data (va -> row), structs (offset -> rows)
seed, structs = {}, defaultdict(list)
for p in glob.glob(os.path.join(ROOT, 'db/seeds/**/*.tsv'), recursive=True):
    kind = os.path.basename(os.path.dirname(p))
    for line in open(p, encoding='utf-8', errors='replace'):
        c = line.rstrip('\n').split('\t')
        if kind == 'structs' and len(c) >= 6 and c[1].startswith('0x'):
            structs[int(c[1], 16)].append('%s.%s (%s, %s)' % (c[0], c[3], c[4], c[5]))
        elif c and c[0].startswith('0x'):
            try:
                seed.setdefault(int(c[0], 16), (kind, os.path.relpath(p, ROOT), c))
            except ValueError:
                pass
name = lambda a: (seed[a][2][1] if seed.get(a) and seed[a][0] not in ('ports', 'skip', 'data') else
                  (seed[a][2][2] if seed.get(a) and seed[a][0] == 'data' else ''))

# bounds: graph functions.tsv, else .pdata, else up to ret
bounds = None
fn_rows = {}
if os.path.exists(graph + '/functions.tsv'):
    for r in csv.DictReader(open(graph + '/functions.tsv'), delimiter='\t'):
        fn_rows[int(r['va'], 16)] = r
    starts = sorted(fn_rows)
    i = bisect.bisect_right(starts, va) - 1
    if i >= 0 and va < int(fn_rows[starts[i]]['end'], 16):
        bounds = (starts[i], int(fn_rows[starts[i]]['end'], 16), fn_rows[starts[i]]['kind'])
md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
if bounds is None:
    end = va
    for ins in md.disasm(d[off(va):off(va) + 0x4000], va):
        end = ins.address + ins.size
        if ins.mnemonic == 'ret':
            break
    bounds = (va, end, 'no pdata (to first ret)')
f0, f1, fk = bounds
print('# %#x %s' % (f0, name(f0) or '(unnamed)'))
print('bounds %#x-%#x (%d bytes, %s, section %s)%s' % (f0, f1, f1 - f0, fk, sec(f0), '' if f0 == va else '; asked %#x' % va))
for a in sorted({f0, va}):
    if a in seed:
        print('seed (%s): %s' % (seed[a][1], ' | '.join(seed[a][2][1:])[:600]))
for p in glob.glob(os.path.join(ROOT, 'db/seeds/ports/*.tsv')):
    for line in open(p):
        if line.lower().startswith('%#x\t' % f0):
            print('port:', line.strip()[:400])

# graph edges
callers, callees, ind = defaultdict(set), defaultdict(set), []
if os.path.exists(graph + '/edges.tsv'):
    for r in csv.DictReader(open(graph + '/edges.tsv'), delimiter='\t'):
        a, b = int(r['caller_va'], 16), int(r['callee_va'], 16)
        if b == f0: callers[a].add(r['type'])
        if a == f0: callees[b].add(r['type'])
    for r in csv.DictReader(open(graph + '/indirect.tsv'), delimiter='\t'):
        if int(r['caller_va'], 16) == f0: ind.append(r['operand'])
else:
    print('(no call graph at %s: run callgraph.py)' % graph)
print('\n## callers (%d)' % len(callers))
for a in sorted(callers)[:maxl]: print('  %#x %s %s' % (a, name(a), ','.join(sorted(callers[a]))))
print('\n## callees (%d), indirect calls %d' % (len(callees), len(ind)))
for a in sorted(callees)[:maxl]: print('  %#x %s %s' % (a, name(a), ','.join(sorted(callees[a]))))
for x in ind[:maxl]: print('  indirect: call %s' % x)

# data, strings, struct offsets, constants
rip, disp, imms = {}, defaultdict(int), set()
for ins in md.disasm(d[off(f0):off(f0) + (f1 - f0)], f0):
    for i, op in enumerate(ins.operands):
        if op.type == X86_OP_MEM:
            if op.mem.base == X86_REG_RIP:
                t = ins.address + ins.size + op.mem.disp
                rip.setdefault(t, set()).add(('w' if i == 0 and len(ins.operands) > 1 and ins.mnemonic.startswith('mov') else 'r') if ins.mnemonic != 'lea' else 'lea')
            elif op.mem.disp >= 0x100:
                disp[op.mem.disp] += 1
        elif op.type == 2 and 0x100 <= op.imm < 0x100000000 and not (B <= op.imm < B + 0x20000000):  # X86_OP_IMM
            imms.add(op.imm)
print('\n## RIP-relative data (%d)' % len(rip))
for t in sorted(rip)[:maxl * 2]:
    o = off(t)
    s = ''
    if o is not None:
        raw = d[o:o + 48]
        z = raw.split(b'\0')[0]
        if len(z) >= 4 and all(32 <= c < 127 for c in z): s = ' "%s"' % z.decode()
    print('  %#x %s %s %s%s' % (t, sec(t), '/'.join(sorted(rip[t])), name(t), s))
print('\n## displacements >= 0x100 (struct fields)')
for k in sorted(disp)[:maxl * 2]:
    print('  +%#x x%d %s' % (k, disp[k], '; '.join(structs.get(k, []))[:300]))
print('\n## immediates (0x100..)', ' '.join('%#x' % x for x in sorted(imms)[:maxl * 2]))

# documentation
pat = re.compile(r'0x0*%x\b' % f0, re.I)
print('\n## FINDINGS.md')
n = 0
for i, line in enumerate(open(os.path.join(ROOT, 'FINDINGS.md'), encoding='utf-8', errors='replace')):
    if pat.search(line):
        print('  %d: %s' % (i + 1, line.strip()[:300]))
        n += 1
        if n >= maxl: break
decs = [p for p in glob.glob(os.path.join(ROOT, 'private-reference/**/dec*/%#x.*' % f0), recursive=True)]
print('\n## saved decompiles:', ' '.join(os.path.relpath(p, ROOT) for p in decs) or 'none (src/tools/ghidra_batch.py)')
