# usage: dev42.py <dump before the switch> <dump after the switch> <fixture out>
# Season-switch development and retirements (probe 42: day 180 -> 181; every other day changes at most 11 players'
# base data). For each rostered player: 'D' row = age, registered position, the 25 ability deltas (Player_GetField
# 0x0E..0x1F, 0x21..0x27 in that order); 'R' row = a retiree whose record now holds a new player: old age, old
# registered position, then the new player's age, registered position and 25 abilities.
import struct, sys
A = open(sys.argv[1], 'rb').read(); B = open(sys.argv[2], 'rb').read()
F = [(4, s) for s in (0, 7, 14, 21)] + [(8, s) for s in (0, 7, 14, 21)] + [(12, s) for s in (0, 7, 14, 21)] + \
    [(16, s) for s in (0, 7, 14, 21)] + [(20, 0)] + [(20, s) for s in (7, 14, 21)] + [(24, s) for s in (0, 7, 14, 21)]
def abil(E, p): return [E[p + 3] & 127] + [(struct.unpack_from('<I', E, p + o)[0] >> s) & 127 for o, s in F]
age = lambda E, p: struct.unpack_from('<I', E, p + 28)[0] & 63
reg = lambda E, p: (struct.unpack_from('<I', E, p + 4)[0] >> 28) & 15
recs = sorted({struct.unpack_from('<Q', A, 0xADF4BC + t * 0x690 + 0x14C + 8 * k)[0] & 0xFFFF
               for t in range(659) for k in range(A[0xADF4BC + t * 0x690 + 0x426] & 0x7F)})
nd = nr = 0
with open(sys.argv[3], 'w') as o:
    o.write('# season-switch development (probe 42 day 180 -> 181), from dev42.py. D age regpos delta x25 | R old_age old_regpos new_age new_regpos ability x25\n'
            '# abilities in Player_GetField order 0x0E..0x1F, 0x21..0x27 (offensive awareness ... stamina); regpos = Player_GetField 0x00.\n')
    for r in recs:
        p = r * 0x17C; a0, a1 = age(A, p), age(B, p)
        if a1 < a0 - 5:
            o.write('R %d %d %d %d %s\n' % (a0, reg(A, p), a1, reg(B, p), ' '.join(map(str, abil(B, p))))); nr += 1
        else:
            o.write('D %d %d %s\n' % (a0, reg(A, p), ' '.join(str(y - x) for x, y in zip(abil(A, p), abil(B, p))))); nd += 1
print('development rows', nd, 'retirement rows', nr)
