# usage: lineup36.py <exe> <run36.log> <edit36.bin> <edit36b.bin>
# Model of the CPU auto-lineup (Team_AutoSelectLineup, mode 3, the settings MatchSim_BuildSquads passes) checked
# against probe 36: starters (formation slots 0..10 -> roster index) after the call, for ML days 75 and 76 whose
# EditData was dumped at the first lineup of the day.
import re, struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from msvcsort import msvc_sort
from lineup35 import hexbytes

EXE = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', EXE, 0x3c)[0]; ns = struct.unpack_from('<H', EXE, pe + 6)[0]; oh = struct.unpack_from('<H', EXE, pe + 20)[0]


def off(va):
    for i in range(ns):
        s = pe + 24 + oh + i * 40; vs, vaddr, rs, ro = struct.unpack_from('<IIII', EXE, s + 8)
        if vaddr <= va - 0x140000000 < vaddr + rs: return ro + va - 0x140000000 - vaddr


def ints(va, n): return list(struct.unpack_from(f'<{n}i', EXE, off(va)))


PAIRS = [tuple(ints(0x14297bd10 + 8 * i, 2)) for i in range(0x27)]
POS = ints(0x142b47ad0, 13); SLOTS = ints(0x142b47b10, 23); W = ints(0x142b47b70, 23 * 13)
B_NAT = ints(0x142b48020, 13); B_NOPOS = ints(0x142b48058, 13); B_CANPLAY = ints(0x142b48090, 13)
SLOTS22 = ints(0x142b480d0, 22); T130 = ints(0x142b48130, 100)
COND = [-0.10, -0.05, 0.0, 0.05]  # 0x14297BE50 (+ 0x142588200 = 0.10 for level 4)
COND.append(0.10)
POSFIELD = (13, 10, 11, 12, 6, 7, 8, 9, 5, 3, 4, 2, 1)
CODE = {0: 0xc, 1: 9, 2: 10, 3: 0xb, 4: 5, 5: 6, 6: 7, 7: 8, 8: 4, 9: 2, 10: 3, 11: 1}  # Player_PositionCode (raw 12 -> 0)
CRITS = (1, 7, 5, 0, 6, 4)
WEIGHT = {0: 1, 1: 10, 4: 1, 5: 1, 6: 1, 7: 1}
TAB = [list(EXE[off(0x143508930) + 5 * b:off(0x143508930) + 5 * b + 5]) for b in range(16)]
CMP = list(EXE[off(0x14297e438) + 15:off(0x14297e438) + 20])  # mode 3: w438..w43c

G = {0: (1, 28, 0xf), 0xd: (8, 18, 3)}
for k in range(1, 4): G[k] = (7, 25 + 2 * (k - 1), 3)
for k in range(4, 12): G[k] = (8, 2 * (k - 4), 3)
for n, k in enumerate(list(range(0xf, 0x20)) + [0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27]):
    G[k] = (1 + n // 4, 7 * (n % 4), 0x7f)
G[0x20] = (8, 20, 3); G[0x28] = (5, 28, 7)


class P:
    def __init__(self, E, base):
        self.E, self.b = E, base

    def get(self, k):
        if k == 0xc: return struct.unpack_from('<H', self.E, self.b + 0x22)[0] & 3
        if k == 0xe: return self.E[self.b + 3] & 0x7f
        w, s, m = G[k]
        return (struct.unpack_from('<I', self.E, self.b + 4 * w)[0] >> s) & m

    def reg(self): return self.get(0)
    def flag(self, p): return self.get(POSFIELD[p])
    def cond(self): return self.E[self.b + 0x147] & 7
    def stam(self): return self.E[self.b + 0x146] & 0x7f


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def code_of(raw):
    return CODE.get(raw, 0)


def rating_core(pl, code):  # 0x141E5B540
    a = [-1] * 41
    a[0] = code_of(pl.reg())
    for gid, slot in PAIRS:
        if slot < 0x29: a[slot] = pl.get(gid)
    if code not in POS: return 0x46
    u = POS.index(code)
    def val(k):
        if k == 0x21: return (a[0x21] + a[0x25]) >> 1
        if k == 0x22: return (a[0x26] + a[0x28] + a[0x27]) // 3
        return a[k] if k < 0x29 else 0xffffffff
    s = 0
    for k, slot in enumerate(SLOTS):
        v = val(slot)
        if slot != 0x24: v = 1 if v < 25 else v - 25
        s += W[u + 13 * k] * v
    r = (s + 50) // 100
    if a[0] == code:
        r += B_NAT[u]
    else:
        idx = code + 1  # 0x141E5B480
        if idx < 0x29 and 0 <= a[idx] < 2:
            if a[idx] == 1: r += B_CANPLAY[u]
        else:
            r += B_NOPOS[u]
    if a[0] == code and code != 0xc:
        t = sum(val(k) for k in SLOTS22); t3 = t * 100 // 22 + 50
        r = ((T130[t3 // 100] if t3 < 10000 else 0x46) * 40 + 50 + r * 60) // 100
    return r & 0xff  # caller keeps a byte


def pos_rating(pl, raw, mode):  # Player_GetPositionRating 0x1414E2120
    r = rating_core(pl, code_of(pl.reg() if raw == 0xd else raw))
    if mode != 2:
        if mode < 5:
            r = (r + int(r * COND[mode])) & 0xff
        r = 0x28 if r < 0x28 else min(r, 0x6d)
    return r


def group(raw):
    return 0 if raw in (1, 2, 3) else 1 if 4 <= raw <= 8 else 2 if 9 <= raw <= 12 else 3


def crit(c, pl, p):  # Lineup_CriterionValue 0x141502EB0 (mode 3 cases)
    if c == 1: return pl.flag(p)
    if c in (4, 5):
        if p == 0 and not pl.flag(0): return 0
        if pl.flag(0) and p != 0 and not pl.flag(p): return 0
        return pl.cond()
    if c in (6, 7):
        if p == 0 and not pl.flag(0): return 1
        if pl.flag(0) and p != 0 and not pl.flag(p): return 1
        r = pos_rating(pl, p, pl.cond())
        if p in (6, 7) and pl.reg() in (9, 10): return r & 0xff
        if group(p) < 2 and group(pl.reg()) == 2: r = int(r * 0.85)
        return r & 0xff
    if c == 0:
        reg = pl.reg()
        if p == reg: return 2
        if reg <= 3:
            if pos_rating(pl, reg, 2) <= pos_rating(pl, p, 2): return 2
            if p - 1 <= 2 or (reg == 1 and p == 4) or (reg == 2 and p == 6) or (reg == 3 and p == 7): return 1
            return 0
        if reg <= 8:
            if pos_rating(pl, reg, 2) <= pos_rating(pl, p, 2): return 2
            if p - 4 <= 4 or (reg == 8 and 9 <= p <= 12) or (reg == 4 and p == 1) or (reg == 6 and p in (2, 9)) or (reg == 7 and p in (3, 10)): return 1
            return 0
        if reg <= 12:
            if 9 <= p <= 12:
                return 2 if pos_rating(pl, reg, 2) <= pos_rating(pl, p, 2) else 1
            if (reg == 9 and p in (2, 6)) or (reg == 10 and p in (3, 7)): return 1
            return 0
        return 0
    return 0


def candidates(players, avail, p):
    ents = []
    for i, pl in enumerate(players):
        vals = {}
        for c in CRITS:
            v = crit(c, pl, p)
            if c in (2, 3, 6, 7) and pl.stam() < 0x50:
                v = int((1.0 - (1.0 - pl.stam() / 100.0) * 0.35) * v) & 0xffff
            vals[c] = v
        score = sum(WEIGHT[c] * vals[c] for c in CRITS)
        ents.append({'i': i, 'avail': avail[i], 'score': score, 'vals': vals})

    def lt(a, b):  # 0x1414FFE80: a before b
        if a['avail'] != b['avail']: return a['avail'] > b['avail']
        if a['score'] != b['score']: return a['score'] > b['score']
        tol = 0
        for c in CRITS:
            x, y = a['vals'][c], b['vals'][c]
            if x == y: continue
            if c in (3, 7, 9):
                if abs(x - y) < 6:
                    tol = (x - y) // 2 if (x - y) >= 0 else -((y - x) // 2)
                    continue
            elif c == 5 and abs(x - y) < 2:
                continue
            if y <= x: return True
            if x + tol < y: return False
        return False
    return msvc_sort(ents, lt)


def auto_lineup(players, avail, pos, full=False):
    used_codes = sorted(set(pos))
    C = {p: candidates(players, avail, p) for p in used_codes}
    n = len(players)

    def priority(p, slots, used):  # 0x141503420, float32 arithmetic
        f = f32(100.0)
        for j, pl in enumerate(players):
            if not avail[j] or used[j]: continue
            if not pl.flag(p): continue
            cnt = sum(1 for k in range(11) if slots[k] is None and pl.flag(pos[k]))
            f = f32(f - (f32(1.0 / cnt) if cnt else f32(1.0)))
        return f

    def next_slot(slots, used):
        best, bs = -1.0, None
        for k in range(11):
            if slots[k] is not None: continue
            if pos[k] == 0: return k
            v = priority(pos[k], slots, used)
            if best <= v: best, bs = v, k
        return bs

    def build(b, retry=0):
        slots, used = [None] * 11, [False] * n
        tot = {'S': 0, 'avail': 0, 'reg': 0, 'flag': 0, 'cond': 0, 'F': 0}
        gk = 0
        for i in range(11):
            k = next_slot(slots, used)
            p = pos[k]
            if p == 0:
                gk, skip = 1, 0
            else:
                skip = TAB[b][i - gk] if i < 5 else 0
                if retry == 1 and 4 < i < 10: skip = TAB[b][i - 5]
                if retry == 2: skip = TAB[b][i - 5] if 4 < i < 10 else 0
            L = C[p]
            if not L: continue
            if len(L) <= skip:
                j = L[0]['i']
            else:
                while skip < len(L) and L[skip]['i'] < 40 and used[L[skip]['i']]: skip += 1
                if skip >= len(L): continue
                j = L[skip]['i']
            used[j] = True
            slots[k] = j
            pl = players[j]
            tot['S'] += crit(6, pl, p); tot['cond'] += pl.cond(); tot['F'] += 99
            tot['reg'] += pl.reg() == p; tot['flag'] += pl.flag(p) != 0; tot['avail'] += avail[j]
        return slots, tot

    def better(a, b):  # 0x1415041A0: b beats a (mode 3)
        w0, w1, w2, w3, w4 = CMP
        A = a['F'] * w4 + a['reg'] * w0 + a['flag'] * w1 + a['cond'] * w3 + a['S'] * w2
        B = b['F'] * w4 + b['reg'] * w0 + b['flag'] * w1 + b['cond'] * w3 + b['S'] * w2
        if a['flag'] > b['flag']: return False
        if A != B: return A < B
        if a['reg'] != b['reg']: return a['reg'] < b['reg']
        return a['S'] < b['S']

    # 0x141500630: variants 0..15 (only b % 4 == 0 unless the match is the user's); with the user's match a
    # variant equal to an earlier one (same totals and players) is rebuilt with retry 1, then 2, and the better of
    # the two kept; the earlier duplicate is then marked and skipped in the final choice.
    V = []
    for b in range(16):
        if not full and b % 4:
            V.append(None); continue
        s, t = build(b)
        rec = {'s': s, 't': t, 'dup': None}
        if full:
            tries = 0
            while tries < 2:
                d = next((k for k in range(b) if V[k] is not None and V[k]['dup'] is None and V[k]['t'] == rec['t']
                          and sorted(x for x in V[k]['s'] if x is not None) == sorted(x for x in rec['s'] if x is not None)), None)
                if d is None: break
                tries += 1
                s2, t2 = build(b, tries)
                if better(rec['t'], t2):
                    rec['s'], rec['t'] = s2, t2
                rec['dup'] = d
                if rec['dup'] is None: break
        V.append(rec)
    best = None
    for rec in V:
        if rec is None or rec['t']['S'] == 0 or rec['dup'] is not None: continue
        if best is None or better(best['t'], rec['t']): best = rec
    return best['s']


def run():
    lines = open(sys.argv[2], errors='replace').read().splitlines()
    dumps = {75: open(sys.argv[3], 'rb').read(), 76: open(sys.argv[4], 'rb').read()}
    ok = tot = 0
    i = 0
    while i < len(lines):
        l = lines[i]
        if not l.startswith('LU '):
            i += 1; continue
        team = int(re.search(r'team=(\w+)', l).group(1), 16); day = int(re.search(r'day=(\d+)', l).group(1))
        old, i = hexbytes(lines, i + 1, 0x28)
        while not lines[i].startswith('LR'): i += 1
        new, j = hexbytes(lines, i + 1, 0x28)
        posb, i = hexbytes(lines, j, 0x21)
        if day not in dumps: continue
        E = dumps[day]
        t = 0xADF4BC + (team & 0x3FFF) * 0x690
        n = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7F
        roster = [struct.unpack_from('<Q', E, t + 0x14C + 8 * k)[0] for k in range(n)]
        players = [P(E, (r & 0xFFFF) * 0x17C) for r in roster]
        avail = [1 if E[(r & 0xFFFF) * 0x17C + 0x148] == 0 else 0 for r in roster]
        pos = list(posb[:11])
        got = auto_lineup(players, avail, pos)
        want = list(new[:11])
        tot += 1
        ok += got == want
        if got != want and tot - ok <= 4:
            print('team %08x day %d pos %s\n  want %s\n  got  %s' % (team, day, pos, want, got))
    print('starters exact (slot by slot): %d of %d' % (ok, tot))


run()
