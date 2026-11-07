# usage: nextstop.py <probe dir/> <run.log> <dump glob prefix>
# For each logged stop (MatchSim_RunDay "DAY day=" line) with a dump, predicts the next stop from that dump's day
# table (EditData +0x16038A8, 0x2C4 per day of year: 280 match-id shorts, match count at +0x230, then event entries
# {u16 type, i16 param, u32 date} until type 0x3F): the next day with matches or with an event of the current year
# whose type is not in IGNORE. Compares with the next logged stop.
import glob, re, struct, sys
D, LOG, PRE = sys.argv[1:4]
IGNORE = {int(x, 16) for x in sys.argv[4:]}
T, S = 0x16038A8, 0x2C4
days = []
for l in open(LOG, errors='replace'):
    if l.startswith('DAY '):
        d = int(re.search(r'day=(\d+)', l).group(1))
        if not days or days[-1] != d: days.append(d)
dumps = {}
for f in glob.glob(D + PRE + '*.bin'):
    with open(f, 'rb') as h: h.seek(0x1642A1C); w = struct.unpack('<I', h.read(4))[0]
    dumps[w & 0xFFFF] = (f, w >> 16)
ok = bad = 0
for a, b in zip(days, days[1:]):
    if a not in dumps or b < a: continue
    E = open(dumps[a][0], 'rb').read(); year = dumps[a][1]
    def stop(d):
        o = T + (d % 366) * S
        if struct.unpack_from('<I', E, o + 0x230)[0] > 0: return 'match'
        for k in range(87):
            ty, pa, dt = struct.unpack_from('<HhI', E, o + 0x234 + 8 * k)
            if ty == 0x3F: break
            if dt & 0xFFFF == year and ty not in IGNORE: return 'event %x' % ty
        return None
    nxt = next((d for d in range(a + 1, a + 60) if stop(d)), None)
    if nxt == b: ok += 1
    else: bad += 1; print('  stop %d: predicted %s (%s), logged %d' % (a, nxt, stop(nxt) if nxt else '-', b))
print('next stop predicted %d of %d' % (ok, ok + bad))
