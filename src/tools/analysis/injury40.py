# usage: injury40.py <run.log> <probe dir/> <dump prefix>
# Player_InjuryCountdown's fatigue roll (read 2026-11-07): for each team without +0x420 & 0x1C000000 (clubs), every
# rostered player with +0x148 == 0 and stamina (+0x146 & 0x7F) < 100 draws Below(100) at 0x14132FEC7; injured when
# r < int((((100 - st) * ((2 - injres) * 0.15 + 0.33) + 0.7) - injured_in_team * 0.2) * days * 0.01) (float32), then
# days out = Below(13) + 7. Compares the number of rolls per span with the log, from the dump at the span's start.
import glob, re, struct, sys
L = open(sys.argv[1], errors='replace').read().splitlines()
spans, cur = [], None
for l in L:
    if l.startswith('DAY '): cur = {'day': int(re.search(r'day=(\d+)', l).group(1)), 'n': 0, 'b13': 0}; spans.append(cur)
    elif cur and l.startswith('B '):
        b, s = l.split()[1:3]
        if s.endswith('14132fec7'): cur['n'] += 1
        if b == '13': cur['b13'] += 1
USER_ONLY = False
MODE = sys.argv[4] if len(sys.argv) > 4 else 'start'  # start | next | min
ok = tot = 0
for n, sp in enumerate(spans, 1):
    f = glob.glob(sys.argv[2] + sys.argv[3] + '_%d.bin' % n)
    if not f: continue
    E = open(f[0], 'rb').read()
    g = glob.glob(sys.argv[2] + sys.argv[3] + '_%d.bin' % (n + 1))
    F = open(g[0], 'rb').read() if g else None
    elig = 0
    for t in range(struct.unpack_from('<I', E, 0xD0BCEC)[0]):
        o = 0xADF4BC + t * 0x690
        if struct.unpack_from('<I', E, o + 0x420)[0] & 0x1C000000: continue
        if USER_ONLY and E[o + 0x41D] == 0xFF: continue
        for k in range(E[o + 0x426] & 0x7F):
            p = (struct.unpack_from('<Q', E, o + 0x14C + 8 * k)[0] & 0xFFFF) * 0x17C
            st = E[p + 0x146] & 0x7F
            if F is not None and MODE == 'next': st = F[p + 0x146] & 0x7F
            if F is not None and MODE == 'min': st = min(st, F[p + 0x146] & 0x7F)
            if E[p + 0x148] == 0 and st < 100: elig += 1
    tot += 1; ok += elig == sp['n']
    print('span %d day %d: logged rolls %d, eligible in the start dump %d%s' % (n, sp['day'], sp['n'], elig, '' if elig == sp['n'] else '  <-'))
print('equal %d of %d' % (ok, tot))
