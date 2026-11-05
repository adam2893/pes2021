# usage: pots18.py <exe> <shuffles_psg.txt> <run18.log> -> group pot shuffles (return 0x14155DEEA) into draws, apply the size table, compare to STORED lists
import re, struct, sys
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; ns = struct.unpack_from('<H', d, pe+6)[0]; oh = struct.unpack_from('<H', d, pe+20)[0]
def off(va):
    for i in range(ns):
        s = pe+24+oh+i*40; vs, vaddr, rs, ro = struct.unpack_from('<IIII', d, s+8)
        if vaddr <= va-0x140000000 < vaddr+rs: return ro+va-0x140000000-vaddr
sizes = [4, 6, 8, 10, 12, 14, 16, 18, 20, 24, 32, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48]
tab, va = {}, 0x142988338
for n in sizes:
    tab[n] = list(struct.unpack_from(f'<{n}i', d, off(va))); va += 4*n
assert va == 0x142988c10 + 48*4, hex(va)
calls = []
for s in open(sys.argv[2]):
    t = s.split()
    if t[0] == 'SH': calls.append({'ret': t[2]})
    elif t[0] in ('IN', 'OUT'): calls[-1][t[0]] = [int(w, 16) for w in t[1:]]
log = open(sys.argv[3]).read().splitlines()
vecs = [int(re.search(r'vec=([0-9a-f]+)', s)[1], 16) for s in log if s.startswith('SH ')]
stored = {}
for i, s in enumerate(log):
    m = re.match(r'^STORED reg=(\d+) n=(\d+)', s)
    if m and int(m[2]): stored[int(m[1])] = [int(w, 16) for w in log[i+1].split()]
draws, prev = [], None
for c, v in zip(calls, vecs):
    if c['ret'] != '14155deea': prev = None; continue
    if prev is None or v != prev + 0x18: draws.append([])
    draws[-1].append(c); prev = v
for k, dr in enumerate(draws):
    sorted_in = [t for c in dr for t in c['IN']]
    cat = [t for c in dr for t in c['OUT']]
    n = len(cat); out = [cat[i-1] for i in tab[n]] if n in tab else None
    hit = [r for r, l in stored.items() if l == out]
    sub = [r for r, l in stored.items() if out and set(out) <= set(l)]
    print(f'draw {k}: pots={len(dr)} n={n} table={"yes" if n in tab else "no"} equal-stored={hit} subset-of={sub[:4]}')
    if n in tab: print('   table', tab[n])
# sorted pot input vs the source league lists (order of the members as they appear there)
print('--- sorted input vs stored source order')
for k, dr in enumerate(draws):
    sorted_in = [t for c in dr for t in c['IN']]
    for r, l in stored.items():
        if set(sorted_in) <= set(l) and l != [cat for cat in l if False] and len(l) >= len(sorted_in):
            sub = [t for t in l if t in set(sorted_in)]
            print(k, 'src', r, 'same order' if sub == sorted_in else 'diff', 'lowbits-asc' if sorted_in == sorted(sorted_in, key=lambda h: h & 0x3fff) else '')
