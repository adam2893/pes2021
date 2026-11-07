# usage: boost39.py <run.log> <probe dir/> [span ...]
# Replays ML_UserClub_ConditionBoost (0x14153E490) for the user's club on top of the condition passes that days38.py
# models, and compares the levels (+0x147 & 7) with the next dump. Read 2026-11-07:
#   per squad player (roster order) that qualifies (dev-phase category 6, or the match is a derby): one Below(bound)
#   at 0x14153ED80; bound and offset come from the phase's boost class (byte table 0x142984F61, stride 0x24) and the
#   bucket +0x140 >> 30 (0 counts as 2); classes 2, 3 and 4 make the player a candidate.
#   cap = min(16, candidates + max(draw + offset)); r = Below(0x7FFFFFFF) at 0x14153EE75;
#   N = 0 without candidates, else min(16, trunc((cap - 2) * r * 2^-31 + 2)).
#   The XI and the squad are shuffled (MSVC std::shuffle, one Next each for i = 1..n-1, at 0x140F19FD5).
#   N splits into min(N, 5) for the XI and the rest for the squad; candidates first, then anyone; +1 if below 4.
import os, struct, sys
argv = sys.argv; sys.argv = argv[:3]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import days38 as D38  # noqa: E402  (reads the log and dumps named in sys.argv)
spans, dumps, step, roster, span_passes = D38.spans, D38.dumps, D38.step, D38.roster, D38.span_passes
CLASS = [0, 0, 0, 0, 0, 0, 2, 3, 0, 0, 3, 0, 3, 3, 2, 4, 2, 3, 4, 4, 0, 0, 3, 0]   # byte at 0x142984F61 + phase*0x24
DEVCAT = [0, 1, 1, 3, 5, 3, 3, 5, 3, 5, 5, 5, 5, 6, 6, 6, 6, 6, 7, 7, 2, 2, 4]     # PlayerDev_Phases byte 0
TRAITS = [[], [0, 2], [1, 2], [], [], [], [], [], [], [], [], [], [], [], [9, 12], [10], [8], [11], [3], [3],
          [1, 2, 5, 13], [1, 2, 14, 6, 15], [7]]                                    # 0x142984F70, != 16


def bound_offset(cls, b):
    if cls == 2: return b, 1.0
    if cls == 3: return {1: (2, 2.0), 2: (3, 2.0), 3: (2, 3.0)}.get(b, (1, 0.0))
    if cls == 4: return 2, 4.0
    return 1, 0.0


def shuffle(a, nexts):
    a = list(a)
    for i in range(1, len(a)):
        r = next(nexts)
        assert not (0xFFFFFFFF // (i + 1) <= r // (i + 1) and 0xFFFFFFFF % (i + 1) != i), 'rejection draw'
        j = r % (i + 1); a[i], a[j] = a[j], a[i]
    return a


def boost(E, team, derby, draws, cond):
    """draws: iterator of (bound, site, value) from the boost's first draw. cond: record index -> level, updated."""
    t = 0xADF4BC + (team & 0x3FFF) * 0x690
    ros = roster(E, team)
    f = 0xC4CA0C + struct.unpack_from('<H', E, t + 0x28C)[0] * 600
    slot = list(E[f + 0x220:f + 0x248])
    xi = [ros[k] for k in range(len(ros)) if k in slot and slot.index(k) < 11]
    cands, best, A10, A14 = [], 0.0, [], []
    for ref in ros:
        p = (ref & 0xFFFF) * 0x17C
        ph = E[p + 0x150]; b = struct.unpack_from('<I', E, p + 0x140)[0] >> 30 or 2
        tr = TRAITS[ph] if 0 < ph < 0x17 else []
        if 10 in tr: A10.append(ref)
        if 14 in tr: A14.append(ref)
        if not ((ph <= 0x16 and DEVCAT[ph] == 6) or derby): continue
        cls = CLASS[ph] if 0 < ph < 0x17 else 0
        bd, off = bound_offset(cls, b)
        bnd, site, v = next(draws); assert (bnd, site) == (bd, 0x14153ED80), (bnd, hex(site), bd)
        best = max(best, v + off)
        if cls in (2, 3, 4): cands.append(ref)
    cap = min(16.0, len(cands) + best)
    bnd, site, r = next(draws); assert site == 0x14153EE75
    n = 0 if not cands else min(16, int((cap - 2.0) * r * 2.0 ** -31 + 2.0))
    assert not A10, 'A10 pick not modelled'
    nexts = (v for b, s, v in draws if s == 0x140F19FD5)
    xs, sq = shuffle(xi, nexts), shuffle(ros, nexts)
    first, rest = (5, n - 5) if n > 5 else (n, 0)
    done = set()
    def raise_(ref):
        c = cond[ref & 0xFFFF]
        if c < 4: cond[ref & 0xFFFF] = c + 1; return True
        return False
    for lst, which, need in ((xs, 'f', True), (sq, 'r', True), (xs, 'f', False), (sq, 'r', False)):
        for ref in lst:
            if (first if which == 'f' else rest) == 0: break
            if need and ref not in cands: continue
            if not need and ref in done: continue
            if raise_(ref):
                if first: first -= 1
                elif rest: rest -= 1
                done.add(ref)
                if need: cands.remove(ref)
    for ref in A14:
        if cond[ref & 0xFFFF] != 4: cond[ref & 0xFFFF] += 1
    return n, len(cands), cap, xi


FIXTURE = None
if __name__ == '__main__':
    if '--fixture' in argv: FIXTURE = argv[argv.index('--fixture') + 1]; argv = argv[:argv.index('--fixture')]
    pick = [int(x) for x in argv[3:]] if len(argv) > 3 else None
    for n, sp in enumerate(spans, 1):
        if n not in dumps or n + 1 not in dumps or (pick and n not in pick): continue
        E, F = dumps[n], dumps[n + 1]
        s, vals = sp['s'], []
        for b, r in sp['d']:
            s = step(s); vals.append((b, r, (s[3] % b) if b else s[3]))
        starts = [i for i, v in enumerate(vals) if v[1] == 0x14153EE75]
        if not starts: continue
        final, report = span_passes(n)
        user = [struct.unpack_from('<I', E, 0xADF4BC + t * 0x690)[0] for t in range(659) if E[0xADF4BC + t * 0x690 + 0x41D] != 0xFF]
        team = user[0]
        # the boost's first draw: back from the Below(0x7FFFFFFF) over the run of 0x14153ED80 draws
        i0 = starts[0]
        while i0 > 0 and vals[i0 - 1][1] == 0x14153ED80: i0 -= 1
        ros = roster(E, team)
        cond = {ref & 0xFFFF: final.get(ref & 0xFFFF, E[(ref & 0xFFFF) * 0x17C + 0x147] & 7) for ref in ros}
        before = dict(cond)
        for derby in (True, False):
            c = dict(before)
            try:
                k, left, cap, xi = boost(E, team, derby, iter(vals[i0:]), c)
            except AssertionError as e:
                print('span', n, 'derby', derby, 'does not fit:', e); continue
            ok = sum(1 for idx, lv in c.items() if (F[idx * 0x17C + 0x147] & 7) == lv)
            raised = sorted(idx for idx in c if c[idx] != before[idx])
            if FIXTURE and k > 0:
                st_ = sp['s']
                for _ in range(i0): st_ = step(st_)
                tt = 0xADF4BC + (team & 0x3FFF) * 0x690
                fm = 0xC4CA0C + struct.unpack_from('<H', E, tt + 0x28C)[0] * 600
                slot = list(E[fm + 0x220:fm + 0x248])
                with open(FIXTURE, 'w') as o:
                    o.write('# ML_UserClub_ConditionBoost replay, probe %s span %d (day %d), from boost39.py. Line 1: generator state (4 words, hex)\n' % (argv[1], n, sp['day']))
                    o.write('# before the boost\'s first draw, and the derby flag. Then one line per roster player in roster order: class (phase class\n'
                            '# byte, 0x142984F61 + phase*0x24), devcat6 (1 if the phase\'s PlayerDev_Phases category is 6), trait10, trait14, bucket\n'
                            '# (+0x140 >> 30), in_xi (formation slot 0..10), level in (after the condition pass), level out (next dump).\n')
                    o.write('state %08x %08x %08x %08x derby %d\n' % (*st_, 1 if derby else 0))
                    for kk, ref in enumerate(ros):
                        pp = (ref & 0xFFFF) * 0x17C; ph = E[pp + 0x150]; tr = TRAITS[ph] if 0 < ph < 0x17 else []
                        o.write('%d %d %d %d %d %d %d %d\n' % (CLASS[ph] if 0 < ph < 0x17 else 0, 1 if ph <= 0x16 and DEVCAT[ph] == 6 else 0,
                                1 if 10 in tr else 0, 1 if 14 in tr else 0, struct.unpack_from('<I', E, pp + 0x140)[0] >> 30,
                                1 if kk in slot and slot.index(kk) < 11 else 0, before[ref & 0xFFFF], F[pp + 0x147] & 7))
                print('wrote', FIXTURE)
            print('span %d day %d team %x derby %s: N %d cap %.1f; raised %d (XI %d); levels equal to next dump %d of %d (pass alone %d)' % (
                n, sp['day'], team, derby, k, cap, len(raised), sum(1 for r in xi if (r & 0xFFFF) in raised), ok, len(c),
                sum(1 for idx, lv in before.items() if (F[idx * 0x17C + 0x147] & 7) == lv)))
