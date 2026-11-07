# usage: weekly40.py <run40.log> <probe40 dir/>
# Replays the bounds of the weekly young-player event roll (0x1412DDC40, draws at 0x1412DE165) from the dump before
# each span: teams in record order (count at EditData +0xD0BCEC), skipping teams whose +0x420 & 0x1C000000 is set or
# whose +0x41C & 0x7F is 0x7B; roster entries up to +0x424 >> 16 & 0x7F; players with +0x148 == 0. Table 0x1428C3A80
# (age, in XI, percent): first entry with the player's age and XI flag; age < 15 -> 0.2. percent >= 100 -> event,
# no draw; 0.01 <= percent < 100 -> Below(int(100 / percent * 100)); smaller -> nothing. Compares with the logged bounds.
import glob, re, struct, sys
SKIP_USER = True  # FUN_1412DC6C0 compares with the user's team (kind 3)
TABLE = [(15, 1, 0.2), (15, 0, 0.01), (16, 1, 0.2), (16, 0, 0.01), (17, 1, 0.2), (17, 0, 0.01), (18, 1, 0.2), (18, 0, 0.01),
         (19, 1, 0.15), (19, 0, 0.01), (20, 1, 0.15), (20, 0, 0.0), (21, 1, 0.15), (21, 0, 0.0), (22, 1, 0.15), (22, 0, 0.0),
         (23, 1, 0.1), (23, 0, 0.0), (24, 1, 0.1), (24, 0, 0.0), (25, 1, 0.1), (25, 0, 0.0)]

f32 = lambda x: struct.unpack('<f', struct.pack('<f', x))[0]
L = open(sys.argv[1], errors='replace').read().splitlines()
spans, cur = [], None
for l in L:
    if l.startswith('DAY '): cur = []; spans.append(cur)
    elif cur is not None and l.startswith('B ') and l.split()[2].endswith('1412de165'): cur.append(int(l.split()[1]))
def bounds(E):
    out = []
    for t in range(struct.unpack_from('<I', E, 0xD0BCEC)[0]):
        o = 0xADF4BC + t * 0x690
        if struct.unpack_from('<I', E, o + 0x420)[0] & 0x1C000000 or E[o + 0x41C] & 0x7F == 0x7B: continue
        if SKIP_USER and E[o + 0x41D] != 0xFF: continue
        fm = 0xC4CA0C + struct.unpack_from('<H', E, o + 0x28C)[0] * 600; slot = list(E[fm + 0x220:fm + 0x248])
        for k in range(struct.unpack_from('<I', E, o + 0x424)[0] >> 16 & 0x7F):
            p = (struct.unpack_from('<Q', E, o + 0x14C + 8 * k)[0] & 0xFFFF) * 0x17C
            if E[p + 0x148] != 0: continue
            age = struct.unpack_from('<I', E, p + 28)[0] & 63; xi = 1 if k in slot and slot.index(k) < 11 else 0
            pct = None
            for a, x, v in TABLE:
                if a == age and x == xi: pct = f32(v); break
                if a != age and age < 15: pct = f32(0.2); break
            if pct is None or pct < f32(0.01): continue
            if pct >= 100: continue
            out.append(int(f32(f32(100.0 / pct) * 100.0)))
    return out
for n, sp in enumerate(spans, 1):
    if not sp: continue
    f = glob.glob(sys.argv[2] + 'edit40_%d.bin' % n); g = glob.glob(sys.argv[2] + 'edit40_%d.bin' % (n + 1))
    if not f: continue
    b = bounds(open(f[0], 'rb').read())
    if g and sp != b:
        b2 = bounds(open(g[0], 'rb').read())
        if b2 == sp: b = b2; print('  span %d fits with the next dump\'s state' % n)
    k = len(sp) // len(b) if b else 0
    same = all(sp[i] == b[i % len(b)] for i in range(len(sp))) if b and len(sp) % len(b) == 0 else False
    first = next((i for i in range(min(len(sp), len(b))) if sp[i] != b[i]), None)
    print('span %d: logged %d draws, model %d per week, weeks %s, bounds equal %s, first difference %s' % (n, len(sp), len(b), k, same, first))
