# usage: morale38.py <run.log> <probe dir/> <dump prefix>
# 0x141321110 (ML_PostMatch_MoralePass, formerly misnamed ML_UserTeam_MonthPass; read 2026-11-07): for today's matches
# (day table +0x16038A8), each side that is a club (team +0x420 & 0x1C000000 clear) and not the user club walks the
# 17 lineup entries of the match record (+0x24 + side * 0x110, 16 bytes each: player ref at +0, flags at +0xC). Entry
# with a player: flag bit 22 set -> Below(100) < 20 = morale +1; clear and the player available -> Below(100) < 30
# = morale -1. Counts the draws from the next dump's match records and compares with the log (site 0x141321A65).
import glob, re, struct, sys
L = open(sys.argv[1], errors='replace').read().splitlines()
spans, cur = [], None
for l in L:
    if l.startswith('DAY '): cur = {'day': int(re.search(r'day=(\d+)', l).group(1)), 'n': 0}; spans.append(cur)
    elif cur and l.startswith('B ') and l.split()[2].endswith('141321a65'): cur['n'] += 1
ok = tot = 0
for n, sp in enumerate(spans, 1):
    fa = glob.glob(sys.argv[2] + sys.argv[3] + '_%d.bin' % n); fb = glob.glob(sys.argv[2] + sys.argv[3] + '_%d.bin' % (n + 1))
    if not fa or not fb: continue
    E = open(fa[0], 'rb').read(); F = open(fb[0], 'rb').read()
    day = sp['day']; o = 0x16038A8 + day * 0x2C4
    ids = [x for x in struct.unpack_from('<280h', F, o) if x != -1][:struct.unpack_from('<I', F, o + 0x230)[0]]
    user = {struct.unpack_from('<I', F, 0xADF4BC + t * 0x690)[0] for t in range(659) if F[0xADF4BC + t * 0x690 + 0x41D] != 0xFF}
    model = 0
    for mid in ids:
        m = 0xE9FF08 + mid * 0x254
        for side in (0, 1):
            h = struct.unpack_from('<I', F, m + 0x14 + 4 * side)[0]
            if (h & 0x3FFF) >= 659 or h in user: continue
            if struct.unpack_from('<I', F, 0xADF4BC + (h & 0x3FFF) * 0x690 + 0x420)[0] & 0x1C000000: continue
            for k in range(17):
                e = m + 0x24 + (side * 17 + k) * 0x10
                ref = struct.unpack_from('<Q', F, e)[0]
                if ref >> 32 == 0: continue
                fl = struct.unpack_from('<I', F, e + 0xC)[0]
                rec = ref & 0xFFFF
                if fl >> 22 & 1 or F[rec * 0x17C + 0x148] == 0: model += 1
    tot += 1; ok += model == sp['n']
    print('span %d day %d: logged %d, model %d%s' % (n, day, sp['n'], model, '' if model == sp['n'] else '  <-'))
print('equal %d of %d' % (ok, tot))
