# usage: xferrate42.py <PES2021.exe> <run42.log> <probe42 dir/> [fixture.tsv]
# With a fourth argument, also writes one row per deal (derived numbers only) as the fixture for the transfer model test.
# Probe 42 CPU deals measured by ratings instead of market value: player rating at the registered position
# (rating_core, lineup36.py) and team rating (Team_GetRatingValue type 6, matchday36.py), from the dump before the deal.
import collections, glob, os, re, statistics as st, struct, sys
EXEP, LOG, DIR = sys.argv[1:4]; OUT = sys.argv[4] if len(sys.argv) > 4 else None
here = os.path.dirname(os.path.abspath(__file__))
sys.argv = [sys.argv[0], EXEP, LOG]  # lineup36 reads the exe from argv[1]; its import of lineup35 opens argv[2] (any file)
sys.path.insert(0, here)
exec(open(here + '/lineup36.py').read().split('\ndef run():')[0])
src = open(here + '/matchday36.py').read()
exec(src[src.index('class Team:'):src.index('\ndef squad(')])
L = open(LOG, errors='replace').read().splitlines()
dumps = {}
for f in glob.glob(DIR + 'edit42_*.bin'):
    with open(f, 'rb') as h: h.seek(0x1642A1C); d = struct.unpack('<I', h.read(4))[0] & 0xFFFF
    if d >= 177: dumps[d] = f
deals, day, mid = [], None, None
for i, l in enumerate(L):
    if l.startswith('DAY '): day = int(re.search(r'day=(\d+)', l).group(1))
    elif l.startswith('MSG '): mid = l.split()[1]
    elif l.startswith('ADD ') and mid == '10c0007':
        q = [int(x.replace('`', ''), 16) for x in L[i + 1].split()[1:] + L[i + 2].split()[1:]]
        deals.append((day, q[0] >> 32, (q[1] >> 32) & 0x3FFF, q[2] & 0x3FFF))
by = collections.defaultdict(list)
for d, rec, to, frm in deals: by[d].append((rec, to, frm))
rows = []
for d in sorted(by):
    pre = max((k for k in dumps if k <= d), default=None); post = min((k for k in dumps if k > d), default=None)
    if pre is None or post is None: continue
    E = open(dumps[pre], 'rb').read(); F = open(dumps[post], 'rb').read()
    tr = {}
    def trate(t):
        if t not in tr:
            T = Team(E, struct.unpack_from('<I', E, 0xADF4BC + t * 0x690)[0]); tr[t] = (T.rating(), sorted((rating_core(p, code_of(p.reg())) for p in T.players), reverse=True))
        return tr[t]
    for rec, to, frm in by[d]:
        pl = P(F if d == 180 and frm >= 659 else E, rec * 0x17C)   # switch-day regens: the new player is in the after dump
        r = rating_core(pl, code_of(pl.reg()))
        bt, bvals = trate(to)
        st_ = trate(frm)[0] if frm < 659 else None
        loan = struct.unpack_from('<H', F, rec * 0x17C + 0x16C)[0] != 0xFFFF
        ly, lm = struct.unpack_from('<H', F, rec * 0x17C + 0x16C)[0], F[rec * 0x17C + 0x16E]
        cy = struct.unpack_from('<H', F, rec * 0x17C + 0x138)[0]
        flags = E[rec * 0x17C + 0x14A] & 6
        rows.append(dict(sw=d == 180, free=frm >= 659, loan=loan, r=r, bt=bt, stt=st_, rank=sum(1 for v in bvals if v > r), age=E[rec * 0x17C + 28] & 0x3F, day=d, flags=flags, cy=cy, lend=(ly * 100 + lm) if loan else 0))
def summ(name, rs):
    if not rs: return
    med = lambda k: st.median(x[k] for x in rs)
    print('== %s: %d | player rating med %s (p10 %s, p90 %s) | buyer team rating med %s | player - buyer rating med %s | rank in buying squad med %s' % (
        name, len(rs), med('r'), sorted(x['r'] for x in rs)[len(rs) // 10], sorted(x['r'] for x in rs)[len(rs) * 9 // 10], med('bt'),
        st.median(x['r'] - x['bt'] for x in rs), med('rank')))
    cs = [x for x in rs if x['stt'] is not None]
    if cs:
        up = sum(1 for x in cs if x['bt'] > x['stt']); eq = sum(1 for x in cs if x['bt'] == x['stt'])
        print('   buyer team rating > seller: %d, equal %d, lower %d of %d | seller rating med %s | buyer - seller med %s' % (
            up, eq, len(cs) - up - eq, len(cs), st.median(x['stt'] for x in cs), st.median(x['bt'] - x['stt'] for x in cs)))
for sw in (True, False):
    for fr in (True, False):
        for ln in (False, True):
            summ('%s %s %s' % ('switch' if sw else 'preseason', 'free' if fr else 'club', 'loan' if ln else 'permanent'),
                 [x for x in rows if x['sw'] == sw and x['free'] == fr and x['loan'] == ln])

print('player rating - buyer team rating, deciles (preseason club permanent / loan / free):')
for k in ((False, False), (True, False), (False, True)):
    v = sorted(x['r'] - x['bt'] for x in rows if not x['sw'] and x['loan'] == k[0] and x['free'] == k[1])
    print('  ', 'loan' if k[0] else 'free' if k[1] else 'permanent', [v[len(v) * q // 10] for q in range(1, 10)])
v = sorted(x['bt'] - x['stt'] for x in rows if not x['sw'] and not x['free'] and not x['loan'])
print('buyer - seller team rating deciles, permanent:', [v[len(v) * q // 10] for q in range(1, 10)])
v = sorted(x['bt'] - x['stt'] for x in rows if not x['sw'] and x['loan'])
print('buyer - seller team rating deciles, loans:', [v[len(v) * q // 10] for q in range(1, 10)])

if OUT:
    with open(OUT, 'w') as o:
        o.write('# probe 42 CPU deals (message 0x10C0007), one per row, from xferrate42.py. kind: regen = switch-day placement of a\n'
                '# retiree\'s regen, free = signing with no source club, perm = club-to-club permanent, loan. rating = player registered-\n'
                '# position rating, buyer/seller = Team_GetRatingValue type 6 (- = none), rank = player rank in the buying squad,\n'
                '# listed = player +0x14A & 6 before (2 transfer-listed, 4 loan-listed), contract = end year after, loan_end = yyyymm or 0.\n'
                '# day\tkind\trating\tage\tbuyer\tseller\trank\tlisted\tcontract\tloan_end\n')
        for x in rows:
            kind = 'loan' if x['loan'] else ('regen' if x['sw'] else 'free') if x['free'] else 'perm'
            o.write('\t'.join(str(v) for v in (x['day'], kind, x['r'], x['age'], x['bt'], '-' if x['stt'] is None else x['stt'], x['rank'], x['flags'], x['cy'], x['lend'])) + '\n')
    print('wrote', len(rows), 'rows to', OUT)
