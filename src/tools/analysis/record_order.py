# usage: record_order.py <CompetitionEntry.txt> <teams.txt> <team_raw.bin> <edit.bin>
# Model of the ML team-record order (clubs, records 0..554) from game files, checked against an EditData dump.
# CompetitionEntry.txt: "team row comp slot" (pesdb dump); teams.txt: "file_index id country name" (team_list.cpp);
# team_raw.bin: decoded Team.bin records (team_raw.cpp), category = bit 636 width 3.
import struct, sys
ent_p, teams_p, raw_p, edit_p = sys.argv[1:5]
NOT_ML = {140, 2469, 2696, 2703, 2704, 65831, 65846, 69630, 70709, 70931}
entries = [tuple(int(x) for x in l.split()[:4]) for l in open(ent_p) if l.strip()]
name, cat = {}, {}
for l in open(teams_p):
    i, tid, c, nm = l.rstrip('\n').split(' ', 3)
    name[int(tid)] = nm.encode()
R = open(raw_p, 'rb').read()
for i in range(len(R) // 1532):
    r = R[i * 1532:(i + 1) * 1532]
    cat[struct.unpack_from('<I', r, 8)[0]] = (int.from_bytes(r[79:82], 'little') >> 4) & 7  # bit 636
# League lists: competitions in this order, each in slot order.
LISTS = [9, 10, 11, 12, 13, 14, 21, 22, 39, 40, 41, 23, 66, 67, 68, 69, 111, 114, 117, 119, 122, 125, 137, 128, 139, 90]
order, seen = [], set()
def add(t):
    if t not in seen and t not in NOT_ML and t in name:
        seen.add(t)
        order.append(t)
def comp(c, by_slot=True):
    es = [e for e in entries if e[2] == c]
    for e in (sorted(es, key=lambda e: e[3]) if by_slot else es):
        add(e[0])
for c in LISTS:
    comp(c)
n_league = len(order)
for t in sorted((t for t in name if cat[t] == 2), key=lambda t: name[t]):
    add(t)
comp(5)
for t in sorted((t for t in name if cat[t] == 6), key=lambda t: name[t]):
    add(t)
comp(8, by_slot=False)
for t in sorted((t for t in name if cat[t] == 7), key=lambda t: name[t]):
    add(t)
E = open(edit_p, 'rb').read()
dump = [struct.unpack_from('<I', E, 0xADF4BC + i * 0x690)[0] >> 14 for i in range(659)]
same = sum(1 for i in range(min(len(order), 555)) if order[i] == dump[i])
print('league part', n_league, 'model clubs', len(order), 'equal positions in 0..554:', same)
for i in range(555):
    if i >= len(order) or order[i] != dump[i]:
        print('first diff at', i, 'model', order[i] if i < len(order) else None, 'dump', dump[i])
        break
