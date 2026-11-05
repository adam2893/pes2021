# Team strength (Team_ComputeStrength): sum of the 11 largest (rating at registered position + min(field 0x30, 7))
# over the squad, vs club ranking dump rank27.bin (+8 strength). Rosters from an EditData dump. Run from private-reference/.
import struct, sys
dump = sys.argv[1] if len(sys.argv) > 1 else 'probes/edit23.bin'
sys.argv = ['x', '../eFootball-PES-2021/eFootball PES 2021/PES2021.exe', dump, '../tests/behaviour/competition/team_keys_2026-11-05.txt']
g = {}; exec(open('scratch/rating21.py').read().split('keys = {')[0], g)
E = g['E']
rk = open('probes/rank27.bin', 'rb').read(); n = struct.unpack_from('<I', rk, 0x2ee0)[0]
ent = [struct.unpack_from('<IIHH', rk, i * 16) for i in range(n)]
nt = struct.unpack_from('<I', E, 0xd0bcec)[0]
def strength(ti):
    t = 0xadf4bc + ti * 0x690
    c = struct.unpack_from('<H', E, t + 0x426)[0] & 0x7f
    v = []
    for i in range(c):
        idx = struct.unpack_from('<H', E, t + 0x14c + 8 * i)[0]
        p = idx * 0x17c
        v.append((g['player_value'](p) & 0xff) + min((struct.unpack_from('<I', E, p + 24)[0] >> 28) & 7, 7))
    return sum(sorted(v, reverse=True)[:11])
ok = 0; bad = []
for h, r, a, b in ent:
    s = strength(h & 0x3fff)
    if s == a: ok += 1
    else: bad.append((h >> 14, r, a, s))
print('strength match', ok, 'of', n); print(bad[:10])
import zlib
A = zlib.decompress(open('pesdb-bins-all/dt80_100E_x64.cpk__PlayerAssignment.bin', 'rb').read()[16:])
ros = {}
for i in range(len(A) // 16):
    q = struct.unpack_from('<IIII', A, i * 16); ros.setdefault(q[2], []).append(q[1])
pn = struct.unpack_from('<I', E, 0xd0bce8)[0]
moff = {struct.unpack_from('<I', E, i * 0x17c + 0x30)[0]: i * 0x17c for i in range(pn)}
def pval(pid):
    p = moff.get(pid)
    if p is None: return None
    return (g['player_value'](p) & 0xff) + min((struct.unpack_from('<I', E, p + 24)[0] >> 28) & 7, 7)
ok = 0; bad = []
for h, r, a, b in ent:
    v = [x for x in (pval(p) for p in ros.get(h >> 14, [])) if x is not None]
    s = sum(sorted(v, reverse=True)[:11])
    if s == a: ok += 1
    else: bad.append((h >> 14, r, a, s, len(v), len(ros.get(h >> 14, []))))
print('file-roster strength match', ok, 'of', n); print(bad[:10])
sys.path.insert(0, 'scratch'); from msvcsort import msvc_sort
# input order: team records in record order that pass the club filter = the order of the ranking dump's handles?
order = sorted(ent, key=lambda e: e[0] & 0x3fff)  # record index order
arr = [(e[0], e[3]) for e in order]
res = msvc_sort(list(arr), lambda x, y: y[1] < x[1])
rank_model = {h: i + 1 for i, (h, s) in enumerate(res)}
print('rank match (record order input)', sum(1 for h, r, a, b in ent if rank_model[h] == r), 'of', n)
