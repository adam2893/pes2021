#!/usr/bin/env python3
"""Module assignment hypotheses for the reader catalogue of json_schema.py (separate step, separate evidence).

usage: json_schema_assign.py <readers.tsv> <constant_dir> <editor_mappings_dir|-> <out.tsv>
  constant_dir: the unwrapped constant_*.raw files (private-reference/gameplay/constant)

For every shipped section (name, length) and every reader, three independent signals:
  size    the reader's payload span (highest struct offset + width - 8, the runtime header the payload omits) rounded up to 16
          equals the section length;
  types   every field's bytes at (offset - 8) pass a check by type: bool bytes are 0 or 1, floats finite with 0 or 1e-6 < |x| < 1e7,
          32-bit integers within +-100000 (fraction of fields that pass);
  names   Jaccard overlap of the reader's leaf names with the GPL editor's field map of that module (PES 2018 layout), when one exists.
A pair is listed when size matches. The verdict: `strong` = size + all types + names >= 0.9; `size+types unique` = the only reader with
size and all types for that section and no contradicting name evidence; `ambiguous` = several readers pass size and types; `no reader`.
No value is decoded here.
"""
import csv, glob, math, os, struct, sys
from collections import defaultdict

readers, cdir, emap, out = sys.argv[1:5]
by = defaultdict(list)
for r in csv.DictReader(open(readers), delimiter='\t'):
    if r['kind'] == 'field' and r['destination'].startswith('arg0+'):
        by[r['function']].append(r)
span = {f: max(int(x['destination'].split('+')[1], 16) + int(x['store_width']) for x in v) - 8 for f, v in by.items()}
leaves = {f: {x['json_path'].split('.')[-1] for x in v} for f, v in by.items()}


def sections(path):
    u = open(path, 'rb').read()
    n = struct.unpack_from('<i', u, 0)[0]
    E = [struct.unpack_from('<iii', u, 12 * i) for i in range(n + 1)]
    return [(u[E[i][1]:E[i][1] + 64].split(b'\0')[0].decode(), u[E[i - 1][2]:E[i - 1][2] + E[i][0]]) for i in range(1, n + 1)]


def type_pass(f, b):
    ok = 0
    for x in by[f]:
        o, w = int(x['destination'].split('+')[1], 16) - 8, int(x['store_width'])
        if o < 0 or o + w > len(b):
            continue
        if x['store_instruction'] == 'movss':
            v = struct.unpack_from('<f', b, o)[0]
            ok += math.isfinite(v) and (v == 0 or 1e-6 < abs(v) < 1e7)
        elif w == 1:
            ok += b[o] in (0, 1)
        else:
            ok += -100000 < struct.unpack_from('<i', b, o)[0] < 100000
    return ok / len(by[f])


maps = {}
if emap != '-':
    for p in glob.glob(os.path.join(emap, '*', '*.txt')):
        maps[os.path.basename(p)[:-4]] = {l.split()[1] for l in open(p) if len(l.split()) >= 2}
rows = []
for path in sorted(glob.glob(os.path.join(cdir, 'constant_*.raw'))):
    file = os.path.basename(path)[:-4]
    for name, b in sections(path):
        mod = name[:-2]
        cands = []
        for f in by:
            if (span[f] + 15) // 16 * 16 != len(b):
                continue
            tp = type_pass(f, b)
            j = None
            if mod in maps:
                ed = maps[mod]
                j = len(ed & leaves[f]) / max(1, len(ed | leaves[f]))
            cands.append((f, tp, j))
        full = [c for c in cands if c[1] == 1.0]
        for f, tp, j in cands:
            if tp == 1.0 and j is not None and j >= 0.9:
                v = 'strong'
            elif tp == 1.0 and len(full) == 1 and (j is None or j >= 0.9):
                v = 'size+types unique'
            elif tp == 1.0:
                v = 'ambiguous (%d readers pass)' % len(full)
            else:
                v = 'fails types'
            rows.append((file, name, str(len(b)), f, str(len(by[f])), '%.2f' % tp, '' if j is None else '%.2f' % j, v))
        if not cands:
            rows.append((file, name, str(len(b)), '', '', '', '', 'no reader with this size'))
with open(out, 'w') as fo:
    fo.write('file\tsection\tlength\treader\tfields\ttype_pass\tname_jaccard\tverdict\n')
    for r in rows:
        fo.write('\t'.join(r) + '\n')
from collections import Counter
sec_best = {}
for r in rows:
    k = (r[0], r[1])
    rank = ['strong', 'size+types unique'].index(r[7]) if r[7] in ('strong', 'size+types unique') else 2 if r[7].startswith('ambiguous') else 3
    sec_best[k] = min(sec_best.get(k, 9), rank)
print('sections', len(sec_best), Counter(['strong', 'size+types unique', 'ambiguous', 'none/fails'][v] for v in sec_best.values()))
