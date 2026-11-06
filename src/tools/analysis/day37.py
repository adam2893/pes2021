# usage: day37.py <run37.log> <edit37a.bin> <edit37b.bin>
# Probe 37: one ML day (74) with no CPU matches, between two EditData dumps. Replays the draw log from the day's
# logged state (Below and Next both step the generator), lists the draw phases by call site, and checks the daily
# condition update (condition36 model) against the next day's dump.
import struct, sys
from collections import Counter

L = open(sys.argv[1], errors='replace').read().splitlines()
A = open(sys.argv[2], 'rb').read(); B = open(sys.argv[3], 'rb').read()


def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]


i0 = next(i for i, l in enumerate(L) if l.startswith('DAY day=74'))
state = [int(x, 16) for x in L[i0 + 1].split()[1:5]]
draws = []
for l in L[i0 + 2:]:
    if l.startswith('STOP') or l.startswith('DAY '): break
    if l.startswith('B '):
        b, r = l.split()[1:3]; draws.append((int(b), int(r, 16)))
    elif l.startswith('N '):
        draws.append((None, int(l.split()[1], 16)))
s, vals = state, []
for b, r in draws:
    s = step(s); vals.append((b, r, (s[3] % b) if b else s[3]))
phases, prev = [], None
for b, r, v in vals:
    if r != prev: phases.append([r, 0, Counter()]); prev = r
    phases[-1][1] += 1; phases[-1][2][b] += 1
print('draws', len(vals))
merged = []
for r, n, c in phases:
    if merged and merged[-1][0] == r: merged[-1][1] += n
    else: merged.append([r, n])
print(' '.join('%x:%d' % (r, n) for r, n in merged[:40]))

sys.argv = ['x', '', '', '']
src = open(__file__.rsplit('/', 1)[0] + '/condition36.py').read()
roster_src = src[src.index('def roster'):src.index('first = sum')]
exec(roster_src)
def matches_on(E, date):
    out = []
    for i in range(13000):
        o = 0xE9FF08 + i * 0x254
        if struct.unpack_from('<I', E, o + 8)[0] == date:
            out.append((struct.unpack_from('<I', E, o + 0x14)[0], struct.unpack_from('<I', E, o + 0x18)[0]))
    return out
cond = [x for x in vals if x[1] in (0x14132F48D, 0x14132F50A, 0x14132F531, 0x14132F55B)]
first = sum(1 for x in cond if x[1] == 0x14132F48D)
dates = Counter(struct.unpack_from('<I', B, 0xE9FF08 + i * 0x254 + 8)[0] for i in range(13000))
for date, _ in dates.most_common():
    teams = [t for m in matches_on(B, date) for t in m]
    if sum(len(roster(B, t)) for t in teams) == first:
        pred, used, ok = model(A, teams, cond)
        same = sum(1 for idx, c in pred.items() if (B[idx * 0x17C + 0x147] & 7) == c)
        print('condition: date %08x, %d players, draws used %d of %d, levels equal to the next-day dump %d of %d' % (
            date, first, used, len(cond), same, len(pred)))

# player-sample pass (0x141328230): Below(players / 500) = r; players with index % k == r
E_n = struct.unpack_from('<I', A, 0xD0BCE8)[0]
k = E_n // 500
r = next(v for b, rr, v in vals if rr == 0x141328285)
sampled = [i for i in range(E_n) if i % k == r]
chg = Counter(); changed = 0
for i in sampled:
    a, b = A[i * 0x17C:(i + 1) * 0x17C], B[i * 0x17C:(i + 1) * 0x17C]
    if a != b:
        changed += 1
        for o in range(0x17C):
            if a[o] != b[o]: chg[o] += 1
print('sample pass: k=%d r=%d sampled %d, changed %d, offsets %s' % (k, r, len(sampled), changed, sorted(chg.items())[:20]))
n4 = sum(1 for b, rr, v in vals if rr == 0x14132890D); n100 = sum(1 for b, rr, v in vals if rr == 0x14132895B)
print('pass draws: Below(4|3) %d, Below(100) %d' % (n4, n100))

EXE = open('eFootball-PES-2021/eFootball PES 2021/PES2021.exe', 'rb').read()
pe = struct.unpack_from('<I', EXE, 0x3c)[0]; ns = struct.unpack_from('<H', EXE, pe + 6)[0]; oh = struct.unpack_from('<H', EXE, pe + 20)[0]
def xoff(va):
    for j in range(ns):
        so = pe + 24 + oh + j * 40; vs, vaddr, rs, ro = struct.unpack_from('<IIII', EXE, so + 8)
        if vaddr <= va - 0x140000000 < vaddr + rs: return ro + va - 0x140000000 - vaddr
PH = EXE[xoff(0x1429848E0):xoff(0x1429848E0) + 23 * 0x30]
CAT = [PH[t * 0x30] for t in range(23)]
print('phase categories', CAT)
user = None
for l in L:
    pass
# user team: team with +0x41D != 0xFF
user_h = next(struct.unpack_from('<I', A, 0xADF4BC + t * 0x690)[0] for t in range(659) if A[0xADF4BC + t * 0x690 + 0x41D] != 0xFF)
user_players = set()
t = 0xADF4BC + (user_h & 0x3FFF) * 0x690
for kk in range(struct.unpack_from('<H', A, t + 0x426)[0] & 0x7F):
    user_players.add(struct.unpack_from('<Q', A, t + 0x14C + 8 * kk)[0] & 0xFFFF)
logged = [(b, rr, v) for b, rr, v in vals if rr in (0x14132890D, 0x14132895B)]
# walk the sampled players and consume the logged draws, checking bound by bound
li, bad, nplayers = 0, None, 0
for i in sampled:
    p = i * 0x17C
    if struct.unpack_from('<I', A, p + 0x30)[0] == 0: continue
    if i in user_players: continue  # shortcut: the game compares the player's team with the user's team handle
    st = struct.unpack_from('<I', A, p + 0x13C)[0] & 0xF
    if st in (3, 5): continue
    typ = A[p + 0x150]
    cat = CAT[typ] if typ < 23 else 0
    need = None
    if cat == 3: need = (4, 1)
    elif cat == 5:
        if (struct.unpack_from('<I', A, p + 0x140)[0] >> 30) < 2: need = (3, 2)
        else: continue
    elif cat in (6, 7): continue
    nplayers += 1
    if need:
        b, rr, v = logged[li]
        if b != need[0]: bad = bad or ('player %d: want Below(%d) got %d at %d' % (i, need[0], b, li)); break
        li += 1
        if v < need[1]: continue
    b, rr, v = logged[li]
    if b != 100: bad = bad or ('player %d: want Below(100) got %d at %d' % (i, b, li)); break
    li += 1
print('sample pass: players %d, draws consumed %d of %d, %s' % (nplayers, li, len(logged), bad or 'all bounds equal'))

# +0x155 update: r = Below(100) >= min(100, registered rating) and +0x155 < 0xFC -> +0x155 += 3 (cap 0xFF)
sys.path.insert(0, __file__.rsplit('/', 1)[0])
lsrc = open(__file__.rsplit('/', 1)[0] + '/lineup36.py').read().split('\ndef run():')[0]
sys.argv = ['x', 'eFootball-PES-2021/eFootball PES 2021/PES2021.exe', sys.argv[2] if len(sys.argv) > 2 and sys.argv[2] else 'private-reference/probe37/edit37a.bin']
exec(lsrc)
li, hits, ok155, tot155 = 0, [], 0, 0
for i in sampled:
    p = i * 0x17C
    if struct.unpack_from('<I', A, p + 0x30)[0] == 0 or i in user_players: continue
    if struct.unpack_from('<I', A, p + 0x13C)[0] & 0xF in (3, 5): continue
    typ = A[p + 0x150]; cat = CAT[typ] if typ < 23 else 0
    need = (4, 1) if cat == 3 else (3, 2) if cat == 5 and (struct.unpack_from('<I', A, p + 0x140)[0] >> 30) < 2 else None
    if cat == 5 and need is None: continue
    if cat in (6, 7): continue
    if need:
        v = logged[li][2]; li += 1
        if v < need[1]: continue
    v = logged[li][2]; li += 1
    pl = P(A, p)
    rating = min(100, rating_core(pl, code_of(pl.reg())))
    hit = v >= rating and A[p + 0x155] < 0xFC
    want = (min(0xFF, A[p + 0x155] + 3) if hit else A[p + 0x155])
    tot155 += 1; ok155 += B[p + 0x155] == want
    if hit: hits.append(i)
print('+0x155: predicted equals next-day dump %d of %d (progress steps %d)' % (ok155, tot155, len(hits)))

# +0x150..0x154 for the players that stepped: show how the record changes
hs = set(hits)
ch_hit = sum(1 for i in hits if A[i * 0x17C + 0x150:i * 0x17C + 0x155] != B[i * 0x17C + 0x150:i * 0x17C + 0x155])
ch_other = sum(1 for i in sampled if i not in hs and A[i * 0x17C + 0x150:i * 0x17C + 0x155] != B[i * 0x17C + 0x150:i * 0x17C + 0x155])
print('+0x150..0x154 changed: stepped %d of %d, not stepped %d' % (ch_hit, len(hits), ch_other))
for i in hits[:6]:
    print(i, A[i * 0x17C + 0x150:i * 0x17C + 0x156].hex(), '->', B[i * 0x17C + 0x150:i * 0x17C + 0x156].hex())
