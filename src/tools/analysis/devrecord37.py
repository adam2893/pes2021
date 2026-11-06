# usage: devrecord37.py <exe> <edit37a.bin> <edit37b.bin> <run37.log>
# Model of the player development record (PlayerDev_ComputeRecord 0x1415396D0 with 0x1415399D0): 8 category scores
# from abilities, an age adjustment and skill bonuses; 4 signed bytes (pairs 0/1, 2/3, 4/5, 6/7) written to player
# +0x151..0x154 when ML_PlayerDevelopment_DailySample steps a player. Checked on probe 37's stepped players.
import struct, sys

EXE = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', EXE, 0x3c)[0]; ns = struct.unpack_from('<H', EXE, pe + 6)[0]; oh = struct.unpack_from('<H', EXE, pe + 20)[0]


def off(va):
    for k in range(ns):
        s = pe + 24 + oh + k * 40; vs, vaddr, rs, ro = struct.unpack_from('<IIII', EXE, s + 8)
        if vaddr <= va - 0x140000000 < vaddr + rs: return ro + va - 0x140000000 - vaddr


def f32(x): return struct.unpack('<f', struct.pack('<f', x))[0]


ENT = [struct.unpack_from('<7i', EXE, off(0x1429852A0 + e * 0x1C)) for e in range(29)]
ROWS = {struct.unpack_from('<i', EXE, off(0x1429855D0 + r * 24))[0]: struct.unpack_from('<5f', EXE, off(0x1429855D0 + r * 24) + 4) for r in range(8)}
SKILLS = [struct.unpack_from('<5i', EXE, off(0x142985690 + k * 20)) for k in range(41)]
AB_IDS = struct.unpack_from('<29i', EXE, off(0x142978FD0))
SK_IDS = struct.unpack_from('<41i', EXE, off(0x142979100))
PAIRS = [struct.unpack_from('<2i', EXE, off(0x14297B0C0 + 8 * i)) for i in range(4)]
RANGE = {1: (2.0, 0.0), 2: (7.0, 0.0), 3: (3.0, 0.0)}  # else (99, 40)


def getf(E, p, k):  # Player_GetField subset
    d = lambda i: struct.unpack_from('<I', E, p + 4 * i)[0]
    if k == 0: return d(1) >> 28
    if k == 0xE: return E[p + 3] & 0x7F
    if 0xF <= k <= 0x27 and k != 0x20:
        seq = list(range(0xF, 0x20)) + [0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27]
        n = seq.index(k); return d(1 + n // 4) >> (7 * (n % 4)) & 0x7F
    if k == 0x20: return d(8) >> 20 & 3
    if k == 0x28: return d(5) >> 28 & 7
    if k == 0x29: return d(8) >> 22 & 3
    if k == 0x2C: return E[p + 0x23] & 3
    if k == 0x2D: return d(7) & 0x3F
    if k == 0x30: return d(6) >> 28 & 7
    if 0x40 <= k <= 0x5F: return d(9) >> (k - 0x40) & 1
    if 0x60 <= k <= 0x7F: return d(10) >> (k - 0x60) & 1
    raise KeyError(hex(k))


def c8(x):
    x &= 0xFF
    return x - 256 if x > 127 else x


def scores(E, p):  # 0x1415399D0
    pos = getf(E, p, 0)
    pg = 4 if pos == 0 else 3 if pos <= 3 else 2 if pos <= 8 else 1 if pos <= 12 else 0
    mask = {4: 8, 3: 4, 2: 2, 1: 1}.get(pg, 0)
    coll, tot = [], f32(0.0)
    for e, (fid, typ, a, b, c, dd, m) in enumerate(ENT):
        if pg and not (m & mask): continue
        v = getf(E, p, AB_IDS[fid]) & 0xFF
        hi, lo = RANGE.get(typ, (99.0, 40.0))
        s = f32(f32(100.0 / f32(hi - lo)) * f32(v - lo))
        tot = f32(tot + s)
        coll.append((e, pg, s))
    acc = [0] * 8
    if coll:
        mean = f32(tot / f32(len(coll)))
        for e, pgv, s in coll:
            if not (mean < s or 75.0 <= s): continue
            for j, w in enumerate((8, 7, 6, 5)):
                cat = ENT[e][2 + j]
                if cat >= 8: continue
                fac = ROWS[cat][pgv] if cat in ROWS and pgv < 5 else 1.0
                x = f32(w * fac)
                x = int(x + 0.5) if x >= 0 else int(x - 0.5)
                acc[cat] = min(127, c8(x) + acc[cat])
    age = min(41, max(16, getf(E, p, 0x2D)))
    for cat in (1, 2, 5, 7): acc[cat] = min(127, acc[cat] - c8(age - 16) + 35)
    for cat in (0, 3, 4, 6): acc[cat] = min(127, acc[cat] - c8(41 - age) + 35)
    for sk, ca, aa, cb, ab in SKILLS:
        if getf(E, p, SK_IDS[sk]) == 1:
            if ca < 8: acc[ca] = min(127, acc[ca] + c8(aa))
            if cb < 8: acc[cb] = min(127, acc[cb] + c8(ab))
    return [c8(x) for x in acc]


def record(E, p):  # 0x1415396D0 (param_3 = 0): bytes 1..4
    s = scores(E, p)
    out = [0, 0, 0, 0]
    for u, (a, b) in enumerate(PAIRS):
        if s[a] > s[b]: k = a
        elif s[b] > s[a]: k = b
        else: k = b if getf(E, p, 0x30) > 4 else a
        v = s[k]
        out[u] = max(-100, min(100, -v if k == a else v))
    return out


if __name__ == '__main__':
    A = open(sys.argv[2], 'rb').read(); B = open(sys.argv[3], 'rb').read()
    sys.argv = ['x', sys.argv[4], sys.argv[2], sys.argv[3]]
    import io, contextlib
    g = {'__name__': 'day37', '__file__': __file__.rsplit('/', 1)[0] + '/day37.py'}
    with contextlib.redirect_stdout(io.StringIO()):
        exec(open(__file__.rsplit('/', 1)[0] + '/day37.py').read(), g)
    hits = g['hits']
    ok = 0
    for i in hits:
        p = i * 0x17C
        want = [c8(x) for x in B[p + 0x151:p + 0x155]]
        got = record(A, p)
        ok += want == got
        if want != got and ok < 3: print(i, 'want', want, 'got', got, 'scores', scores(A, p))
    print('development record bytes +0x151..0x154: %d of %d stepped players' % (ok, len(hits)))
