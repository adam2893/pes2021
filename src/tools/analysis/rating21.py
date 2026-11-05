# usage: rating21.py <exe> <edit21.bin> <team_keys.txt> -> team rating key (Team_GetRatingValue type 6) from the dumped EditData, vs captured keys
import struct, sys
d = open(sys.argv[1], 'rb').read(); E = open(sys.argv[2], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; ns = struct.unpack_from('<H', d, pe+6)[0]; oh = struct.unpack_from('<H', d, pe+20)[0]
def off(va):
    for i in range(ns):
        s = pe+24+oh+i*40; vs, vaddr, rs, ro = struct.unpack_from('<IIII', d, s+8)
        if vaddr <= va-0x140000000 < vaddr+rs: return ro+va-0x140000000-vaddr
def ints(va, n): return list(struct.unpack_from(f'<{n}i', d, off(va)))
PAIRS = [tuple(ints(0x14297bd10 + 8*i, 2)) for i in range(0x27)]
POS = ints(0x142b47ad0, 13); SLOTS = ints(0x142b47b10, 23); W = ints(0x142b47b70, 23*13)
B_NAT = ints(0x142b48020, 13); B_NONE = ints(0x142b48058, 13); B_ONE = ints(0x142b48090, 13)
SLOTS22 = ints(0x142b480d0, 22); T130 = ints(0x142b48130, 100)
# Player record getter 0x1414C66C0 (ids 0..0x28)
G = {0: (1, 28, 0xf), 1: (7, 25, 3), 2: (7, 27, 3), 3: (7, 29, 3), 0xd: (8, 18, 3), 0x20: (8, 20, 3), 0x28: (5, 28, 7)}
for k in range(4, 12): G[k] = (8, 2*(k-4), 3)
for n, k in enumerate(list(range(0xf, 0x20)) + [0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27]):
    w, s = 1 + n // 4, 7 * (n % 4); G[k] = (w, s, 0x7f)
def get(p, k):
    if k == 0xc: return struct.unpack_from('<H', E, p + 0x22)[0] & 3
    if k == 0xe: return E[p + 3] & 0x7f
    w, s, m = G[k]; return (struct.unpack_from('<I', E, p + 4*w)[0] >> s) & m
E2060 = {0: 0xc, 1: 9, 2: 10, 3: 0xb, 4: 5, 5: 6, 6: 7, 7: 8, 8: 4, 9: 2, 10: 3, 11: 1}
def val(a, k):
    if k == 0x21: return (a[0x21] + a[0x25]) >> 1
    if k == 0x22: return (a[0x26] + a[0x28] + a[0x27]) // 3
    return a[k] if k < 0x29 else 0xffffffff
def player_value(p):
    a = [-1] * 41
    reg = get(p, 0); a[0] = E2060.get(reg, 0)
    for gid, slot in PAIRS:
        if slot < 0x29: a[slot] = get(p, gid)
    P = E2060.get(reg, 0)
    if P not in POS: return 0x46
    u = POS.index(P); s = 0
    for k, slot in enumerate(SLOTS):
        v = val(a, slot)
        if slot != 0x24: v = 1 if v < 25 else v - 25
        s += W[u + 13*k] * v
    r = (s + 50) // 100
    r += B_NAT[u]  # a[0] == P always here (the key passes the registered position)
    if P != 0xc:
        t = sum(val(a, k) for k in SLOTS22); t3 = t * 100 // 22 + 50
        r = ((T130[t3 // 100] if t3 < 10000 else 0x46) * 40 + 50 + r * 60) // 100
    return max(40, min(0x6d, r))
def team_key(ti):
    t = 0xadf4bc + ti * 0x690
    n = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7f
    vals = []
    for i in range(n):
        pid = struct.unpack_from('<H', E, t + 0x14c + 8*i)[0]
        vals.append(player_value(pid * 0x17c) & 0xff)
    vals = sorted(vals + [0] * (40 - len(vals)), reverse=True)
    q = sum(vals[:11]) // 11
    return 99 if q > 0x62 else max(q, 0x28)
keys = {int(l.split()[1], 16): int(l.split()[2]) for l in open(sys.argv[3]) if l.startswith('KEY')}
nt = struct.unpack_from('<I', E, 0xd0bcec)[0]
ok = bad = 0; diffs = []
for h, k in keys.items():
    ti = h & 0x3fff
    if ti >= nt: continue
    th = struct.unpack_from('<I', E, 0xadf4bc + ti*0x690)[0]
    got = team_key(ti)
    if th != h: diffs.append(('handle', hex(h), hex(th))); continue
    if got == k: ok += 1
    else: bad += 1; diffs.append((hex(h), k, got))
print('match', ok, 'mismatch', bad); print(diffs[:12])
