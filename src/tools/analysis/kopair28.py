# usage: kopair28.py <run28.log>
# Offline model of the knockout pairing 0x14159D700 (Track B). Replays each KOPRE (four drawer vectors: A = V0,
# B = V1, C = V2 copy of A, D = V3 slots) and compares the KO output list (C[i], D[i] pairs).
# Entry: handle, group (-1 none), country word (+8), league word (+0xA), count (+0xC).
import re, sys
INV = 0xFFFFFFFF


def conflict(x, y):  # same group, else same league (or same country when x has no league)
    if x['g'] != INV and y['g'] != INV and x['g'] == y['g']:
        return True
    if x['lg'] == 0xFFFF and x['c'] == 0xFFFF:
        return False
    if y['lg'] == 0xFFFF and y['c'] == 0xFFFF:
        return False
    return x['lg'] == y['lg'] if x['lg'] != 0xFFFF else x['c'] == y['c']


def count_sort(a, b):  # 0x14159E9C0
    for x in a:
        x['n'] = sum(1 for y in b if conflict(x, y))
    for i in range(len(a)):
        for j in range(i + 1, len(a)):
            if a[i]['n'] > a[j]['n']:
                a[i], a[j] = a[j], a[i]


def blank():
    return {'h': INV, 'g': INV, 'c': 0xFFFF, 'lg': 0xFFFF, 'n': 0}


def pair(A, B):
    C = [dict(x) for x in A]
    D = [blank() for _ in C]
    for _ in range(len(A)):
        count_sort(A, B)
        count_sort(B, A)
        b = B[-1]
        h = INV
        for k in range(len(A) - 1, -1, -1):
            if not conflict(b, A[k]):
                h = A[k]['h']
                A[k] = A[-1]
                A.pop()
                break
        if h == INV:  # re-pair an earlier tie
            for p, c in enumerate(C):
                if h != INV:
                    break
                if c['h'] == INV or conflict(b, c):
                    continue
                for r in range(len(C)):
                    if r == p or D[r]['h'] != INV or conflict(D[p], C[r]):
                        continue
                    D[r] = dict(D[p])
                    D[p] = blank()
                    A[:] = [x for x in A if x['h'] != C[r]['h']]
                    h = c['h']
                    break
        if h == INV:  # forced: first free slot
            for r in range(len(D)):
                if D[r]['h'] == INV:
                    h = C[r]['h']
                    A[:] = [x for x in A if x['h'] != h]
                    break
        p = next(i for i, c in enumerate(C) if c['h'] == h)
        assert D[p]['h'] == INV
        D[p] = dict(b)
        B.pop()
    return [v for i in range(len(C)) for v in (C[i]['h'], D[i]['h'])]


def main():
    lines = open(sys.argv[1], errors='replace').read().splitlines()
    i, ok, tot = 0, 0, 0
    while i < len(lines):
        m = re.match(r'KOPRE reg=(\d+)', lines[i])
        if not m:
            i += 1
            continue
        reg, vecs, i = int(m.group(1)), [], i + 1
        while len(vecs) < 4:
            mm = re.match(r'KOV\d n=(\d+)', lines[i])
            i += 1
            if not mm:
                continue
            v = []
            while len(v) < int(mm.group(1)):
                w = lines[i].split()
                i += 1
                if len(w) == 5 and '`' in w[0]:
                    h, g, cw = (int(x, 16) for x in w[1:4])
                    v.append({'h': h, 'g': g, 'c': cw & 0xFFFF, 'lg': cw >> 16, 'n': 0})
            vecs.append(v)
        while not lines[i].startswith('KO reg='):
            i += 1
        n = int(re.search(r'n=(\d+)', lines[i]).group(1))
        out, i = [], i + 1
        while len(out) < n:
            w = lines[i].split()
            i += 1
            if w and '`' in w[0]:
                out += [int(x, 16) for x in w[1:]]
        got = pair(vecs[0], vecs[1])
        tot += 1
        ok += got == out
        print(f'reg {reg}: {"match" if got == out else "DIFF"}')
        if got != out:
            print(' want', ' '.join('%08x' % x for x in out))
            print(' got ', ' '.join('%08x' % x for x in got))
    print(f'{ok} of {tot}')




def replay24(log28, cap24):
    # Keys by team id from the probe 28 drawer vectors; probe 24 inputs are (runner-up, winner) per group, then the
    # reg 6 UCL thirds (first 4 to A, last 4 to B, group -1). Probe 24 clubs absent from probe 28 are reported.
    keys = {}
    for l in open(log28, errors='replace'):
        w = l.split()
        if len(w) == 5 and '`' in w[0] and len(w[3]) == 8 and (w[3].endswith('ffff') or w[3].startswith('ffff')):
            keys[int(w[1], 16) >> 14] = int(w[3], 16)
    cap = {}
    for l in open(cap24):
        w = l.split()
        if w and w[0] in ('KOIN', 'KOOUT'):
            cap[(w[0], int(w[1]))] = [int(x, 16) for x in w[2:]]
    for reg in (4, 6):
        inp, want = cap[('KOIN', reg)], cap[('KOOUT', reg)]
        miss = [h for h in inp if h >> 14 not in keys]
        if miss:
            print(f'reg {reg}: no key for', ' '.join('%08x' % h for h in miss))
            continue
        e = lambda h, g: {'h': h, 'g': g, 'c': keys[h >> 14] & 0xFFFF, 'lg': keys[h >> 14] >> 16, 'n': 0}
        ng = 8 if reg == 4 else 12
        A = [e(inp[2 * g + 1], g) for g in range(ng)] + [e(h, INV) for h in inp[2 * ng:2 * ng + 4]]
        B = [e(inp[2 * g], g) for g in range(ng)] + [e(h, INV) for h in inp[2 * ng + 4:]]
        got = pair(A, B)
        print(f'probe 24 reg {reg}:', 'match' if got == want else 'DIFF')


main()
if len(sys.argv) > 2:
    replay24(sys.argv[1], sys.argv[2])
