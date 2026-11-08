# usage: contract42.py <PES2021.exe> <any log file> <probe42 dir/>
# Contract renewals at the season switch (probe 42 dump of 29 June -> 1 July): for every club player whose contract
# ends in 2021-08 (+0x138 year, +0x13A month), whether he stays and by how many years the contract grows, against age,
# player rating at his registered position (rating_core) and his team's rating (Team_GetRatingValue type 6).
import collections, os, struct, sys
EXEP, LOG, DIR = sys.argv[1:4]
here = os.path.dirname(os.path.abspath(__file__))
sys.argv = [sys.argv[0], EXEP, LOG]
sys.path.insert(0, here)
exec(open(here + '/lineup36.py').read().split('\ndef run():')[0])
src = open(here + '/matchday36.py').read()
exec(src[src.index('class Team:'):src.index('\ndef squad(')])
A = open(DIR + 'edit42_6.bin', 'rb').read(); B = open(DIR + 'edit42_8.bin', 'rb').read()
u = lambda e, o: struct.unpack_from('<I', e, o)[0]
def clubs(e):
    m = {}
    for t in range(u(e, 0xD0BCEC)):
        o = 0xADF4BC + t * 0x690
        if u(e, o + 0x420) & 0x1C000000: continue
        n = struct.unpack_from('<H', e, o + 0x426)[0] & 0x7F
        for k in range(n): m[struct.unpack_from('<Q', e, o + 0x14C + 8 * k)[0] & 0xFFFF] = t
    return m
cA, cB = clubs(A), clubs(B)
trate = {}
rows = []
for p, t in cA.items():
    o = p * 0x17C
    if (struct.unpack_from('<H', A, o + 0x138)[0], A[o + 0x13A]) != (2021, 8): continue
    if A[0xADF4BC + t * 0x690 + 0x41D] != 0xFF: continue   # CPU clubs only
    if t not in trate:
        T = Team(A, u(A, 0xADF4BC + t * 0x690)); trate[t] = (T.rating(), sorted((rating_core(q, code_of(q.reg())) for q in T.players), reverse=True))
    pl = P(A, o); r = rating_core(pl, code_of(pl.reg()))
    bt, vals = trate[t]
    yb = struct.unpack_from('<H', B, o + 0x138)[0]
    stay = cB.get(p) == t
    rows.append(dict(age=A[o + 28] & 63, r=r, d=r - bt, rank=sum(1 for v in vals if v > r), ext=(yb - 2021) if stay else None, moved=p in cB and not stay))
print(len(rows), 'CPU-club players with contracts ending 2021-08')
def rate(sel, key):
    g = collections.defaultdict(lambda: [0, 0])
    for x in sel: g[key(x)][0] += x['ext'] is not None and x['ext'] > 0; g[key(x)][1] += 1
    return {k: '%d/%d' % tuple(v) for k, v in sorted(g.items())}
print('renewed by age band:', rate(rows, lambda x: min(x['age'] // 3 * 3, 36)))
print('renewed by rating minus team rating:', rate(rows, lambda x: max(-15, min(5, x['d'] // 5 * 5))))
print('renewed by squad rank:', rate(rows, lambda x: min(x['rank'] // 5 * 5, 30)))
ext = collections.defaultdict(collections.Counter)
for x in rows:
    if x['ext']: ext[min(x['age'] // 3 * 3, 36)][x['ext']] += 1
print('extension years by age band:', {k: dict(v) for k, v in sorted(ext.items())})
print('renewed by squad rank x age (<27, >=27):')
tab = collections.defaultdict(lambda: [0, 0])
for x in rows:
    k = (min(x['rank'] // 10 * 10, 30), x['age'] >= 27)
    tab[k][0] += bool(x['ext']); tab[k][1] += 1
for k in sorted(tab): print('  rank %2d+ %s: %d/%d' % (k[0], 'old ' if k[1] else 'young', *tab[k]))
