# usage: condition36.py <run36.log> <edit36.bin> <edit36b.bin>
# Checks the daily condition update (0x14132F320 via 0x14132EF40) on probe 36: the long draw tail after the last
# CPU match of ML day 75 is replayed from the logged state; teams are the home and away sides of the matches dated
# on the new day (match records edit+0xE9FF08, stride 0x254, date at +8), in record order; each roster player draws
# r1 (and r2, r3 when it changes). The predicted condition levels are compared with the day-76 dump.
import struct, sys
from collections import Counter

L = open(sys.argv[1], errors='replace').read().splitlines()
A = open(sys.argv[2], 'rb').read(); B = open(sys.argv[3], 'rb').read()


def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]


segs, cur = [], None
for l in L:
    if l.startswith('M '): cur = {'B': []}; segs.append(cur)
    elif l.startswith('S ') and cur is not None and 's' not in cur: cur['s'] = [int(x, 16) for x in l.split()[1:5]]
    elif l.startswith('B ') and cur is not None:
        b, r = l.split()[1:3]; cur['B'].append((int(b), int(r, 16)))
seg = next(x for x in segs if len(x['B']) > 4000)
# the tail starts at the first condition-update draw
k0 = next(i for i, (b, r) in enumerate(seg['B']) if r == 0x14132F48D)
s = seg['s']
vals = []
for b, r in seg['B']:
    s = step(s); vals.append((b, r, s[3] % b))
tail = vals[k0:]
print('tail draws', len(tail), Counter(hex(r) for b, r, v in tail).most_common(8))

# order of teams: matches dated on day 76 = the date of the day-76 dump's next matches; find the date whose teams
# match the draw count of the first pass
def matches_on(E, date):
    out = []
    for i in range(13000):
        o = 0xE9FF08 + i * 0x254
        if struct.unpack_from('<I', E, o + 8)[0] == date:
            out.append((struct.unpack_from('<I', E, o + 0x14)[0], struct.unpack_from('<I', E, o + 0x18)[0]))
    return out
dates = Counter(struct.unpack_from('<I', A, 0xE9FF08 + i * 0x254 + 8)[0] for i in range(13000))
print('distinct dates in records', len(dates))


def roster(E, h):
    t = 0xADF4BC + (h & 0x3FFF) * 0x690
    if h == 0xFFFFFFFF or (h & 0x3FFF) >= 659 or struct.unpack_from('<I', E, t)[0] != h:
        return []  # empty side: Competition_RegulationTable_FindByTeam finds no team
    n = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7F
    return [struct.unpack_from('<Q', E, t + 0x14C + 8 * k)[0] for k in range(n)]


def model(E, teams, draws):
    out, i = {}, 0
    for h in teams:
        up = down = 0
        for ref in roster(E, h):
            p = (ref & 0xFFFF) * 0x17C
            f28 = struct.unpack_from('<I', E, p + 20)[0] >> 28 & 7
            stam = E[p + 0x146] & 0x7F
            if i >= len(draws): return out, i, False
            r1 = draws[i][2]; i += 1
            if ((13.0 - (100 - stam) * 0.1) + f28) * 3.0 <= r1:
                r2 = draws[i][2]; r3 = draws[i + 1][2]; i += 2
                thr = max(0, stam - 20)
                if r2 < 0x41:
                    c = 3 if r3 < thr else 1
                elif r3 < thr:
                    if up < 3: c = 4; up += 1
                    else: c = 3
                elif down > 2:
                    c = 1
                else:
                    c = 0; down += 1
            else:
                c = 2
            out[ref & 0xFFFF] = c
    return out, i, True


first = sum(1 for b, r, v in tail if r == 0x14132F48D)
for date, n in dates.most_common():
    ms = matches_on(B, date)
    teams = [t for m in ms for t in m]
    cnt = sum(len(roster(B, t)) for t in teams)
    if cnt == first:
        pred, used, ok = model(B, teams, [x for x in tail if x[1] in (0x14132F48D, 0x14132F50A, 0x14132F531, 0x14132F55B)])
        same = sum(1 for idx, c in pred.items() if (B[idx * 0x17C + 0x147] & 7) == c)
        print('date %08x matches %d players %d -> draws used %d, condition equal to day-76 dump %d of %d' % (
            date, len(ms), cnt, used, same, len(pred)))
