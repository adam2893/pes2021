# usage: condfixture.py <run.log> <probe dir/> <span n> <match date hex> > fixture.txt
# Writes one ML_Condition_UpdateTeam pass as a self-contained fixture: the xorshift state before its first draw,
# then per team "T <handle>" and per roster player "P <stamina> <field 0x28> <level in the next dump>", then the
# state after its last draw ("E ..."). Uses days38.py's span parsing and model; the pass must be exact there.
import struct, sys
sys.argv, args = sys.argv[:3], sys.argv[3:]
exec(open(__file__.replace('condfixture.py', 'days38.py')).read().rsplit('\nfor n, sp in enumerate(spans, 1):', 1)[0])
n, date = int(args[0]), int(args[1], 16)
E, F, sp = dumps[n], dumps[n + 1], spans[n - 1]
d = list(sp['d'])
for at, site in DROPPED.get(n, ()):
    d.insert(at, (100, site))
s, states, vals = sp['s'], [], []
for b, r in d:
    states.append(s); s = step(s); vals.append((b, r, (s[3] % b) if b else s[3]))
first = next(i for i, v in enumerate(vals) if v[1] == 0x14132F48D)
run = []
for v in vals[first:]:
    if v[1] not in COND: break
    run.append(v)
teams, final = teams_on(E, date), {}
k = update(E, teams, run, 0, final)
assert all((F[i * 0x17C + 0x147] & 7) == c for i, c in final.items()), 'pass not exact'
print('# ML_Condition_UpdateTeam pass, probe span %d, match date %08x: %d players, %d draws' % (n, date, len(final), k))
print('S %08x %08x %08x %08x' % tuple(states[first]))
for h in teams:
    print('T %08x' % h)
    for ref in roster(E, h):
        p = (ref & 0xFFFF) * 0x17C
        print('P %d %d %d' % (E[p + 0x146] & 0x7F, struct.unpack_from('<I', E, p + 20)[0] >> 28 & 7, F[p + 0x147] & 7))
print('E %08x %08x %08x %08x' % tuple(states[first + k]))
