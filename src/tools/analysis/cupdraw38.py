# usage: cupdraw38.py <run.log> <probe dir/> <dump prefix> <span> <reg>
# In-season knockout draw after a round's second legs: the round's winners (match-record order) go through
# Random_ShuffleTeams (take element r % remaining, r = Below(remaining) at 0x14152CD70) and fill the next round's
# empty match records in consecutive pairs (first leg home = the earlier pick). Checks the pairs against the next dump.
import struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
LOG, D, PRE, SPAN, REG = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5])
def step(s):
    t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
    return [s[1], s[2], s[3], (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF]
L = open(LOG, errors='replace').read().splitlines()
spans, cur = [], None
for i, l in enumerate(L):
    if l.startswith('DAY '): cur = {'s': [int(x, 16) for x in L[i + 1].split()[1:5]], 'd': []}; spans.append(cur)
    elif cur is not None and l.startswith('B '): b, r = l.split()[1:3]; cur['d'].append((int(b), r))
    elif cur is not None and l.startswith('N '): cur['d'].append((None, l.split()[1]))
sp = spans[SPAN - 1]; s = sp['s']; vals = []
for b, r in sp['d']:
    s = step(s); vals.append((b, r, (s[3] % b) if b else s[3]))
picks = [v[2] for v in vals if v[1].endswith('14152cd70')]
A = open(D + PRE + '_%d.bin' % SPAN, 'rb').read(); B = open(D + PRE + '_%d.bin' % (SPAN + 1), 'rb').read()
date = struct.unpack_from('<I', A, 0x1642A1C)[0]
winners, empty, filled = [], [], []
for i in range(13000):
    o = 0xE9FF08 + i * 0x254; w = struct.unpack_from('<I', B, o + 4)[0]
    if w & 0xFFFF != REG: continue
    h, a = struct.unpack_from('<II', B, o + 0x14)
    ha, aa = struct.unpack_from('<II', A, o + 0x14)
    if ha == 0xFFFFFFFF and h != 0xFFFFFFFF: filled.append((i, h, a))
    if B[o + 0x1C:o + 0x22] != A[o + 0x1C:o + 0x22] and ha != 0xFFFFFFFF:  # ties completed this span (second legs)
        gh = B[o + 0x1C] + B[o + 0x1D]; ga = B[o + 0x1F] + B[o + 0x20]
        q = o - 0x254; fh = B[q + 0x1C] + B[q + 0x1D]; fa = B[q + 0x1F] + B[q + 0x20]  # first leg (record - 1)
        th, ta = gh + fa, ga + fh  # this home side played away in the first leg
        if th != ta: winners.append(h if th > ta else a)
        else: winners.append(h if B[o + 0x1E] > B[o + 0x21] else a)
print('draw values', picks, '| winners (record order)', [hex(x) for x in winners])
lst = list(winners); out = []
for r in picks[:len(lst)]:
    out.append(lst.pop(r % len(lst)))
pairs = [(out[k], out[k + 1]) for k in range(0, len(out), 2)]
got = [(h, a) for i, h, a in filled][::2]
print('model pairs', [(hex(a), hex(b)) for a, b in pairs])
print('dump pairs ', [(hex(a), hex(b)) for a, b in got])
print('equal' if pairs == got else 'DIFFER')
