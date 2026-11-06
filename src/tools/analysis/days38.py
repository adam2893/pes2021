# usage: days38.py <run38.log> <probe38 dir/>
# Probe 38: replays every span between two MatchSim_RunDay dumps from the logged state (Below and Next steps) and
# checks the daily condition passes (ML_Condition_UpdateTeam): each pass's team list (home and away of the matches
# dated on one day, record order) must account for its first draws exactly, and the last pass per player must give
# the condition level in the next dump.
import re, struct, sys
from collections import Counter

L = open(sys.argv[1], errors='replace').read().splitlines()
D = sys.argv[2]


def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]


spans, cur = [], None
for i, l in enumerate(L):
    if l.startswith('DAY '):
        cur = {'day': int(re.search(r'day=(\d+)', l).group(1)), 's': [int(x, 16) for x in L[i + 1].split()[1:5]], 'd': []}
        spans.append(cur)
    elif cur is None: continue
    elif l.startswith('B '):
        b, r = l.split()[1:3]; cur['d'].append((int(b), int(r, 16)))
    elif l.startswith('N '):
        cur['d'].append((None, int(l.split()[1], 16)))
dumps = {}
for n, sp in enumerate(spans, 1):
    try: dumps[n] = open(D + 'edit38_%d.bin' % n, 'rb').read()
    except OSError: pass

COND = (0x14132F48D, 0x14132F50A, 0x14132F531, 0x14132F55B)


def roster(E, h):
    t = 0xADF4BC + (h & 0x3FFF) * 0x690
    if h == 0xFFFFFFFF or (h & 0x3FFF) >= 659 or struct.unpack_from('<I', E, t)[0] != h: return []
    n = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7F
    return [struct.unpack_from('<Q', E, t + 0x14C + 8 * k)[0] for k in range(n)]


def teams_on(E, date):
    out = []
    for i in range(13000):
        o = 0xE9FF08 + i * 0x254
        if struct.unpack_from('<I', E, o + 8)[0] == date:
            out += [struct.unpack_from('<I', E, o + 0x14)[0], struct.unpack_from('<I', E, o + 0x18)[0]]
    return out


def update(E, teams, draws, i, final):
    for h in teams:
        up = down = 0
        for ref in roster(E, h):
            p = (ref & 0xFFFF) * 0x17C
            f28 = struct.unpack_from('<I', E, p + 20)[0] >> 28 & 7
            stam = E[p + 0x146] & 0x7F
            r1 = draws[i][2]; i += 1
            if ((13.0 - (100 - stam) * 0.1) + f28) * 3.0 <= r1:
                r2, r3 = draws[i][2], draws[i + 1][2]; i += 2
                thr = max(0, stam - 20)
                if r2 < 0x41: c = 3 if r3 < thr else 1
                elif r3 < thr:
                    if up < 3: c = 4; up += 1
                    else: c = 3
                elif down > 2: c = 1
                else: c = 0; down += 1
            else:
                c = 2
            final[ref & 0xFFFF] = c
    return i


for n, sp in enumerate(spans, 1):
    if n not in dumps or n + 1 not in dumps: continue
    E, F = dumps[n], dumps[n + 1]
    s, vals = sp['s'], []
    for b, r in sp['d']:
        s = step(s); vals.append((b, r, (s[3] % b) if b else s[3]))
    # condition passes = maximal runs of condition-site draws
    runs, cur_run = [], None
    for v in vals:
        if v[1] in COND:
            if cur_run is None: cur_run = []; runs.append(cur_run)
            cur_run.append(v)
        else:
            cur_run = None
    dates = Counter(struct.unpack_from('<I', E, 0xE9FF08 + i * 0x254 + 8)[0] for i in range(13000))
    final, report = {}, []
    for run in runs:
        first = sum(1 for v in run if v[1] == 0x14132F48D)
        cands = [d for d in sorted(dates) if sum(len(roster(E, t)) for t in teams_on(E, d)) == first]
        used = None
        for d in cands:
            tmp = {}
            try:
                k = update(E, teams_on(E, d), run, 0, tmp)
            except IndexError:
                continue
            if k == len(run):
                final.update(tmp); used = d; break
        if used is None:  # several days back to back: try runs of consecutive dated days in order
            ds = sorted(d for d in dates if teams_on(E, d))
            for a in range(len(ds)):
                k, tmp, seq = 0, {}, []
                for d in ds[a:]:
                    try:
                        k = update(E, teams_on(E, d), run, k, tmp)
                    except IndexError:
                        break
                    seq.append(d)
                    if k == len(run):
                        break
                if k == len(run):
                    final.update(tmp); used = '+'.join('%08x' % d for d in seq); break
            report.append('%d players -> %s' % (first, used or 'NO DATE'))
            continue
        report.append('%d players -> %s' % (first, '%08x' % used if used else 'NO DATE'))
    same = sum(1 for idx, c in final.items() if (F[idx * 0x17C + 0x147] & 7) == c)
    print('span day %d -> next dump: %d condition passes [%s]; levels equal to next dump %d of %d' % (
        sp['day'], len(runs), ', '.join(report), same, len(final)))
