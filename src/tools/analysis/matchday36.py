# usage: matchday36.py <exe> <run36.log> <edit36.bin> <edit36b.bin>
# Full draw-sequence check of the CPU match sim on probe 36: for every logged CPU match (both teams auto-picked)
# predict each Random_Xorshift128_Below bound in order from the dump of that ML day and the logged state, driving
# the choices with the values the state produces, and compare with the logged bounds.
import glob, re, struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
exec(open(__file__.rsplit('/', 1)[0] + '/lineup36.py').read().split('\ndef run():')[0])

T1, T2 = (20, 10, 5, 2, 1), (20, 15, 10, 5, 50)


def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]


class Rng:
    def __init__(self, s, log):
        self.s, self.log, self.i, self.bad = list(s), log, 0, None

    def below(self, n, site):
        if self.bad is None:
            if self.i >= len(self.log):
                self.bad = 'ran past the log at draw %d' % self.i
            elif self.log[self.i] != (n, site):
                self.bad = 'draw %d: want %s got %s' % (self.i, (self.log[self.i][0], hex(self.log[self.i][1])), (n, hex(site)))
        self.i += 1
        self.s = step(self.s)
        return self.s[3] % n if n else 0


class Team:
    def __init__(self, E, handle):
        self.E, self.h = E, handle
        self.t = 0xADF4BC + (handle & 0x3FFF) * 0x690
        self.n = struct.unpack_from('<H', E, self.t + 0x426)[0] & 0x7F
        self.roster = [struct.unpack_from('<Q', E, self.t + 0x14C + 8 * k)[0] for k in range(self.n)]
        self.players = [P(E, (r & 0xFFFF) * 0x17C) for r in self.roster]
        self.avail = [1 if E[(r & 0xFFFF) * 0x17C + 0x148] == 0 else 0 for r in self.roster]
        self.f = 0xC4CA0C + struct.unpack_from('<H', E, self.t + 0x28C)[0] * 600
        self.pos = list(E[self.f + 0x40:self.f + 0x40 + 11])
        self.cpu = E[self.t + 0x41D] == 0xFF

    def rating(self):  # Team_GetRatingValue type 6: best 11 registered-position ratings / 11, 40..99
        v = sorted([rating_core(p, code_of(p.reg())) for p in self.players] + [0] * max(0, 40 - self.n), reverse=True)
        q = sum(v[:11]) // 11
        return 99 if q > 98 else max(q, 40)


def squad(T, rng):
    start = auto_lineup(T.players, T.avail, T.pos) if T.cpu else None
    if start is None:
        sm = T.E[T.f + 0x220:T.f + 0x220 + 11]
        start = [x if x < T.n else None for x in sm]
    xi = list(start)
    bench = [i for i in range(T.n) if i not in xi and T.avail[i]]
    keys = [(i, rng.below(100, 0x141332397)) for i in bench]
    keys = msvc_sort(keys, lambda a, b: a[1] > b[1])
    bench = [i for i, _ in keys]
    a = rng.below(5, 0x1413324DA)
    b0 = rng.below(5 - (a != 0), 0x141332503) + (a != 0)
    c = rng.below(4, 0x141332527) + 4
    d = rng.below(4, 0x14133254C) + 7
    for u in (b0, c, d):
        if u >= 11: continue
        code = T.pos[u]
        pick, best = None, 0
        for j in bench:  # MatchSim_PickSubstitute: first with the flag, else the best rating at the slot position
            pl = T.players[j]
            if pl.flag(code):
                pick = j; break
            r = pos_rating(pl, code, 2)
            if best < r and code != 0:
                pick, best = j, r
        if pick is not None:
            bench.remove(pick)
            xi[u] = pick
    return [x for x in xi if x is not None]


def formation_k(T):
    ones = sum(1 for x in T.pos if x == 1); mids = sum(1 for x in T.pos if 4 <= x <= 8); fw = sum(1 for x in T.pos if 9 <= x <= 12)
    k = 2 if ones == 0 else 1 if ones == 1 else 0
    return k + (mids <= 1) + (fw >= 5)


def event_keys(T, xi):
    sc, asx = [], []
    for j in xi:
        pl = T.players[j]
        a, b, c, pos = pl.get(0x14), pl.get(0x15), pl.get(0x16), pl.reg()
        s = b + c
        if 2 <= pos <= 3:
            if a - 5 != 0: a -= 5
            if s - 10 > 0: s -= 10
        elif pos == 1:
            if a - 10 != 0: a -= 10
            if s - 20 > 0: s -= 20
        elif pos == 0:
            a = s = 0
        sc.append((j, a & 0xFF)); asx.append((j, s & 0xFF))
    lt = lambda x, y: x[1] > y[1]
    return msvc_sort(sc, lt), msvc_sort(asx, lt)


def goals_events(L_sc, L_as, goals, rng):
    for _ in range(goals):
        b0 = L_sc[0][1]
        base = b0 - 20 if b0 > 20 else b0
        cum, bands = 0, []
        for i in range(5):
            w = T1[i]
            if i < len(L_sc) and base < L_sc[i][1] and L_sc[i][1] - base > w: w = L_sc[i][1] - base
            cum += w; bands.append(cum)
        r = rng.below(cum, 0x141333545)
        k = next(i for i in range(5) if r < bands[i])
        scorer = L_sc[k][0] if k < len(L_sc) else None
        cum = 0
        for i in range(5):
            if not (i < len(L_as) and L_as[i][0] == scorer): cum += T2[i]
        rng.below(cum, 0x141333545)


def reg_flags(E, reg):
    for i in range(struct.unpack_from('<I', E, 0xD0BCF4)[0] if len(E) > 0xD0BCF8 else 300):
        o = 0xC12E9C + i * 0x314
        if struct.unpack_from('<h', E, o)[0] == reg:
            return struct.unpack_from('<I', E, o + 0x304)[0]
    return 0


def tie_rules(E, roff):
    w = struct.unpack_from('<I', E, roff + 4)[0]
    reg, leg = w & 0xFFFF, (w >> 28) & 3
    f = reg_flags(E, reg)
    pens = leg != 0 and bool(f >> 3 & 1)                                     # Competition_Tie_HasPenalties
    et = leg != 0 and bool(f >> 4 & 1)                                       # Competition_Tie_HasExtraTime
    if reg in (10, 0x4E) and (w & 0xFFF0000) == 0x350000 and leg == 1: et = True
    away = bool(w >> 28 & 1) and not (reg in (10, 0x4E) and (w & 0xFFF0000) == 0x350000) and bool(f >> 5 & 1)
    first = None
    if leg == 1:  # shortcut: first leg = the previous match record (id - 1), as in probe 36
        q = roff - 0x254
        first = (E[q + 0x1C] + E[q + 0x1D], E[q + 0x1F] + E[q + 0x20])  # first-leg home, away
    return leg, et, pens, away, first


def allowed(gh, ga, rules):
    leg, et, pens, away, first = rules
    if leg == 2: return gh != ga or not (et or pens)
    if leg == 0: return True
    fa, fh = first  # first-leg home = this match's away side
    win = lambda x, y: 0 if x > y else 1 if x < y else 2
    w1, w2 = win(fh, fa), win(gh, ga)
    ok = (w1 == w2 and w1 != 2) or (abs(fh - fa) == abs(gh - ga) and away and fh != ga)
    return ok or gh + fh != ga + fa


def sim(E, home, away, state, log, roff=None):
    rng = Rng(state, log)
    Th, Ta = Team(E, home), Team(E, away)
    if not (Th.cpu and Ta.cpu): return None
    xh, xa = squad(Th, rng), squad(Ta, rng)
    rh, ra = Th.rating(), Ta.rating()

    def outcome_score():
        away_strong = rh <= ra
        d = (ra - rh if away_strong else rh - ra) & 0xFF
        p = min(100, (d + 7) * 5); u = max(0, 35 - 3 * d); u = min(u, 100 - p)
        r = rng.below(100, 0x141331D2F)
        out = (int(away_strong) if r < p else int(away_strong) ^ 1 if r < p + u else 2)
        if out == 2:
            g = rng.below(3, 0x141332D16)
            return out, g, g
        W = Th if out == 0 else Ta
        margin = rh - ra if out == 0 else ra - rh
        mx = ((formation_k(W) + 2) * 2 + int(margin / 13)) & 0xFF
        mx = mx - 256 if mx > 127 else mx
        mx = max(mx, 2)
        w = rng.below(mx + 1, 0x141332CA1) or 1
        lo = rng.below(w - 1, 0x141332CCD) if w != 1 else 0
        if w == lo and lo > 0: lo -= 1
        return (out, w, lo) if out == 0 else (out, lo, w)

    out, gh, ga = outcome_score()
    rules = tie_rules(E, roff) if roff is not None else (0, False, False, False, None)
    if not allowed(gh, ga, rules):  # MatchSim_SimCpuMatch knockout path
        out = 2
        leg, et, pens, awayg, first = rules
        if not pens:
            while not allowed(gh, ga, rules):
                out, gh, ga = outcome_score()
        if et and out == 2:
            eh = rng.below(3, 0x141332ADC); ea = rng.below(3, 0x141332ADC)
            if eh > ea: out = 0
            elif eh < ea: out = 1
            elif not pens: out = 0; eh += 1
            gh, ga = gh + eh, ga + ea  # the event phase counts extra-time goals too
        if pens and out == 2:
            rng.below(1, 0x141332D6C); rng.below(5, 0x141332D8A)  # MatchSim_Penalties: winner (always home), goals
    goals_events(*event_keys(Th, xh), gh, rng)
    goals_events(*event_keys(Ta, xa), ga, rng)
    for T in (Th, Ta):
        nn = (struct.unpack_from('<I', E, T.t + 0x424)[0] >> 16) & 0x7F
        for k in range(nn):
            ref = struct.unpack_from('<Q', E, T.t + 0x14C + 8 * k)[0]
            if not (E[(ref & 0xFFFF) * 0x17C + 0x14A] & 1):
                rng.below(99, 0x141508866)
    if rng.bad is None and rng.i != len(log): rng.bad = 'used %d of %d draws' % (rng.i, len(log))
    return rng.bad


def main():
    L = open(sys.argv[2], errors='replace').read().splitlines()
    if sys.argv[3].endswith('/'):  # probe 38 style: a directory of edit38_N.bin or edit39_N.bin, one per DAY line in order
        days = [int(re.search(r'day=(\d+)', l).group(1)) for l in L if l.startswith('DAY ')]
        dumps = {}
        for n, d in enumerate(days, 1):
            try: dumps[d] = open((glob.glob(sys.argv[3] + 'edit[0-9][0-9]_%d.bin' % n) or ['none'])[0], 'rb').read()
            except OSError: pass
    else:
        dumps = {75: open(sys.argv[3], 'rb').read(), 76: open(sys.argv[4], 'rb').read()}
    ms, cur, day, cur_day = [], None, None, None
    for i, l in enumerate(L):
        if l.startswith('LU ') and cur is not None and cur['day'] is None:
            cur['day'] = int(re.search(r'day=(\d+)', l).group(1))
        if l.startswith('DAY '):
            cur_day = int(re.search(r'day=(\d+)', l).group(1))
        if l.startswith('M '):
            rec = bytes.fromhex(''.join(L[k].split('  ')[1] for k in (i + 2, i + 3)).replace('-', ' ').replace(' ', ''))
            cur = {'ptr': l.split()[1], 'h': int.from_bytes(rec[0x14:0x18], 'little'), 'a': int.from_bytes(rec[0x18:0x1C], 'little'),
                   'B': [], 'day': cur_day if 'LU ' not in ''.join(L[:1]) and cur_day is not None else None,
                   's': [int(x, 16) for x in L[i + 1].split()[1:5]]}
            ms.append(cur)
        elif l.startswith('B ') and cur is not None:
            b, r = l.split()[1:3]; cur['B'].append((int(b), int(r, 16)))
    global BASE
    BASE = int(next(l for l in L if l.startswith('DUMP ') or l.startswith('DAY ')).split('edit=')[1].split()[0], 16)
    ok = tot = skipped = 0
    for k, m in enumerate(ms[:-1]):
        if not m['B'] or len(m['B']) < 40: continue
        E = dumps.get(m['day'])
        if E is None: continue
        if not (Team(E, m['h']).cpu and Team(E, m['a']).cpu):
            skipped += 1; continue
        bad = sim(E, m['h'], m['a'], m['s'], m['B'], int(m['ptr'], 16) - BASE)
        tot += 1
        tail = bad is not None and bad.startswith('used ') and len(m['B']) > 400  # end-of-day draws of other systems follow
        ok += bad is None or tail
        if bad and not tail and tot - ok <= 6: print('match %08x v %08x: %s' % (m['h'], m['a'], bad))
    print('full matches exact: %d of %d (user-team matches skipped: %d)' % (ok, tot, skipped))


main()
