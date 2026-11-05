# usage: match18.py <run18.log> -> for each shuffle (entry/return lists), which STORED regulation lists contain it in order or as a set
import re, sys
L = open(sys.argv[1]).read().splitlines()
sh, stored, cur, i = [], {}, None, 0
def words(j):
    out = []
    while j < len(L) and re.match(r'^[0-9a-f]{8}`?[0-9a-f]*  ', L[j]):
        out += [int(w, 16) for w in L[j].split()[1:]]; j += 1
    return out, j
while i < len(L):
    s = L[i]
    m = re.match(r'^SH (\d+) .*n=(\d+) ret=([0-9a-f]+)', s)
    if m:
        cur = {'k': int(m[1]), 'n': int(m[2]), 'ret': m[3][-8:]}; j = i + 1
        while j < len(L) and not re.match(r'^[0-9a-f]{8}`', L[j]): j += 1
        cur['in'], i = words(j); sh.append(cur); continue
    m = re.match(r'^SHRET (\d+) n=(\d+)', s)
    if m:
        j = i + 1
        while j < len(L) and not re.match(r'^[0-9a-f]{8}`', L[j]) and not L[j].startswith('SH'): j += 1
        sh[-1]['out'], i = words(j); continue
    m = re.match(r'^STORED reg=(\d+) n=(\d+)', s)
    if m:
        stored[int(m[1])] = [int(w, 16) for w in L[i+1].split()] if int(m[2]) else []; i += 2; continue
    i += 1
for c in sh:
    out = c.get('out', [])
    hits = []
    for r, lst in stored.items():
        if out and set(out) <= set(lst):
            pos = [lst.index(t) for t in out]
            hits.append(f"{r}{'=' if out == lst else ('~ordered' if pos == sorted(pos) else '~set')}")
    print(c['k'], c['ret'], c['n'], 'in', ' '.join(f'{t:08x}' for t in c['in'][:6]), '| out', ' '.join(f'{t:08x}' for t in out[:6]), '|', ' '.join(hits[:6]))
