#!/usr/bin/env python3
"""How much a part of a player's step matters: the original runs a match image offline untouched and with functions switched off (they return at once), and the places
of players and ball are compared in metres, frame by frame. Several sets of functions can be tried one after another. A controller's input can be given to all runs;
input that changes nothing is an error, and so is a function that was never called, because neither would prove anything.
usage: drift.py <exe> <image> <ucrtbase.img> <frames> <set>[/<set>...]|none [first-last:type:controller:payloadhex]...     set: <va>[=<return value>][+<va>...]"""
import collections, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import PLAYERS, MatchFrames
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_RAX, UC_X86_REG_RIP, UC_X86_REG_RSP

if len(sys.argv) < 6: sys.exit(__doc__)
m = MatchFrames(*sys.argv[1:4]); frames = int(sys.argv[4])
sets = [] if sys.argv[5] == 'none' else [[(int(x.split('=')[0], 16), int(x.split('=')[1]) if '=' in x else None) for x in part.split('+')] for part in sys.argv[5].split('/')]
steering = []
for a in sys.argv[6:]:
    span, kind, controller, payload = a.split(':')
    first, last = map(int, span.split('-')); steering.append((first, last, int(controller), struct.pack('<I', int(kind, 16)) + bytes.fromhex(payload)))
players = [m.pointer(PLAYERS + 8 * i) for i in range(22)]; ball = m.pointer(m.objects()['ballcontrol'] + 32); calls = collections.Counter()


def run(cuts, steering):
    calls.clear()

    def skip(uc, address, size, value):
        calls[address] += 1; sp = uc.reg_read(UC_X86_REG_RSP)
        if value is not None: uc.reg_write(UC_X86_REG_RAX, value)
        uc.reg_write(UC_X86_REG_RSP, sp + 8); uc.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0])

    m.rewind(); hooks = [m.mu.hook_add(UC_HOOK_CODE, skip, v, begin=a, end=a) for a, v in cuts]; out = []
    if cuts: m.mu.ctl_flush_tb()
    for f in range(1, frames + 1):
        m.messages.clear()
        for first, last, controller, data in steering:
            if first <= f <= last: m.messages[controller] = data
        if m.frame() != 'returned': break
        out.append(([struct.unpack('<3f', m.read(p + 1572, 12)) for p in players], struct.unpack('<3f', m.read(ball + 100, 12)), [m.action(i)[0] for i in range(22)]))
    for h in hooks: m.mu.hook_del(h)
    if len(out) != frames: sys.exit('stopped after %d of %d frames: %s' % (len(out), frames, ' '.join('%x' % a for a, _ in cuts) or 'nothing switched off'))
    return out


def compare(base, cut):
    """by player: (largest distance in metres, first frame); largest distance of the ball; players with another action"""
    off = lambda a, b: sum((x - y) ** 2 for x, y in zip(a, b)) ** .5
    worst = {i: (max(off(a[0][i], b[0][i]) for a, b in zip(base, cut)), next(f for f, (a, b) in enumerate(zip(base, cut), 1) if a[0][i] != b[0][i])) for i in range(22) if any(a[0][i] != b[0][i] for a, b in zip(base, cut))}
    return worst, max(off(a[1], b[1]) for a, b in zip(base, cut)), [i for i in range(22) if any(a[2][i] != b[2][i] for a, b in zip(base, cut))]


def told(worst, ball, other):
    return 'players off %s | ball %.4f m | other action %s' % (' '.join('%d: %.4f m from frame %d' % (i, *x) for i, x in worst.items()) or 'none', ball, other or 'none')


base = run([], steering)
for i in range(22):
    seen = []
    for a in base:
        if not seen or seen[-1][0] != a[2][i]: seen.append([a[2][i], 0])
        seen[-1][1] += 1
    print('player %d actions (number x frames) %s' % (i, ' '.join('%dx%d' % tuple(x) for x in seen)))
if steering:
    result = compare(run([], []), base); print('steering against none:', told(*result), flush=True)
    if not result[0]: sys.exit('the steering changed nothing: is this the number of a controller?')
for cuts in sets:
    result = compare(base, run(cuts, steering))
    print('off', ' '.join('%x:%d calls' % (a, calls[a]) for a, _ in cuts), '|', told(*result), flush=True)
    if idle := [a for a, _ in cuts if not calls[a]]: sys.exit('never called: ' + ' '.join('%x' % a for a in idle))
