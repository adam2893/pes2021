# usage: matchsim32.py <run32.log>
# Checks the CPU match outcome and score rules (MatchSim_DrawOutcome / MatchSim_DrawScore) against probe 32:
# from the xorshift state at DrawOutcome entry, the two logged ratings and the logged k, predict the goals and
# compare with the goals in the match record (printed at the next DrawOutcome entry as PREV).
import re, sys


def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]


class Rng:
    def __init__(self, s):
        self.s = list(s)

    def below(self, n):
        self.s = step(self.s)
        return self.s[3] % n if n else 0


def outcome(rng, h, a):  # 0 home, 1 away, 2 draw
    away_strong = h <= a
    d = (a - h if away_strong else h - a) & 0xFF
    p = min(100, (d + 7) * 5)
    u = 35 - 3 * d
    u = 0 if u < 0 else min(u, 100 - p)
    r = rng.below(100)
    if r < p:
        return int(away_strong)
    if r < p + u:
        return int(away_strong) ^ 1
    return 2


def score(rng, res, h, a, k):
    if res == 2:
        g = rng.below(3)
        return g, g
    m = h - a if res == 0 else a - h
    q = int(m / 13)  # C division truncates toward zero
    mx = ((k + 2) * 2 + q) & 0xFF
    mx = mx - 256 if mx > 127 else mx  # char arithmetic
    if mx < 2:
        mx = 2
    w = rng.below(mx + 1)
    if w == 0:
        w = 1
    lo = rng.below(w - 1) if w != 1 else 0
    if w == lo and lo > 0:
        lo -= 1
    return (w, lo) if res == 0 else (lo, w)


def main():
    ev = []  # per DrawOutcome call: dict
    cur = None
    for line in open(sys.argv[1], errors='replace'):
        if line.startswith('OUT '):
            cur = {'m': line.split('m=')[1].strip(), 'r': []}
            ev.append(cur)
        elif line.startswith('S ') and cur is not None and 's' not in cur:
            cur['s'] = [int(x, 16) for x in line.split()[1:5]]
        elif line.startswith('RATING') and cur is not None:
            cur['r'].append(int(line.split('v=')[1]))
        elif line.startswith('K ') and cur is not None:
            cur['k'] = int(line.split()[1])
        elif line.startswith('SK ') and cur is not None:
            cur['sk'] = [int(x, 16) for x in line.split()[1:5]]
        elif line.startswith('PREV ') and ev:
            g = [int(x) for x in line.split('g=')[1].split()]
            ptr = line.split()[1]
            for e in reversed(ev):
                if e['m'].lower().endswith(ptr.lower()[-8:]) and 'g' not in e:
                    e['g'] = tuple(g)
                    break
    ok = tot = 0
    for e in ev:
        if 's' not in e or len(e['r']) != 2 or 'g' not in e:
            continue  # user match (one side rated by MatchSim_UserSideStrength) or no result seen
        h, a = e['r']
        rng = Rng(e['s'])
        res = outcome(rng, h, a)
        state_ok = 'sk' not in e or rng.s == e['sk']
        if res != 2 and 'k' not in e:
            print('NOK m=%s ratings %d-%d: model says a win, but no k was logged (the game drew)' % (e['m'], h, a))
            tot += 1
            continue
        got = score(rng, res, h, a, e.get('k', 0))
        tot += 1
        good = got == e['g'] and state_ok
        ok += good
        if not good:
            print('DIFF m=%s ratings %d-%d k=%s want %s got %s (outcome %d, state at score %s)' % (
                e['m'], h, a, e.get('k'), e['g'], got, res, state_ok))
    print('matches checked %d, exact %d (of %d DrawOutcome calls)' % (tot, ok, len(ev)))


main()
