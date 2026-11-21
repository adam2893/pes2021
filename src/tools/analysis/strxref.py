#!/usr/bin/env python3
"""Find a string (ascii and utf-16) in the pinned exe and the RIP-relative instructions that reference it.
usage: strxref.py <exe> <text> [<text> ...]"""
import struct, sys, re
X = sys.argv[1]
d = open(X, 'rb').read()
pe = struct.unpack_from('<I', d, 0x3C)[0]; ns = struct.unpack_from('<H', d, pe + 6)[0]; so = pe + 24 + struct.unpack_from('<H', d, pe + 20)[0]
secs = [struct.unpack_from('<8sIIIIIIHHI', d, so + 40 * i) for i in range(ns)]
B = 0x140000000
def off2va(o):
    for s in secs:
        if s[4] <= o < s[4] + s[3]: return B + s[2] + o - s[4]
for t in sys.argv[2:]:
    targets = []
    for pat in (t.encode(), t.encode('utf-16-le')):
        for m in re.finditer(re.escape(pat), d):
            o = m.start()
            # back up to the start of the string
            st = o
            step = 1 if pat == t.encode() else 2
            while st >= step and d[st - step] != 0 and d[st - step] >= 0x20: st -= step
            targets.append((off2va(st), off2va(o), d[st:st + 120].split(b'\0\0')[0] if step == 2 else d[st:st + 120].split(b'\0')[0]))
    for sva, ova, s in sorted(set(targets)):
        print('string', hex(sva), hex(ova), s)
        for sec in secs:
            if not sec[9] & 0x20000000: continue  # executable sections only
            base, raw, n = B + sec[2], sec[4], sec[3]
            blob = d[raw:raw + n]
            for want in {sva, ova}:
                for i in range(0, n - 4):
                    disp = struct.unpack_from('<i', blob, i)[0]
                    # assume the disp32 ends the instruction (lea/mov reg, [rip+disp])
                    if base + i + 4 + disp == want and i >= 3 and blob[i - 2] in (0x8D, 0x8B):
                        print('  ref', hex(base + i - 3), sec[0].rstrip(b'\0').decode(), blob[i - 3:i + 4].hex())
