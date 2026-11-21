#!/usr/bin/env python3
"""Query the graph callgraph.py wrote. usage: callgraph_query.py <graph_dir> <va|seed name> [--depth N] [--up|--down]
Prints callers (--up) and/or callees (--down, default both) to depth N (default 1) with seed names; indirect calls of the function too."""
import csv, sys
from collections import defaultdict

g = sys.argv[1]
key = sys.argv[2]
depth = int(sys.argv[sys.argv.index('--depth') + 1]) if '--depth' in sys.argv else 1
up = '--down' not in sys.argv
down = '--up' not in sys.argv
fn = {}
byname = {}
for r in csv.DictReader(open(g + '/functions.tsv'), delimiter='\t'):
    va = int(r['va'], 16)
    fn[va] = r
    if r['name']:
        byname[r['name']] = va
va = byname.get(key) if not key.startswith('0x') else int(key, 16)
if va is None:
    sys.exit('unknown: ' + key)
callees, callers = defaultdict(set), defaultdict(set)
for r in csv.DictReader(open(g + '/edges.tsv'), delimiter='\t'):
    a, b = int(r['caller_va'], 16), int(r['callee_va'], 16)
    callees[a].add(b)
    callers[b].add(a)
ind = defaultdict(list)
for r in csv.DictReader(open(g + '/indirect.tsv'), delimiter='\t'):
    ind[int(r['caller_va'], 16)].append(r['operand'])


def label(v):
    r = fn.get(v)
    if r is None:
        return '%#x (not a pdata start)' % v
    return '%#x %s%s' % (v, r['name'] or '-', ' [%s]' % r['confidence'] if r['confidence'] else '') + (' (fragment)' if r['kind'] == 'fragment' else '')


def walk(v, edges, n, pad, seen):
    if n == 0:
        return
    for w in sorted(edges[v]):
        print(pad + label(w))
        if w not in seen:
            seen.add(w)
            walk(w, edges, n - 1, pad + '  ', seen)


print(label(va), '| indirect calls:', len(ind[va]))
if up:
    print('callers:')
    walk(va, callers, depth, '  ', {va})
if down:
    print('callees:')
    walk(va, callees, depth, '  ', {va})
