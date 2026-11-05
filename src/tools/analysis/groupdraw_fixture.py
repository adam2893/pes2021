# usage: groupdraw_fixture.py <capture> <rank.bin> <edit.bin> <out> [reg=holder,champ,...]
# Writes a self-contained replay fixture for the C++ group draw: per draw GROUPS, STATE at the first Random_Percent99
# draw, PRIORITY (pot-1 order, reg 3), HOLDER (reg 3), TEAM handle rank country league nation, IN list, EXPECT list.
import sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
import groupdraw27 as G

cap, data = G.parse(sys.argv[1]), G.Data(sys.argv[2], sys.argv[3])
pri = {}
for a in sys.argv[5:]:
    reg, hs = a.split('=')
    hs = [int(x, 16) for x in hs.split(',')]
    pri[int(reg)] = [hs[0]] + sorted(hs[1:], key=lambda h: G.COUNTRY_ORDER.index(data.country(h)))
out = ['# Continental group draw replay fixture (probe 27, built by src/tools/analysis/groupdraw_fixture.py).',
       '# TEAM handle rank country league: rank = club ranking, country = team record +0x418 (-1 if a league key is used),',
       '# league = association key from the first league regulation listing the club (-1 if none), nation = team record +0x418.']
for dr in cap:
    px = [s for c, s in dr['X'] if c.endswith('41545682')]
    reg = dr['reg']
    out.append('DRAW %d' % reg)
    out.append('GROUPS %d' % G.ngroups_of(data, reg))
    out.append('STATE ' + ' '.join('%08x' % w for w in px[0]))
    out.append('DRAWS %d' % len(px))
    if reg in pri:
        out.append('PRIORITY ' + ' '.join('%08x' % h for h in pri[reg]))
        out.append('HOLDER %08x' % pri[reg][0])
    for h in dr['IN']:
        c, lk = data.key(h)
        out.append('TEAM %08x %d %d %d %d' % (h, data.rank.get(h, 0xFFFFFFFF), c, lk, data.country(h)))
    out.append('IN ' + ' '.join('%08x' % h for h in dr['IN']))
    out.append('EXPECT ' + ' '.join('%08x' % h for h in dr['OUT']))
open(sys.argv[4], 'w').write('\n'.join(out) + '\n')
print('wrote', sys.argv[4])
