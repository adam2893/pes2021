# usage: kofixture.py <run28.log> <edit23.bin> <knockout_run24.txt> <out.txt>
# Writes the knockout pairing fixture: per draw the two drawer lists (A = group winners then the first 4 extra
# clubs, B = runners-up then the last 4) with group, country and league words, and the stored output.
# Probe 28: words as logged by the drawer. Probe 24: league word = league regulation id via the probe 28 key map
# (0x100 + key when unmapped; equality is all the drawer uses), country from Team.bin for clubs without a league.
import struct, sys
sys.argv, args = ['x'], sys.argv
src = open(__file__.replace('kofixture.py', 'kopair28.py')).read().split('\n\nmain()\n')[0]
exec(src)
log28, edit23, cap24, out = args[1:5]
ed = open(edit23, 'rb').read()
league = {}
for i in range(300):
    o = 0xC12E9C + i * 0x314
    rid = struct.unpack_from('<h', ed, o)[0]
    if rid in (0, -1):
        break
    typ = struct.unpack_from('<I', ed, o + 0x308)[0] >> 23 & 0x3F
    if typ < 16 and (0xF9C2 >> (typ & 0x1F)) & 1:
        cnt = struct.unpack_from('<H', ed, o + 0x30A)[0] & 0x7F
        key = struct.unpack_from('<I', ed, o + 0x30C)[0] >> 7 & 0x3F
        for h in struct.unpack_from('<%dI' % cnt, ed, o + 0x170):
            league.setdefault(h >> 14, key)
country = {127: 0xD2, 128: 0xD2, 133: 0xD3, 134: 0xEF, 1232: 0xEF}  # Team.bin (team_country.cpp)
lines = open(log28, errors='replace').read().splitlines()
draws, keymap, i = [], {}, 0
while i < len(lines):
    if not lines[i].startswith('KOPRE reg='):
        i += 1
        continue
    reg, vecs, i = int(lines[i].split('=')[1].split()[0]), [], i + 1
    while len(vecs) < 2:
        if lines[i].startswith('KOV'):
            n, v, i = int(lines[i].split('=')[1]), [], i + 1
            while len(v) < n:
                w = lines[i].split()
                i += 1
                if len(w) == 5 and '`' in w[0]:
                    h, g, cw = (int(x, 16) for x in w[1:4])
                    v.append((h, g, cw & 0xFFFF, cw >> 16))
                    if cw >> 16 != 0xFFFF and h >> 14 in league:
                        keymap[league[h >> 14]] = cw >> 16
            vecs.append(v)
        else:
            i += 1
    while not lines[i].startswith('KO reg='):
        i += 1
    n, o, i = int(lines[i].split('n=')[1]), [], i + 1
    while len(o) < n:
        w = lines[i].split()
        i += 1
        if w and '`' in w[0]:
            o += [int(x, 16) for x in w[1:]]
    draws.append(('28', reg, vecs[0], vecs[1], o))
cap = {}
for l in open(cap24):
    w = l.split()
    if w and w[0] in ('KOIN', 'KOOUT'):
        cap[(w[0], int(w[1]))] = [int(x, 16) for x in w[2:]]
def ent(h, g):
    t = h >> 14
    if t in league:
        return (h, g, 0xFFFF, keymap.get(league[t], 0x100 + league[t]))
    return (h, g, country[t], 0xFFFF)
for reg, ng in ((4, 8), (6, 12)):
    inp = cap[('KOIN', reg)]
    A = [ent(inp[2 * g + 1], g) for g in range(ng)] + [ent(h, INV) for h in inp[2 * ng:2 * ng + 4]]
    B = [ent(inp[2 * g], g) for g in range(ng)] + [ent(h, INV) for h in inp[2 * ng + 4:]]
    draws.append(('24', reg, A, B, cap[('KOOUT', reg)]))
with open(out, 'w') as f:
    f.write('# Knockout pairing (0x14159D700) inputs and outputs, written by src/tools/analysis/kofixture.py.\n'
            '# DRAW probe reg; A/B lines: handle group country league (hex; group ffffffff = none); OUT: stored list.\n')
    for p, reg, A, B, o in draws:
        f.write(f'DRAW {p} {reg}\n')
        for tag, v in (('A', A), ('B', B)):
            for h, g, c, lg in v:
                f.write(f'{tag} {h:08x} {g:08x} {c:04x} {lg:04x}\n')
        f.write('OUT ' + ' '.join('%08x' % x for x in o) + '\n')
print(len(draws), 'draws; key map', {k: hex(v) for k, v in sorted(keymap.items())})
