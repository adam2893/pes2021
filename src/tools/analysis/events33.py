# usage: events33.py <run33.log> <edit33.bin>
# Checks the goal-event draws of the CPU match sim (0x141333420 via MatchSim_SideEventsA) against probe 33:
# per side the on-pitch players (formation slots 0..10 -> roster), scorer key from field 0x14 and assist key from
# fields 0x15 + 0x16 (position-adjusted), lists sorted descending (stable), per goal a scorer draw over the top 5
# (weights max(T1[i], key - base)) and an assist draw (T2, the scorer's band zeroed). Goals per side are taken
# from the score draws; the winner side is tried both ways. Substitutions: bench (non-starters with +0x148 == 0)
# keyed by the logged Below(100) values, sorted descending (stable); slots b, c, d from the sub draws; each slot
# takes the first bench player whose playable flag for the slot position is set (field POSFIELD[code]).
# shortcut: the rating fallback (no flagged bench player) is approximated by the first bench player.
import struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from day33 import parse

E = open(sys.argv[2], 'rb').read()
T1, T2 = (20, 10, 5, 2, 1), (20, 15, 10, 5, 50)
POSFIELD = (13, 10, 11, 12, 6, 7, 8, 9, 5, 3, 4, 2, 1)  # table 0x142978F90: position code -> playable-flag field
G = {0: (1, 28, 0xf), 0xd: (8, 18, 3)}
for k in range(1, 4): G[k] = (7, 25 + 2 * (k - 1), 3)
for k in range(4, 12): G[k] = (8, 2 * (k - 4), 3)
for n, k in enumerate(list(range(0xf, 0x20)) + [0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27]):
    G[k] = (1 + n // 4, 7 * (n % 4), 0x7f)


def field(p, k):
    if k == 0xC:
        return struct.unpack_from('<H', E, p + 0x22)[0] & 3
    w, s, m = G[k]
    return (struct.unpack_from('<I', E, p + 4 * w)[0] >> s) & m


def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]


def squad(handle, bench_vals, sub_vals):
    t = 0xADF4BC + (handle & 0x3FFF) * 0x690
    n = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7F
    roster = [struct.unpack_from('<Q', E, t + 0x14C + 8 * i)[0] for i in range(n)]
    f = 0xC4CA0C + struct.unpack_from('<H', E, t + 0x28C)[0] * 600
    sm = E[f + 0x220:f + 0x220 + 40]
    slot_of = {}
    for slot in range(40):
        if sm[slot] < n and sm[slot] not in slot_of:
            slot_of[sm[slot]] = slot
    xi_ = [None] * 11
    bench = []
    for i in range(n):
        if slot_of.get(i, 99) < 11:
            xi_[slot_of[i]] = roster[i]
        elif E[(roster[i] & 0xFFFF) * 0x17C + 0x148] == 0:
            bench.append(roster[i])
    keyed = sorted(zip(bench, bench_vals), key=lambda e: -e[1])
    bench = [r for r, _ in keyed]
    a, b0, c, d = sub_vals
    slots = [b0 + (1 if a != 0 else 0), 4 + c, 7 + d]
    for u in slots:
        if u >= 11:
            continue
        code = E[f + 0x40 + u]
        pick = None
        for r in bench:
            if field((r & 0xFFFF) * 0x17C, POSFIELD[code if code < 13 else 0]) != 0:
                pick = r
                break
        if pick is None and bench:
            pick = bench[0]
        if pick is not None:
            bench.remove(pick)
            xi_[u] = pick
    return [r for r in xi_ if r is not None]


def xi(handle):
    t = 0xADF4BC + (handle & 0x3FFF) * 0x690
    n = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7F
    roster = [struct.unpack_from('<Q', E, t + 0x14C + 8 * i)[0] for i in range(n)]
    f = 0xC4CA0C + struct.unpack_from('<H', E, t + 0x28C)[0] * 600
    out = []
    for slot in range(11):
        r = E[f + 0x220 + slot] if False else None
    # slot map: map[slot] = roster index
    sm = E[f + 0x220:f + 0x220 + 40]
    for slot in range(11):
        ri = sm[slot]
        if ri < n:
            out.append(roster[ri])
    return out


def keys(players):
    sc, asx = [], []
    for ref in players:
        p = (ref & 0xFFFF) * 0x17C
        a, b, c, pos = field(p, 0x14), field(p, 0x15), field(p, 0x16), field(p, 0)
        s = b + c
        if pos - 2 < 2 and pos >= 2:
            if a - 5 != 0: a -= 5
            if s - 10 > 0: s -= 10
        elif pos == 1:
            if a - 10 != 0: a -= 10
            if s - 20 > 0: s -= 20
        elif pos == 0:
            a, s = 0, 0
        sc.append((ref, a & 0xFF))
        asx.append((ref, s & 0xFF))
    st = lambda L: sorted(L, key=lambda e: -e[1])  # stable descending
    return st(sc), st(asx)


def scorer_total(L):
    b0 = L[0][1]
    base = b0 - 20 if b0 >= 21 else b0
    cum, out = 0, []
    for i in range(5):
        w = T1[i]
        if i < len(L) and base < L[i][1] and L[i][1] - base > w:
            w = L[i][1] - base
        cum += w
        out.append(cum)
    return out


def assist_total(L, scorer):
    cum, out = 0, []
    for i in range(5):
        if not (i < len(L) and L[i][0] == scorer):
            cum += T2[i]
        out.append(cum)
    return out


def side_events(L_sc, L_as, goals, vals):
    """Consume len 2*goals draws from vals; return list of predicted bounds."""
    pred = []
    for g in range(goals):
        cs = scorer_total(L_sc)
        pred.append(cs[4])
        r = vals.pop(0)
        idx = next((i for i in range(5) if r < cs[i]), None)
        scorer = L_sc[idx][0] if idx is not None and idx < len(L_sc) else None
        ca = assist_total(L_as, scorer)
        pred.append(ca[4])
        vals.pop(0)
    return pred


ms = parse(sys.argv[1])
ok = tot = 0
for m in ms[:185]:
    s, vals = m['s'], []
    for b, r in m['draws']:
        s = step(s)
        vals.append((b, r, s[3] % b if b else s[3]))
    ev = [(b, v) for b, r, v in vals if r == 0x141333545]
    sc = {r: v for b, r, v in vals if r in (0x141332CA1, 0x141332CCD, 0x141332D16)}
    if 0x141332D16 in sc:
        g = (sc[0x141332D16],) * 2
        cands = [g]
    else:
        w = sc.get(0x141332CA1, 0) or 1
        lo = sc.get(0x141332CCD, 0)
        if w == lo and lo > 0: lo -= 1
        cands = [(w, lo), (lo, w)]
    home, away = struct.unpack_from('<II', m['rec'], 0x14)
    sq = [(b, r, v) for b, r, v in vals if r in (0x141332397, 0x1413324DA, 0x141332503, 0x141332527, 0x14133254C)]
    k5 = [i for i, (b, r, v) in enumerate(sq) if r == 0x1413324DA]
    s0 = sq[:k5[0]]; s1 = sq[k5[0] + 4:k5[1]]
    subs0 = [v for b, r, v in sq[k5[0]:k5[0] + 4]]; subs1 = [v for b, r, v in sq[k5[1]:k5[1] + 4]]
    Ls = [keys(squad(home, [v for b, r, v in s0], subs0)), keys(squad(away, [v for b, r, v in s1], subs1))]
    want = [b for b, v in ev]
    found = False
    for gh, ga in cands:
        if 2 * (gh + ga) != len(ev):
            continue
        evv = [v for b, v in ev]
        pred = side_events(*Ls[0], gh, evv) + side_events(*Ls[1], ga, evv)
        if pred == want:
            found = True
    tot += 1
    ok += found
    if not found and tot - ok <= 5:
        print('miss', m['m'], 'goals cands', cands, 'events', len(ev), 'want', want)
print('event draw bounds: %d of %d matches' % (ok, tot))
