# usage: standings40.py <EditData dump>
# League tables from the match records (played matches of one league regulation: +4 bit 30; league rounds carry
# tag 2 in bits 28-29 and the round in bits 16-27),
# points 3/1/0, then goal difference, then goals for. Prints, for the playoff entrants filed on probe 40 days 149
# and 161 (regs 151, 159, 83, 84), their league and position, to find the playoff rule.
import struct, sys, collections
E = open(sys.argv[1], 'rb').read()
M = 0xE9FF08
tables = collections.defaultdict(lambda: collections.defaultdict(lambda: [0, 0, 0, 0]))  # reg -> team -> [pts, gf, ga, played]
for i in range(13000):
    o = M + i * 0x254; w = struct.unpack_from('<I', E, o + 4)[0]
    reg, leg = w & 0xFFFF, w >> 28 & 3
    if not (w >> 30 & 1): continue                       # played (+4 bit 30)
    h, a = struct.unpack_from('<II', E, o + 0x14)
    if h == 0xFFFFFFFF or a == 0xFFFFFFFF: continue
    gh, ga = E[o + 0x1C], E[o + 0x1F]
    for t, f, g in ((h, gh, ga), (a, ga, gh)):
        r = tables[reg][t]; r[1] += f; r[2] += g; r[3] += 1
        r[0] += 3 if f > g else 1 if f == g else 0
def table(reg):
    return sorted(tables[reg].items(), key=lambda kv: (-kv[1][0], -(kv[1][1] - kv[1][2]), -kv[1][1]))
def where(team):
    for reg in tables:
        if team in tables[reg] and len(tables[reg]) >= 8:
            t = table(reg)
            return reg, [k for k, _ in t].index(team) + 1, len(t)
    return None
if __name__ == '__main__':
    # probe 40 playoffs: (league, playoff reg, entrants in filed order)
    for league, po, ents in ((147, 151, [0x1ca01b2, 0x204c1b1]), (79, 83, [0x5ec0f4, 0x41500f2, 0x1b800f3, 0x638104]),
                             (80, 84, [0x420118, 0x5b0111, 0x222c10e, 0x5ac10d]), (122, 159, [0x12b0149, 0x2b8144])):
        order = [k for k, _ in table(league)]
        print('league %d -> playoff %d: entrants at positions %s of %d' % (league, po, [order.index(x) + 1 if x in order else None for x in ents], len(order)))
