#!/usr/bin/env python3
"""Read-only: direct E8 callers (containing .pdata function) of each given VA. usage: direct_callers.py <exe> <va> ..."""
import struct, sys, bisect
X = sys.argv[1]
d = open(X, 'rb').read()
pe = struct.unpack_from('<I', d, 0x3C)[0]; ns = struct.unpack_from('<H', d, pe + 6)[0]; oh = struct.unpack_from('<H', d, pe + 20)[0]
secs = [struct.unpack_from('<8sIIIIIIHHI', d, pe + 24 + oh + 40 * i) for i in range(ns)]
B = 0x140000000
def off(va):
    r = va - B
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]) and r - s[2] < s[3]: return s[4] + r - s[2]
er, es = struct.unpack_from('<II', d, pe + 24 + 0x70 + 24)
o = off(B + er)
funcs = sorted((B + struct.unpack_from('<I', d, o + 12 * i)[0], B + struct.unpack_from('<I', d, o + 12 * i + 4)[0]) for i in range(es // 12))
starts = [f[0] for f in funcs]
want = {int(a, 16): [] for a in sys.argv[2:]}
for s in secs:
    if not s[9] & 0x20000000: continue
    base, raw, n = B + s[2], s[4], s[3]; blob = d[raw:raw + n]; i = blob.find(b'\xe8')
    while i != -1 and i + 5 <= n:
        t = base + i + 5 + struct.unpack_from('<i', blob, i + 1)[0]
        if t in want:
            k = bisect.bisect_right(starts, base + i) - 1
            want[t].append((hex(base + i), hex(funcs[k][0]) if k >= 0 else '?'))
        i = blob.find(b'\xe8', i + 1)
for t, v in want.items(): print(hex(t), v)
