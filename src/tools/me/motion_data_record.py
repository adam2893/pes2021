#!/usr/bin/env python3
"""What the original's readers of the animation tables return for every clip, written down for tests/game/motion_data_test.cpp. Runs the functions inside a match image
(match_frames.py). Research tool.
usage: motion_data_record.py <exe> <image> <ucrtbase.img> <out>"""
import collections, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import MatchFrames
from pesemu import STACK, STACK_SIZE
from unicorn.x86_const import UC_X86_REG_XMM2

if len(sys.argv) != 5: sys.exit(__doc__)
m = MatchFrames(*sys.argv[1:4]); m.track = False
info, tables, blends = (m.pointer(a) for a in (0x1436F23C0, 0x1436F2378, 0x1436F25C0))
OUT = STACK + 0x4000; CLIPS = 4389; rows = bytearray(); count = collections.Counter()
SPEED = 1.07

def ask(kind, address, clip, index=0, mirrored=0, sub=0, form='i', speed=SPEED):
    """form: i integer, b byte, f float result; v vector through a pointer; g six margins; s speed as third argument"""
    m.mu.reg_write(UC_X86_REG_XMM2, int.from_bytes(struct.pack('<f', speed), 'little'))
    order = {'i': (clip, index), 'b': (clip, index), 'f': (clip, index), 's': (clip, 0, index, sub), 'v': (OUT, clip, index, sub), 'm': (clip, mirrored, index, sub), 'M': (clip, mirrored, index, sub), 'g': (clip, mirrored, OUT, index), 'S': (clip, index, sub), 'c': (clip, sub)}[form]
    if form in 'vg': m.write(OUT, bytes(24))
    r = m.call(address, info, *order, max_insns=100000)
    if not r.ok: sys.exit('%x stopped: %s' % (address, r.stop))
    out = struct.unpack('<6I', m.read(OUT, 24)) if form in 'vg' else (r.xmm0 & 0xFFFFFFFF if form in 'fMS' else r.rax & (0xFF if form == 'b' else 0xFFFFFFFF), 0, 0, 0, 0, 0)
    for part in range(2 if form == 'g' else 1): rows.extend(struct.pack('<HHBBH3If', kind + part, clip, index, mirrored | sub << 1, 0, *out[3 * part:3 * part + 3], speed)); count[kind + part] += 1
    return out[0]

for clip in range(CLIPS + 1):
    for speed in (0.0, 0.9, SPEED): ask(1, 0x1406AF620, clip, form='s', speed=speed)
    ask(2, 0x1406AF6D0, clip, form='v'); ask(3, 0x1406AFDD0, clip, form='v'); ask(4, 0x1406B0F30, clip, form='b'); ask(5, 0x1406B2080, clip, form='b')
    n = ask(6, 0x1406B0250, clip, form='c')
    for i in range(n if clip in (3650, 3964) else n + 1):
        for k, a, f in ((7, 0x1406B02B0, 's'), (30, 0x1406B03D0, 's'), (8, 0x1406AFF90, 'v'), (9, 0x1406B0540, 'v'), (10, 0x1406B05E0, 'v'), (11, 0x1406B0680, 'v'), (12, 0x1406B0720, 'S'), (13, 0x1406B0A60, 's'), (14, 0x1406B0B60, 'v'), (15, 0x1406B0DD0, 's')): ask(k, a, clip, i, form=f)
        for mirrored in (0, 1): ask(16, 0x1406B00D0, clip, i, mirrored, form='M'); ask(17, 0x1406B0180, clip, i, mirrored, form='m'); ask(18, 0x1406B0C00, clip, i, mirrored, form='g')
    n = ask(6, 0x1406B0250, clip, sub=1, form='c') if clip not in (3650, 3964) else 0
    for i in range(n): ask(7, 0x1406B02B0, clip, i, sub=1, form='s'); ask(30, 0x1406B03D0, clip, i, sub=1, form='s'); ask(8, 0x1406AFF90, clip, i, sub=1, form='v'); ask(10, 0x1406B05E0, clip, i, sub=1, form='v'); ask(16, 0x1406B00D0, clip, i, sub=1, form='M')
    counted = lambda table: ask(20 + table, 0x1406AFBC0, clip, table, form='b')
    for i in range(counted(4) + 1): ask(40, 0x1406B11E0, clip, i, form='s'); ask(41, 0x1406B10D0, clip, i, form='s')
    for i in range(counted(5) + 1): ask(42, 0x1406AF8E0, clip, i, form='s'); ask(43, 0x1406AF9A0, clip, i, form='v'); ask(44, 0x1406AFA00, clip, i, form='S')
    for i in range(counted(6) + 1): ask(45, 0x1406B1C70, clip, i, form='M'); ask(45, 0x1406B1C70, clip, i, 1, form='M'); ask(46, 0x1406B1F00, clip, i, form='s'); ask(47, 0x1406B1D00, clip, i, form='s')
    for i in range(counted(9) + 1): ask(48, 0x1406AFE20, clip, i, form='i'); ask(49, 0x1406AFE70, clip, i, form='s')
    for i in range(counted(7) + 1): ask(50, 0x1406AFCF0, clip, i, form='i'); ask(51, 0x1406AFBF0, clip, i, form='i')
    if clip % 1000 == 0: print(clip, len(rows), flush=True)

cells = m.read(m.pointer(tables), 3 * 3045 * 18); dribbles = m.read(m.pointer(tables + 32), 48672 + 56 * 24899); sets = bytearray()
for i in range(95):
    at = m.pointer(blends) + 16 * i; n = struct.unpack('<h', m.read(at, 2))[0]; sets += struct.pack('<I', n) + bytes(m.read(m.pointer(at + 8), 12 * n))
with open(sys.argv[4], 'wb') as f:
    for part in (rows, cells, dribbles, sets): f.write(struct.pack('<Q', len(part)) + bytes(part))
print('rows by kind', dict(count), 'rate', struct.unpack('<f', m.read(0x14351AE54, 4))[0])
