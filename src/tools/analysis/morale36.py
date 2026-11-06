# usage: morale36.py <run36.log> <edit36.bin> <edit36b.bin>
# Post-match morale (MatchSim_PostMatchDraw 0x141508690, field player +0x13C bits 18..24) on probe 36 day 75:
# replays each CPU match's draws from its logged state, takes the post-match Below(99) values in roster order
# (home then away, players without +0x14A bit 0), and compares a candidate rule with the day-76 dump.
import re, struct, sys
from collections import Counter

L = open(sys.argv[1], errors='replace').read().splitlines()
A = open(sys.argv[2], 'rb').read(); B = open(sys.argv[3], 'rb').read()


def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]


ms, cur = [], None
base = int(next(l for l in L if l.startswith('DUMP ')).split('edit=')[1], 16)
for i, l in enumerate(L):
    if l.startswith('LU ') and cur is not None and cur['day'] is None:
        cur['day'] = int(re.search(r'day=(\d+)', l).group(1))
    if l.startswith('M '):
        cur = {'ptr': int(l.split()[1], 16), 's': [int(x, 16) for x in L[i + 1].split()[1:5]], 'B': [], 'day': None}
        ms.append(cur)
    elif l.startswith('B ') and cur is not None:
        b, r = l.split()[1:3]; cur['B'].append((int(b), int(r, 16)))

morale = lambda E, p: struct.unpack_from('<I', E, p + 0x13C)[0] >> 18 & 0x7F
res = Counter(); extra = []; gstat = Counter()
for m in ms:
    if m['day'] != 75 or len(m['B']) < 40: continue
    s, vals = m['s'], []
    for b, r in m['B']:
        s = step(s); vals.append((b, r, s[3] % b))
    post = [v for b, r, v in vals if r == 0x141508866]
    roff = m['ptr'] - base
    rec = B[roff:roff + 0x254]
    played, stats = set(), {}
    for side in range(2):
        for k in range(17):
            e = rec[0x24 + (side * 17 + k) * 16:0x24 + (side * 17 + k) * 16 + 16]
            ref = struct.unpack_from('<Q', e, 0)[0]
            if ref >> 32:
                played.add(ref & 0xFFFF)
                stats[ref & 0xFFFF] = (e[8], e[9], struct.unpack_from('<I', e, 12)[0] >> 7 & 0x7F)
    h, a = struct.unpack_from('<II', rec, 0x14)
    k = 0
    for team in (h, a):
        t = 0xADF4BC + (team & 0x3FFF) * 0x690
        n = struct.unpack_from('<I', A, t + 0x424)[0] >> 16 & 0x7F
        for j in range(n):
            idx = struct.unpack_from('<Q', A, t + 0x14C + 8 * j)[0] & 0xFFFF
            p = idx * 0x17C
            if A[p + 0x14A] & 1: continue
            if k >= len(post): break
            r = post[k]; k += 1
            m0, m1 = morale(A, p), morale(B, p)
            pl = idx in played
            if pl:
                d = m1 - m0 - (1 if r < 20 else 0)
                g, asst, grade = stats[idx]
                gstat[(d, rec[0x24 + 0].__class__.__name__ and tuple(e for e in ()), g, asst)] += 1
            res[(pl, 'r<=14' if r <= 14 else 'r15-19' if r < 20 else 'r20-29' if r <= 29 else 'r>29', m1 - m0)] += 1
for key, n in sorted(res.items(), key=lambda x: (x[0][0], x[0][1], x[0][2])): print(key, n)

print('extra morale vs grade>=70:', sorted(gstat.items(), key=str))

# hypothesis: 0x141321110 draws Below(100) per flagged player of the day's matches (match +0x24 entries with +0xC
# bit 22), in match-record order; small values give the extra +1
tailseg = next(x for x in ms if len(x['B']) > 4000)
s, tv = tailseg['s'], []
for b, r in tailseg['B']:
    s = step(s); tv.append((b, r, s[3] % b))
ud = [v for b, r, v in tv if r == 0x141321A65]
day75 = [x for x in ms if x['day'] == 75]
flagged = []
for m in day75:
    roff = m['ptr'] - base
    rec = B[roff:roff + 0x254]
    for side in range(2):
        for k in range(17):
            e = rec[0x24 + (side * 17 + k) * 16:0x24 + (side * 17 + k) * 16 + 16]
            ref = struct.unpack_from('<Q', e, 0)[0]
            if ref >> 32 and (struct.unpack_from('<I', e, 12)[0] >> 22 & 1):
                flagged.append(ref & 0xFFFF)
print('0x141321A65 draws', len(ud), 'flagged entries in CPU-match records of day 75', len(flagged))
