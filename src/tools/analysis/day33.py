# usage: day33.py <run33.log> [match_index]
# Splits probe 33's draw log per CPU match (M lines), checks that the logged draws between consecutive match
# states account for every generator step, and prints one match's draw sequence (bound, caller) compressed.
import re, sys
from collections import Counter


def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]


def parse(path):
    ms, cur, pend_state = [], None, None
    lines = open(path, errors='replace').read().splitlines()
    for i, l in enumerate(lines):
        if l.startswith('M '):
            cur = {'m': l.split()[1], 'draws': [], 'rec': b''}
            ms.append(cur)
            for j in range(i + 2, i + 5):
                w = lines[j].split('  ')
                if len(w) > 1 and '`' in w[0]:
                    cur['rec'] += bytes.fromhex(w[1].replace('-', ' ').replace(' ', ''))
        elif l.startswith('S ') and cur is not None and 's' not in cur:
            cur['s'] = [int(x, 16) for x in l.split()[1:5]]
        elif l.startswith('B ') and cur is not None:
            b, r = l.split()[1:3]
            cur['draws'].append((int(b), int(r, 16)))
        elif l.startswith('N ') and cur is not None:
            cur['draws'].append((None, int(l.split()[1], 16)))
    return ms


def main():
    ms = parse(sys.argv[1])
    ok = bad = 0
    for a, b in zip(ms, ms[1:]):
        s = a['s']
        for _ in a['draws']:
            s = step(s)
        if s == b['s']:
            ok += 1
        else:
            bad += 1
    print('matches', len(ms), 'consecutive state checks: ok', ok, 'gaps', bad)
    print('draws per match:', Counter(len(m['draws']) for m in ms).most_common(8))
    k = int(sys.argv[2]) if len(sys.argv) > 2 else 0
    seq, prev, n = [], None, 0
    for b, r in ms[k]['draws']:
        key = (b, r)
        if key == prev:
            n += 1
        else:
            if prev: seq.append('%s@%x x%d' % (prev[0], prev[1], n))
            prev, n = key, 1
    seq.append('%s@%x x%d' % (prev[0], prev[1], n))
    print('match', k, ms[k]['m'], 'record', ms[k]['rec'][:0x30].hex())
    print('\n'.join(seq))


if __name__ == "__main__":
    main()
