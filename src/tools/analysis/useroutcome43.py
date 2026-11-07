# usage: useroutcome43.py <PES2021.exe> <run43.log> <probe43 dir/>
# MatchSim_DrawOutcome on the user club's matches (probe 43 logs the generator state at its entry). The outcome draw
# is the function's only draw: r = Below(100). CPU side: Team_GetRatingValue type 6. User side (read 2026-11-07,
# MatchSim_UserSideStrength 0x141331120): max(0, trunc(R - (80 - E) / 3 - (90 - avg lineup stamina) / 20 - k)),
# R = type-6 rating, E = an engine evaluation (80 when absent), k = MatchSim_FormationGoalBonus. In ML (kind 9) a
# side with team +0x41D == 0 adds a coach bonus (+10 for trait 8, +20 for trait 9 of its formation +0x251 player's
# phase) to the win threshold, signed for that side. For each user match: the r drawn, the result, and the range of
# user strengths that give the logged result, for E = 80.
import glob, os, re, struct, sys
import numpy as np  # before the analysis dir joins sys.path (its dis.py shadows the stdlib one)
EXEP, LOG, DIR = sys.argv[1:4]
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
sys.argv = [sys.argv[0], EXEP, LOG]
exec(open(here + '/lineup36.py').read().split('\ndef run():')[0])
src = open(here + '/matchday36.py').read()
exec(src[src.index('class Team:'):src.index('\ndef squad(')])
exec(src[src.index('def formation_k('):src.index('\ndef event_keys(')])
def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]
dumps = {}
for f in glob.glob(DIR + 'edit43_*.bin'):
    with open(f, 'rb') as h: h.seek(0x1642A1C); dumps[struct.unpack('<I', h.read(4))[0] & 0xFFFF] = f
L = open(LOG, errors='replace').read().splitlines()
base = None; day = None; rows = []
for i, l in enumerate(L):
    if l.startswith('DAY '):
        day = int(re.search(r'day=(\d+)', l).group(1)); base = int(re.search(r'edit=([0-9a-f]+)', l).group(1), 16)
    elif l.startswith('DO ') and L[i + 1].startswith('S '):
        rows.append((day, (int(l.split()[2], 16) - base - 0xE9FF08) // 0x254, [int(x, 16) for x in L[i + 1].split()[1:5]]))
def outcome_of(F, o):
    h, a = F[o + 0x1C], F[o + 0x1F]
    return 0 if h > a else 1 if a > h else 2
cache = {}
def get(d):
    if d not in cache: cache.clear(); cache[d] = open(dumps[d], 'rb').read()
    return cache[d]
days = sorted(dumps)
out = []
for d, rec, S in rows:
    if d not in dumps: continue
    nxt = next((x for x in days if x > d), None)
    if nxt is None: continue
    E = get(d); o = 0xE9FF08 + rec * 0x254
    hh, ha = struct.unpack_from('<II', E, o + 0x14)
    th, ta = Team(E, hh), Team(E, ha)
    if th.cpu and ta.cpu: continue
    r = step(S)[3] % 100
    F = open(dumps[nxt], 'rb').read()
    res = outcome_of(F, o)
    user_home = not th.cpu
    U, C = (th, ta) if user_home else (ta, th)
    R = U.rating(); Rc = C.rating(); k = formation_k(U)
    xi = [U.roster[k2] for k2 in E[U.f + 0x220:U.f + 0x220 + 11] if k2 < U.n]
    st = [E[(x & 0xFFFF) * 0x17C + 0x146] & 0x7F for x in xi]; avg = sum(st) / max(1, len(st))
    # coach bonus: formation +0x251 player phase traits 8/9 (table 0x142984F64 + phase * 0x24, 3 ints)
    cap = E[U.f + 0x251]
    ph = E[(U.roster[cap] & 0xFFFF) * 0x17C + 0x150] if cap < U.n else 0
    tr = list(struct.unpack_from('<3i', EXE, off(0x142984F64 + ph * 0x24))) if 0 < ph < 0x17 else []
    bonus = 20 if 9 in tr else 10 if 8 in tr else 0
    ok = []
    for us in range(0, 100):
        hr, ar = (us, Rc) if user_home else (Rc, us)
        away_stronger = hr <= ar; dd = abs(hr - ar) & 0xFF
        user_idx = 0 if user_home else 1
        bon = bonus if (1 if away_stronger else 0) == user_idx else -bonus  # MatchSim_DrawOutcome: -bonus when the
        p = min(100, (dd + 7) * 5) + bon                                       # stronger flag differs from the side
        up = 35 - 3 * dd
        up = 0 if up < 0 else min(up, 100 - p)
        o_ = (1 if away_stronger else 0) if r < p else ((0 if away_stronger else 1) if r < p + up else 2)
        if o_ == res: ok.append(us)
    Eset = [Ev for Ev in range(0, 101) if max(0, int(R - (80 - Ev) / 3 - (90 - avg) / 20 - k)) in ok]
    model = max(0, int(R - (90 - avg) / 20 - k))
    out.append((Eset, d, rec, 'home' if user_home else 'away', R, Rc, k, round(avg, 1), bonus, r, res, model, (min(ok), max(ok)) if ok else None, model in ok, [x for x in range(70, 100) if x not in ok]))
for x in out: print(x[1:], 'E in', (x[0][0], x[0][-1]) if x[0] else None, len(x[0]))
print('user matches', len(out), 'model (E=80) consistent', sum(1 for x in out if x[-2]))


# scan every byte of each match day's dump for a value inside that match's E set on all matches
cand = None
for x in out:
    Eset, d = x[0], x[1]
    a = np.frombuffer(open(dumps[d], 'rb').read(), np.uint8)
    m = np.isin(a, np.array(Eset, np.uint8))
    cand = m if cand is None else cand & m
idx = np.nonzero(cand)[0]
print('bytes consistent with every match:', len(idx))
T0 = 0xADF4BC; ut = [t for t in range(659) if open(dumps[out[0][1]], 'rb').read()[T0 + t * 0x690 + 0x41D] != 0xFF][0]
print('in the user team record:', [hex(i - T0 - ut * 0x690) for i in idx if T0 + ut * 0x690 <= i < T0 + (ut + 1) * 0x690][:20])
print('first outside the player and team tables:', [hex(i) for i in idx if i >= 0x1600000][:40])
