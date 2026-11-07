# usage: stops42.py <EditData dump> <run.log>...
# The ML day calendar: blocks of 0x2C4 bytes per day of year, base EditData +0x1603AD0 + 0x10 (block of day 174 at
# +0x1621C10, read from probe 40). Block: header dword, then entries {u16 type, i16 param, u32 date} until type 0x3F.
# Compares days with events of the current year and days with matches against the days the game stopped at
# (MatchSim_RunDay "DAY day=" lines of the probe logs).
import datetime, re, struct, sys
E = open(sys.argv[1], 'rb').read()
S = 0x2C4; BASE = 0x1621C10 - 174 * S
year = struct.unpack_from('<I', E, 0x1642A1C)[0] >> 16
def events(d):
    o = BASE + d * S + 4; out = []
    for k in range((S - 4) // 8):
        ty, pa, dt = struct.unpack_from('<HhI', E, o + 8 * k)
        if ty == 0x3F: break
        out.append((ty, pa, dt))
    return out
def doy(dt): return (datetime.date(dt & 0xFFFF, dt >> 16 & 0xFF, dt >> 24) - datetime.date(dt & 0xFFFF, 1, 1)).days
mdays = set()
for i in range(13000):
    dt = struct.unpack_from('<I', E, 0xE9FF08 + i * 0x254 + 8)[0]
    if dt & 0xFFFF == year:
        try: mdays.add(doy(dt))
        except ValueError: pass
stops = set()
for log in sys.argv[2:]:
    for l in open(log, errors='replace'):
        if l.startswith('DAY '): stops.add(int(re.search(r'day=(\d+)', l).group(1)))
lo, hi = min(stops), max(stops)
print('year', year, 'stops seen', lo, '..', hi)
for d in range(lo, hi + 1):
    ev = [(hex(t), p) for t, p, dt in events(d) if dt & 0xFFFF == year]
    flag = ('STOP' if d in stops else '    ') + (' match' if d in mdays else '      ')
    if ev or d in stops or d in mdays: print(d, flag, ev)
