# usage: lineup35.py <run35.log> <edit33.bin>
# Parses probe 35's auto-lineup captures (LU: team handle and old slot map, LR: new slot map and positions) and
# compares the new starters (slots 0..10) with the dump's stored slot map.
import re, struct, sys

E = open(sys.argv[2], 'rb').read()


def hexbytes(lines, i, n):
    out = b''
    while len(out) < n:
        w = lines[i].split('  ')
        out += bytes.fromhex(w[1].replace('-', ' ').replace(' ', ''))
        i += 1
    return out[:n], i


def parse(path):
    lines = open(path, errors='replace').read().splitlines()
    res, i = [], 0
    while i < len(lines):
        l = lines[i]
        if l.startswith('LU '):
            team = int(re.search(r'team=(\w+)', l).group(1), 16)
            old, i = hexbytes(lines, i + 1, 0x28)
            res.append({'team': team, 'old': old})
            continue
        if l.startswith('LR') and res and 'new' not in res[-1]:
            new, j = hexbytes(lines, i + 1, 0x28)
            pos, i = hexbytes(lines, j, 0x21)
            res[-1]['new'], res[-1]['pos'] = new, pos
            continue
        i += 1
    return [r for r in res if 'new' in r]


if __name__ == '__main__':
    rs = parse(sys.argv[1])
    same_old = same_dump = 0
    for r in rs:
        t = 0xADF4BC + (r['team'] & 0x3FFF) * 0x690
        f = 0xC4CA0C + struct.unpack_from('<H', E, t + 0x28C)[0] * 600
        dump = E[f + 0x220:f + 0x220 + 40]
        same_dump += r['old'] == dump
        same_old += set(r['new'][:11]) == set(r['old'][:11])
    print('lineups', len(rs), '| old map equals dump', same_dump, '| starters unchanged by auto-select', same_old)
    r = rs[0]
    print('example team %08x' % r['team'])
    print(' old', list(r['old'][:18]))
    print(' new', list(r['new'][:18]))
    print(' pos', list(r['pos'][:11]))
