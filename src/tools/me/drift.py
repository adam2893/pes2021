#!/usr/bin/env python3
"""How much a part of a player's step matters: the original runs a match image offline untouched and with functions switched off (they return at once), and the places
of players and ball are compared in metres, frame by frame. Input for a steered player can be given to both runs.
usage: drift.py <exe> <image> <ucrtbase.img> <frames> <va>[=<return value>][+<va>...] [first-last:type:player:payloadhex]..."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import PLAYERS, MatchFrames
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_RAX, UC_X86_REG_RIP, UC_X86_REG_RSP

if len(sys.argv) < 6: sys.exit(__doc__)
m = MatchFrames(*sys.argv[1:4]); frames = int(sys.argv[4])
cuts = [(int(x.split('=')[0], 16), int(x.split('=')[1]) if '=' in x else None) for x in sys.argv[5].split('+')]
messages = []
for a in sys.argv[6:]:
    span, kind, player, payload = a.split(':')
    first, last = map(int, span.split('-')); messages.append((first, last, int(player), struct.pack('<I', int(kind, 16)) + bytes.fromhex(payload)))
players = [m.pointer(PLAYERS + 8 * i) for i in range(22)]; ball = m.pointer(m.objects()['ballcontrol'] + 32)

def run(cuts):
    def skip(uc, address, size, value):
        sp = uc.reg_read(UC_X86_REG_RSP)
        if value is not None: uc.reg_write(UC_X86_REG_RAX, value)
        uc.reg_write(UC_X86_REG_RSP, sp + 8); uc.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0])
    m.rewind(); hooks = [m.mu.hook_add(UC_HOOK_CODE, skip, v, begin=a, end=a) for a, v in cuts]; out = []
    if cuts: m.mu.ctl_flush_tb()
    for f in range(1, frames + 1):
        m.messages.clear()
        for first, last, player, data in messages:
            if first <= f <= last: m.messages[player] = data
        if m.frame() != 'returned': break
        out.append(([struct.unpack('<3f', m.read(p + 1572, 12)) for p in players], struct.unpack('<3f', m.read(ball + 100, 12)), [m.action(i)[0] for i in range(22)]))
    for h in hooks: m.mu.hook_del(h)
    return out

base, cut = run([]), run(cuts); off = lambda a, b: sum((x - y) ** 2 for x, y in zip(a, b)) ** .5
print('frames', len(base), len(cut), 'cut', sys.argv[5])
first = {}
for f, (a, b) in enumerate(zip(base, cut), 1):
    for i in range(22):
        if a[0][i] != b[0][i]: first.setdefault(i, f)
    if f % 10 == 0 or f == len(base):
        d = [off(x, y) for x, y in zip(a[0], b[0])]; worst = max(range(22), key=d.__getitem__)
        print('frame %3d players that differ %2d, largest %.4f m (player %d, first at %s), over 1 cm %d, ball %.4f m, other action %s' % (f, sum(x > 0 for x in d), d[worst], worst, first.get(worst), sum(x > .01 for x in d), off(a[1], b[1]), [i for i in range(22) if a[2][i] != b[2][i]]))
print('first difference by player', first)
