# usage: squads33.py <run33.log> <edit33.bin>
# Checks the bench-draw count of MatchSim_BuildSquads per side against the EditData dump: roster players
# (team +0x14C, count +0x426 & 0x7F) that are not on a starting slot of the formation (team +0x28C ->
# edit+0xC4CA0C + idx*600, slot map +0x220, slots 0..10) and have player +0x148 byte == 0.
import struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from day33 import parse

E = open(sys.argv[2], 'rb').read()
PREC, PSTRIDE, TREC, TSTRIDE, FREC = 0, 0x17C, 0xADF4BC, 0x690, 0xC4CA0C


def side(handle):
    t = TREC + (handle & 0x3FFF) * TSTRIDE
    n = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7F
    roster = [struct.unpack_from('<Q', E, t + 0x14C + 8 * i)[0] for i in range(n)]
    fidx = struct.unpack_from('<H', E, t + 0x28C)[0]
    f = FREC + fidx * 600
    slotmap = E[f + 0x220:f + 0x220 + 40]
    starters = set()
    for slot in range(40):
        if slotmap[slot] < n and slot < 11:
            starters.add(slotmap[slot])
    bench = [i for i in range(n) if i not in starters and E[PREC + (roster[i] & 0xFFFF) * PSTRIDE + 0x148] == 0]
    return n, len(starters), len(bench)


ms = parse(sys.argv[1])
ok = tot = 0
for m in ms[:185]:
    rec = m['rec']
    home, away = struct.unpack_from('<II', rec, 0x14)
    d = m['draws']
    # side 0 draws: Below(100) at 0x141332397 until the first Below(5) at 0x1413324da
    k = [i for i, (b, r) in enumerate(d) if r == 0x1413324DA]
    if len(k) < 2:
        continue
    c0 = sum(1 for b, r in d[:k[0]] if r == 0x141332397)
    c1 = sum(1 for b, r in d[k[0]:k[1]] if r == 0x141332397)
    p0, p1 = side(home), side(away)
    tot += 1
    good = (p0[2], p1[2]) == (c0, c1)
    ok += good
    if not good and tot - ok <= 8:
        print('match', m['m'], 'home %08x away %08x' % (home, away), 'logged', c0, c1, 'model (roster,starters,bench)', p0, p1)
print('bench-draw counts: %d of %d matches' % (ok, tot))
