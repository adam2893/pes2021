# usage: xferstats42.py <run42.log> <probe42 dir/>
# Probe 42 CPU deals (message 0x10C0007): per-deal facts from the move record and the dumps before and after the deal
# day, summarised for an approximate transfer model. Value = player +0x174, salary +0x15C, contract end year +0x138,
# loan end +0x16C, age = dword +28 & 0x3F; team value = sum of roster values; squad = team +0x426 & 0x7F.
import collections, glob, re, statistics as st, struct, sys
L = open(sys.argv[1], errors='replace').read().splitlines()
dumps = {}
for f in glob.glob(sys.argv[2] + 'edit42_*.bin'):
    with open(f, 'rb') as h: h.seek(0x1642A1C); d = struct.unpack('<I', h.read(4))[0] & 0xFFFF
    if d >= 177: dumps[d] = f
deals, day, mid = [], None, None
for i, l in enumerate(L):
    if l.startswith('DAY '): day = int(re.search(r'day=(\d+)', l).group(1))
    elif l.startswith('MSG '): mid = l.split()[1]
    elif l.startswith('ADD ') and mid == '10c0007':
        q = [int(x.replace('`', ''), 16) for x in L[i + 1].split()[1:] + L[i + 2].split()[1:]]
        deals.append((day, q[0] >> 32, q[1] & 0xFFFFFFFF, (q[1] >> 32) & 0x3FFF, q[2] & 0x3FFF))
cache = {}
def dump(d):
    if d not in cache:
        cache.clear(); cache[d] = open(dumps[d], 'rb').read()
    return cache[d]
u16 = lambda E, o: struct.unpack_from('<H', E, o)[0]; u32 = lambda E, o: struct.unpack_from('<I', E, o)[0]
def player(E, r):
    p = r * 0x17C
    return dict(f14a=E[p + 0x14A], age=u32(E, p + 28) & 0x3F, val=u32(E, p + 0x174), sal=u32(E, p + 0x15C), cy=u16(E, p + 0x138), ly=u16(E, p + 0x16C), lm=E[p + 0x16E])
def team(E, t):
    if t >= 659: return dict(n=0, value=0, vals=[])          # 0x3FFF = no club (free agent)
    o = 0xADF4BC + t * 0x690; n = E[o + 0x426] & 0x7F
    vals = sorted((u32(E, (struct.unpack_from('<Q', E, o + 0x14C + 8 * k)[0] & 0xFFFF) * 0x17C + 0x174) for k in range(n)), reverse=True)
    return dict(n=n, value=sum(vals), vals=vals)
rows = []
by_day = collections.defaultdict(list)
for d, rec, pid, to, frm in deals: by_day[d].append((rec, pid, to, frm))
for d in sorted(by_day):
    pre = max((k for k in dumps if k <= d), default=None); post = min((k for k in dumps if k > d), default=None)
    if pre is None or post is None: continue
    E = dump(pre); before = {(rec, to, frm): (player(E, rec), team(E, to), team(E, frm)) for rec, pid, to, frm in by_day[d]}
    F = dump(post)
    for rec, pid, to, frm in by_day[d]:
        pb, tb, fb = before[(rec, to, frm)]; pa = player(F, rec)
        rank = sum(1 for v in tb['vals'] if v > pb['val'])          # player's value rank inside the buying squad
        rows.append(dict(f14a=pb['f14a'], day=d, loan=pa['ly'] != 0xFFFF, age=pb['age'], age1=pa['age'], val1=pa['val'], val=pb['val'], sal0=pb['sal'], sal1=pa['sal'],
                         clen=pa['cy'] - 2021, lend=(pa['ly'], pa['lm']), buyer=tb['value'], seller=fb['value'],
                         bn=tb['n'], sn=fb['n'], rank=rank, to=to, frm=frm, free=frm >= 659, switch=d == 180))
print('deals with before/after dumps:', len(rows))
def summ(name, rs):
    if not rs: return
    q = lambda k: '%s med %s p10 %s p90 %s' % (k, st.median(r[k] for r in rs), sorted(r[k] for r in rs)[len(rs) // 10], sorted(r[k] for r in rs)[len(rs) * 9 // 10])
    up = sum(1 for r in rs if r['buyer'] > r['seller'])
    print('== %s: %d' % (name, len(rs)))
    print('  ', q('age'), '|', q('val'), '|', q('rank'))
    print('   salary before/after median', st.median(r['sal0'] for r in rs), st.median(r['sal1'] for r in rs), '| contract years', collections.Counter(r['clen'] for r in rs).most_common(6))
    print('   buyer squad value > seller squad value: %d of %d' % (up, len(rs)), '| buyer squad size med', st.median(r['bn'] for r in rs), 'seller', st.median(r['sn'] for r in rs))
    print('   value buckets', collections.Counter(min(r['val'] // 1000 * 1000, 20000) for r in rs).most_common(8))
for sw in (True, False):
    for fr in (True, False):
        for ln in (False, True):
            rs = [r for r in rows if r['switch'] == sw and r['loan'] == ln and r['free'] == fr]
            summ('%s %s %s' % ('switch day' if sw else 'preseason', 'free agent' if fr else 'club-to-club', 'loans' if ln else 'permanent'), rs)
            if rs: print('   age after the deal', collections.Counter(r['age1'] for r in rs).most_common(5), '| value after med', st.median(r['val1'] for r in rs))
print('free-agent signings (no source club):', sum(r['free'] for r in rows), 'of', len(rows), '| loans among them', sum(r['free'] and r['loan'] for r in rows))
print('loan end dates', collections.Counter(r['lend'] for r in rows if r['loan']).most_common(4))
tc = collections.Counter(r['to'] for r in rows); fc = collections.Counter(r['frm'] for r in rows if not r['free'])
print('clubs buying', len(tc), 'selling', len(fc), '| most deals as buyer', tc.most_common(3), 'as seller', fc.most_common(3))
print('net squad change per club (buy - sell) distribution', collections.Counter(tc[t] - fc[t] for t in set(tc) | set(fc)).most_common(8))

# +0x14A bit 1 = transfer-listed, bit 2 = loan-listed (cheat table, checked on probe 40/41): share among moved players
# against all club players in the first preseason dump.
E = dump(min(k for k in dumps if k > 180))
club = [struct.unpack_from('<Q', E, 0xADF4BC + t * 0x690 + 0x14C + 8 * k)[0] & 0xFFFF for t in range(555) for k in range(E[0xADF4BC + t * 0x690 + 0x426] & 0x7F)]
base = collections.Counter(E[r * 0x17C + 0x14A] & 6 for r in club)
print('all club players +0x14A&6:', dict(base), 'of', len(club))
for ln in (False, True):
    rs = [r for r in rows if not r['free'] and r['loan'] == ln and not r['switch']]
    print('preseason club-to-club', 'loans' if ln else 'permanent', '+0x14A&6 before:', dict(collections.Counter(r['f14a'] & 6 for r in rs)), 'of', len(rs))
print('preseason deals per day (club-to-club permanent / loans / free):')
for d in sorted({r['day'] for r in rows if not r['switch']}):
    rs = [r for r in rows if r['day'] == d]
    print('  ', d, sum(1 for r in rs if not r['free'] and not r['loan']), sum(1 for r in rs if r['loan']), sum(1 for r in rs if r['free']))
