"""Decimal numbers of the match sources against the numbers the original's code loads, bit for bit.

Lists every number that the original never loads although it loads one that differs by less than 3 parts in 10,000: a rounded copy, or a number from
elsewhere that lies close by chance. Files whose numbers are tables or measurements are left out; they have checks of their own.

usage: number_check.py <PES2021.exe> [source folder]
"""
import bisect, collections, glob, os, re, struct, sys

NOT_LOADED = {'body_parts.cpp', 'keeper_move_tables.cpp', 'keeper_move_feet.cpp', 'save_table.cpp', 'save_kick_table.cpp', 'foot_lead.cpp', 'goal_net.cpp', 'body_push.cpp'}
NEAR = 3e-4
LOADS = re.compile(rb'(?:\xf3\x44?\x0f[\x10\x58\x59\x5c\x5d\x5e\x5f]|\x44?\x0f[\x2e\x2f])[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](....)', re.S)   # from an address relative to the instruction
WRITES = re.compile(rb'(?:\xc7[\x00-\x07]|\xc7[\x40-\x47].|\xc7\x44\x24.|\xc7[\x80-\x87]....|[\xb8-\xbf])(....)', re.S)                       # a number in the instruction itself
NUMBER = re.compile(r'(?<![\w.])(\d+\.\d+(?:e-?\d+)?)f')


def as_float(text):
    return struct.unpack('<f', struct.pack('<f', float(text)))[0]


def loaded(exe):
    pe = struct.unpack_from('<I', exe, 0x3c)[0]
    first = pe + 24 + struct.unpack_from('<H', exe, pe + 20)[0]
    base = struct.unpack_from('<Q', exe, pe + 48)[0]
    sections = [struct.unpack_from('<IIII', exe, first + 40 * i + 8) for i in range(struct.unpack_from('<H', exe, pe + 6)[0])]
    _, start, size, at = sections[0]
    code, where = exe[at:at + size], collections.defaultdict(list)
    for m in LOADS.finditer(code):
        target = start + m.end() + struct.unpack('<i', m[1])[0]
        for _, virtual, raw, offset in sections:
            if virtual <= target < virtual + raw - 3:
                where[abs(struct.unpack_from('<f', exe, offset + target - virtual)[0])].append(base + start + m.start())
    for m in WRITES.finditer(code):
        where[abs(struct.unpack('<f', m[1])[0])].append(base + start + m.start())
    return {x: a for x, a in where.items() if 1e-5 < x < 1e7}


def main():
    where = loaded(open(sys.argv[1], 'rb').read())
    known = sorted(where)
    folder = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), '../../game/match')
    places = collections.defaultdict(list)
    for path in sorted(glob.glob(f'{folder}/*.cpp') + glob.glob(f'{folder}/*.h')):
        if os.path.basename(path) not in NOT_LOADED:
            for number, line in enumerate(open(path), 1):
                for m in NUMBER.finditer(line.split('//')[0]):
                    places[m[1]].append(f'{os.path.basename(path)}:{number}')
    found = 0
    for text, at in places.items():
        x = as_float(text)
        near = known[bisect.bisect_left(known, x * (1 - NEAR)):bisect.bisect_right(known, x * (1 + NEAR))]
        if x and x not in where and near:
            best, found = min(near, key=lambda y: abs(y - x)), found + 1
            print(f'{text} in {" ".join(at[:3])}: the original loads {best:.9g} at {" ".join(hex(a) for a in where[best][:3])} ({len(where[best])} places)')
    print(f'{len(places)} numbers, {sum(as_float(t) in where for t in places)} loaded bit for bit, {found} only nearly')


main()
