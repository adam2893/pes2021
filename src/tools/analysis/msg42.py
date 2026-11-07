# usage: msg42.py <run42.log>
# Probe 42: TransferManager messages (id, ML day, sender chain from the stack with the message bus frames dropped)
# and the roster adds and removes that follow each message.
import re, sys, collections
BUS = {0x140edf8c4, 0x1414a0418}
L = open(sys.argv[1], errors='replace').read().splitlines()
day, ev, cur = None, [], None
for i, l in enumerate(L):
    if l.startswith('DAY '): day = int(re.search(r'day=(\d+)', l).group(1))
    elif l.startswith('MSG '):
        cur = {'id': int(l.split()[1], 16), 'day': day, 'chain': [], 'adds': 0, 'rems': 0, 'line': i}; ev.append(cur)
        for m in L[i + 2:i + 20]:
            p = m.split()
            if len(p) < 2 or '`' not in p[1]: break
            ra = int(p[1].replace('`', ''), 16)
            if ra not in BUS and 0x140000000 < ra < 0x143000000: cur['chain'].append(ra)
    elif l.startswith('ADD ') and cur: cur['adds'] += 1
    elif l.startswith('REM ') and cur: cur['rems'] += 1
    elif l.startswith('DUMP'): pass
C = collections.Counter((e['id'], tuple('%x' % a for a in e['chain'][:4])) for e in ev)
for (mid, ch), n in C.most_common(): print('%5d %x %s' % (n, mid, ' <- '.join(ch)))
print('--- per day')
D = collections.defaultdict(collections.Counter)
for e in ev: D[e['day']][e['id']] += 1
for d in sorted(D): print(d, {('%x' % k)[-2:]: v for k, v in sorted(D[d].items())})
print('--- adds/removes per message id')
for mid in sorted({e['id'] for e in ev}):
    es = [e for e in ev if e['id'] == mid]
    print('%x' % mid, 'adds', collections.Counter(e['adds'] for e in es).most_common(4), 'rems', collections.Counter(e['rems'] for e in es).most_common(4))

# Move records (ADD/REM dumps, read 2026-11-07): +4 record index, +8 player id, +0xC to-team handle, +0x10 from-team
# handle, +0x18 date. Check every ADD against the dumps: player id in the to-team's roster in the next day's dump.
if len(sys.argv) > 2:
    import glob, struct
    dumps = {}
    for f in glob.glob(sys.argv[2] + 'edit42_*.bin'):
        E = open(f, 'rb').read(); dumps[struct.unpack_from('<I', E, 0x1642A1C)[0] & 0xFFFF] = f
    def roster_ids(f, t, cache={}):
        if f not in cache:
            E = open(f, 'rb').read(); cache.clear(); cache[f] = {}
            for tt in range(659):
                o = 0xADF4BC + tt * 0x690
                cache[f][tt] = {struct.unpack_from('<Q', E, o + 0x14C + 8 * k)[0] >> 32 for k in range(E[o + 0x426] & 0x7F)}
        return cache[f][t]
    moves, day = [], None
    for i, l in enumerate(L):
        if l.startswith('DAY '): day = int(re.search(r'day=(\d+)', l).group(1))
        elif l.startswith('ADD '):
            w = L[i + 1].split()[1:] + L[i + 2].split()[1:]
            q = [int(x.replace('`', ''), 16) for x in w]
            moves.append((day, q[0] >> 32, q[1] & 0xFFFFFFFF, (q[1] >> 32) & 0x3FFF, q[2] & 0x3FFF, q[3] & 0xFFFFFFFF))
    ok = n = 0; miss = []
    for d, rec, pid, to, frm, date in moves:
        nxt = min((k for k in dumps if k > d), default=None)
        if nxt is None: continue
        n += 1
        if pid in roster_ids(dumps[nxt], to): ok += 1
        else: miss.append((d, rec, pid, to, frm))
    print('ADD records checked against the next dump: player in to-team roster %d of %d' % (ok, n), 'misses', miss[:5])
    print('dates in move records', collections.Counter('%d-%02d-%02d' % (dt & 0xFFFF, dt >> 16 & 0xFF, dt >> 24) for *_, dt in moves).most_common(5))
