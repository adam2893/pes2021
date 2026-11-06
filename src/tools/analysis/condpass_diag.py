# usage: condpass_diag.py <run38.log> <probe38 dir/> <span n> <match date hex> <team handle hex>
# Probe 38 diagnostic: splits one condition pass into per-player groups by draw site (each player starts with a draw
# at 0x14132F48D; two more draws follow when the branch is taken), walks the teams of the matches on one date in record
# order, and for the given team prints each player's first draw, the branch taken, and the stamina the branch
# needs against the stamina in dump n and dump n+1.
import struct, sys
sys.argv, args = sys.argv[:3], sys.argv[3:]
exec(open(__file__.replace('condpass_diag.py', 'days38.py')).read().rsplit('\nfor n, sp in enumerate(spans, 1):', 1)[0])
n, date, want = int(args[0]), int(args[1], 16), int(args[2], 16)
E, F, sp = dumps[n], dumps[n + 1], spans[n - 1]
s, vals = sp['s'], []
for b, r in sp['d']:
    s = step(s); vals.append((b, r, (s[3] % b) if b else s[3]))
run = [v for v in vals if v[1] in COND]
groups, k = [], 0
while k < len(run):
    g = [run[k]]; k += 1
    while k < len(run) and run[k][1] != 0x14132F48D: g.append(run[k]); k += 1
    groups.append(g)
seq, gi = [], 0
for h in teams_on(E, date):  # the pass walks the teams of the matches on one date, record order
    seq.append((date, h, gi)); gi += len(roster(E, h))
print('pass: %d player groups, %d draws; date %08x expects %d players' % (len(groups), len(run), date, gi))
for d, h, gi in seq:
    if h != want: continue
    print('date %08x team %08x' % (d, h))
    for j, ref in enumerate(roster(E, h)):
        p = (ref & 0xFFFF) * 0x17C
        f28 = struct.unpack_from('<I', E, p + 20)[0] >> 28 & 7
        g = groups[gi + j]
        took = len(g) > 1
        # branch taken iff ((13 - (100 - st) * 0.1) + f28) * 3 <= r1  <=>  st <= 10 * (r1 / 3 - f28 - 13) + 100
        lim = 10 * (g[0][2] / 3.0 - f28 - 13) + 100
        print('  rec %5d r1 %3d f28 %d branch %d  needs stamina %s %.1f  dump%d %3d dump%d %3d  draws %s' % (
            ref & 0xFFFF, g[0][2], f28, took, '<=' if took else '>', lim, n, E[p + 0x146] & 0x7F, n + 1,
            F[p + 0x146] & 0x7F, [v[2] for v in g]))
