# usage: days38.py <run38.log> <probe38 dir/>
# Probe 38: replays every span between two MatchSim_RunDay dumps from the logged state (Below and Next steps) and
# checks the daily condition passes (ML_Condition_UpdateTeam): each pass's team list (home and away of the matches
# dated on one day, record order) must account for its first draws exactly, and the last pass per player must give
# the condition level in the next dump.
import glob, os, re, struct, sys
from collections import Counter

L = open(sys.argv[1], errors='replace').read().splitlines()
D = sys.argv[2]
# Draw lines a log lost (a missed breakpoint hit): (log file name, span) -> [(index in the span's draw list, site)].
# Probe 38 span 3: player 6618 of the day-79 condition pass has r2 at 0x14132F50A but no r3 line, and every branch
# after it fits only with one more draw there.
DROPPED = {('run38.log', 3): [(22034, 0x14132F531)]}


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
    try: dumps[n] = open((glob.glob(D + 'edit[0-9][0-9]_%d.bin' % n) or [D + 'none'])[0], 'rb').read()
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


def span_passes(n):
    """Models span n's condition passes: (record index -> level after the last pass, per-pass report)."""
    sp = spans[n - 1]
    E, F = dumps[n], dumps[n + 1]
    # The user's club (team +0x41D != 0xFF) is the only one whose stamina moves between matches; its pass reads
    # stamina after Player_RecoverStamina for the days up to the pass. shortcut: recovers over the whole span to
    # the next dump (probe 38 span 3 fits 2 or 3 days), upgrade when the pass day is logged.
    days = struct.unpack_from('<I', F, 0x1642A1C)[0] - struct.unpack_from('<I', E, 0x1642A1C)[0]
    E = bytearray(E)
    for t in range(struct.unpack_from('<I', E, 0xD0BCEC)[0]):
        if E[0xADF4BC + t * 0x690 + 0x41D] == 0xFF: continue
        for ref in roster(E, struct.unpack_from('<I', E, 0xADF4BC + t * 0x690)[0]):
            p = (ref & 0xFFFF) * 0x17C
            st, f27 = E[p + 0x146] & 0x7F, struct.unpack_from('<I', E, p + 24)[0] >> 21 & 0x7F
            E[p + 0x146] = (E[p + 0x146] & 0x80) | min(100, max(st, 30) + (max(f27, 60) // 15 + 1) * days)
    s, vals = sp['s'], []
    d = list(sp['d'])
    for at, site in DROPPED.get((os.path.basename(sys.argv[1]), n), ()):
        d.insert(at, (100, site))
    for b, r in d:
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
        # Several dates can hold as many players as the pass (the probe 40 summer's national-team days are all
        # 64 x 23), and a wrong date can still consume every draw, so rank each date by the levels it gives. A
        # match played earlier in the span changes its squads' stamina before the pass (probe 40 day 156: every
        # player of the 64 squads drops by 19 to 25), so each date is also tried with those squads' stamina read
        # from the next dump. shortcut: assumes no later match in the span changes that stamina again.
        best = None
        for d in cands:
            G = bytearray(E)
            for h in teams_on(E, d):
                for ref in roster(E, h):
                    p = (ref & 0xFFFF) * 0x17C; G[p + 0x146] = F[p + 0x146]
            for S in (E, G):
                tmp = {}
                try:
                    k = update(S, teams_on(E, d), run, 0, tmp)
                except IndexError:
                    continue
                ok = sum(1 for idx, c in tmp.items() if (F[idx * 0x17C + 0x147] & 7) == c)
                if k == len(run) and (best is None or ok > best[0]):
                    best = (ok, d, tmp)
        if best:
            final.update(best[2]); used = best[1]
        if used is None:  # one day whose pass ends before the run does; the tail is reported, not modelled
            for d in sorted(dates, key=lambda d: -sum(len(roster(E, t)) for t in teams_on(E, d))):
                if not teams_on(E, d) or sum(len(roster(E, t)) for t in teams_on(E, d)) > first: continue
                tmp = {}
                try:
                    k = update(E, teams_on(E, d), run, 0, tmp)
                except IndexError:
                    continue
                if all((F[idx * 0x17C + 0x147] & 7) == c for idx, c in tmp.items()):
                    final.update(tmp); used = d; break
            if used is not None:
                report.append('%d players -> %08x, then %d draws not modelled' % (first, used, len(run) - k))
                continue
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
    return final, report


if __name__ == '__main__':
    for n, sp in enumerate(spans, 1):
        if n not in dumps or n + 1 not in dumps: continue
        final, report = span_passes(n); F = dumps[n + 1]
        same = sum(1 for idx, c in final.items() if (F[idx * 0x17C + 0x147] & 7) == c)
        print('span day %d -> next dump: %d condition passes [%s]; levels equal to next dump %d of %d' % (
            sp['day'], len(report), ', '.join(report), same, len(final)))
