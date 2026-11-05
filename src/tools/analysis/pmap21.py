# usage: pmap21.py <Player.bin (WESYS)> <edit21.bin> -> for each in-memory getter field, the Player.bin bit field (bit, width, add) equal for all matched players
import struct, sys, zlib
raw = open(sys.argv[1], 'rb').read(); P = zlib.decompress(raw[16:]); E = open(sys.argv[2], 'rb').read()
n = len(P) // 312; print('Player.bin records', n)
recs = {}
for i in range(n):
    r = P[i*312:(i+1)*312]; recs[struct.unpack_from('<I', r, 8)[0]] = int.from_bytes(r, 'little')
G = {0: (1, 28, 0xf), 1: (7, 25, 3), 2: (7, 27, 3), 3: (7, 29, 3), 0xd: (8, 18, 3), 0x20: (8, 20, 3), 0x28: (5, 28, 7)}
for k in range(4, 12): G[k] = (8, 2*(k-4), 3)
for m, k in enumerate(list(range(0xf, 0x20)) + [0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27]): G[k] = (1 + m // 4, 7 * (m % 4), 0x7f)
def get(p, k):
    if k == 0xc: return struct.unpack_from('<H', E, p + 0x22)[0] & 3
    if k == 0xe: return E[p + 3] & 0x7f
    w, s, m = G[k]; return (struct.unpack_from('<I', E, p + 4*w)[0] >> s) & m
np_ = struct.unpack_from('<I', E, 0xd0bce8)[0]
# which memory index holds which player id? try index == id
ids = [i for i in sorted(recs) if i * 0x17c + 0x17c <= 0xadf4bc][:4000]
# candidate fields: every (bit, width, add) for widths 2..7 over bits 64..2496 is too many; use the community list
cands = [(b, 6, 40) for b in (263,269,275,281,288,294,300,306,312,320,326,332,338,344,352,358,364,370,376,384,390,396,402,416,250)] + \
        [(b, 2, 0) for b in (318,350,414,456,460,464,466,468,470,472,474,476,478)] + [(434, 4, 0), (438, 3, 0)]
names = {263:'LowPass',269:'GKClearing',275:'DefAware',281:'BallControl',288:'Heading',294:'Jump',300:'GKReach',306:'Speed',312:'BallWinning',320:'GKReflexes',326:'GKAware',332:'Curl',338:'Stamina',344:'Accel',352:'Dribbling',358:'KickPower',364:'GKCatching',370:'OffAware',376:'Balance',384:'Aggression',390:'PhysContact',396:'Finishing',402:'LoftedPass',416:'TightPoss',250:'PlaceKick',318:'LB',350:'GK',414:'DMF',456:'CMF',460:'RMF',464:'AMF',466:'LMF',468:'CB',470:'CF',472:'LWF',474:'RB',476:'RWF',478:'SS',434:'RegPos',438:'Form'}
for k in sorted(G) + [0xc, 0xe]:
    hits = []
    for b, w, add in cands:
        if all(((recs[i] >> b) & ((1 << w) - 1)) + add == get(i * 0x17c, k) for i in ids): hits.append(names[b])
    print(hex(k), hits)
print('--- fingerprint match')
AB = (263,269,275,281,288,294,300,306,312,320,326,332,338,344,352,358,364,370,376,384,390,396,402,416)
fp = {}
for pid, r in recs.items(): fp.setdefault(tuple(sorted(((r >> b) & 63) + 40 for b in AB)), []).append(pid)
MK = list(range(0xf, 0x20)) + [0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27]
pairs = []
for i in range(0, np_ if np_ * 0x17c <= len(E) else 0, 1):
    v = sorted(get(i * 0x17c, k) for k in MK)
    # memory has 23 7-bit fields; Player.bin 24 six-bit abilities: try every single drop
    for drop in set(sorted(((recs[0] >> 0) & 0,)) ):
        pass
    pairs.append((i, v))
# count how many memory fingerprints (23 values) are a sub-multiset of a Player.bin fingerprint (24 values)
from collections import Counter
idx = {}
for f, pids in fp.items():
    for j in range(24):
        idx.setdefault(f[:j] + f[j+1:], []).extend(pids)
hits = [(i, idx.get(tuple(v))) for i, v in pairs[:3000]]
good = [(i, p) for i, p in hits if p and len(p) == 1]
print('memory records checked', len(hits), 'unique matches', len(good)); print(good[:10])
print('--- direct look')
t = 0xadf4bc + 0 * 0x690
for e in range(3):
    ent = struct.unpack_from('<Q', E, t + 0x14c + 8*e)[0]; pid = ent & 0xffff
    mem = [get(pid * 0x17c, k) for k in MK]
    print('entry', hex(ent), 'pid', pid, 'mem abilities', mem, 'regpos', get(pid*0x17c, 0))
    if pid in recs:
        r = recs[pid]; print('   Player.bin id', pid, [((r >> b) & 63) + 40 for b in AB], 'regpos', (r >> 434) & 15)
print('--- via roster ids')
nt = struct.unpack_from('<I', E, 0xd0bcec)[0]; m = {}
for ti in range(nt):
    t = 0xadf4bc + ti * 0x690; c = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7f
    for e in range(c):
        ent = struct.unpack_from('<Q', E, t + 0x14c + 8*e)[0]; m[ent & 0xffff] = ent >> 32
print('indices', len(m), 'ids in Player.bin', sum(1 for v in m.values() if v in recs))
ids2 = [(i, pid) for i, pid in m.items() if pid in recs][:5000]
for k in sorted(G) + [0xc, 0xe]:
    hits = [names[b] for b, w, add in cands if all(((recs[pid] >> b) & ((1 << w) - 1)) + add == get(i * 0x17c, k) for i, pid in ids2)]
    print(hex(k), hits)
