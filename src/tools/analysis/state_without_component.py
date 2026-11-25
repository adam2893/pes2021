#!/usr/bin/env python3
"""Read-only: a world-state TSV (tests/game/audit_core PES_AUDIT_STATE) with one component's rows removed and each stage's "all" hash
recomputed from the remaining components (world_state.h: FNV-1a of their hex hashes in order). Equal to an older TSV means the new
output differs from it only by that component.
usage: state_without_component.py <new.tsv> <component> <old.tsv>"""
import sys

def fnv(s: str) -> int:
    h = 1469598103934665603
    for c in s.encode(): h = ((h ^ c) * 1099511628211) & (2**64 - 1)
    return h

new, comp, old = sys.argv[1], sys.argv[2], sys.argv[3]
out, stage = [], []
def flush():
    comps = [r for r in stage if r[1] not in ('all', 'rng', comp)]
    for r in stage:
        if r[1] == comp: continue
        out.append('\t'.join([r[0], 'all', '%016x' % fnv(''.join(c[2] for c in comps))] + r[3:] if r[1] == 'all' else r))
for line in open(new).read().split('\n'):
    if not line: continue
    r = line.split('\t')
    if stage and stage[0][0] != r[0]: flush(); stage = []
    stage.append(r)
if stage: flush()
ref = [l for l in open(old).read().split('\n') if l]
print('rows %d / %d, identical: %s' % (len(out), len(ref), out == ref))
sys.exit(0 if out == ref else 1)
