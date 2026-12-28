#!/usr/bin/env python3
"""Which code of the original runs for a player, by step of the update and kind of action. Whole frames of a match image offline.
usage: frame_trace.py <exe> <image> <ucrtbase.img> <frames> <out.pkl> [<first>-<last>:<type>:<player>:<payload from byte 4, hex>]...
A message is repeated in every frame from <first> to <last>. Output: {(step, kind, 'keeper'|'user'|''): {address of a block: size}}, functions with their first caller, and a line per change of action.
Environment: SAMPLE=<n> traces every n-th frame only, ALL=1 prints the actions of all players, EVERY=<n> and SHOW=<players> set the lines about place and speed, TRACE=-q traces nothing."""
import collections, math, os, pickle, struct, sys, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import MatchFrames, PLAYERS
from unicorn import UC_HOOK_BLOCK, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_RCX, UC_X86_REG_RSP
exe, image, lib, frames, out = sys.argv[1:6]
STEPS = {0x140925750: 'think', 0x1409F1B50: 's40', 0x1409F1640: 'late', 0x1409224D0: 's50', 0x1408BED50: 's98', 0x1409F1BB0: 'anime', 0x1404294C0: 'command'}
NEST = {0x140929A00: 'choice', 0x1409F4DB0: 'message', 0x1406E5FC0: 'action', 0x1406B8340: 'movement', 0x1406F0F70: 'setmotion'}  # parts inside a step, for the player of the step
KEEPERS = (0, 11)
scripts = []
for a in sys.argv[6:]:
    w = a.split(':'); lo, hi = map(int, w[0].split('-'))
    scripts.append((lo, hi, bytes([int(w[1], 16), 0, 0, 0]) + bytes.fromhex(w[3]), int(w[2])))  # <first>-<last>:<type>:<player>:<payload from byte 4>
m = MatchFrames(exe, image, lib)
players = [m.pointer(PLAYERS + 8 * i) for i in range(22)]; of = {p: i for i, p in enumerate(players)}
blocks = collections.defaultdict(dict); first = {}; stack = []; quiet = '-q' in os.environ.get('TRACE', '')
user = {s[3] for s in scripts} | {int(x) for x in os.environ.get('WATCH', '').split(',') if x}
def enter(uc, address, size, name):
    if address in NEST:
        if not stack: return
        _, kind, who = stack[-1][3]; sp = uc.reg_read(UC_X86_REG_RSP); context = name, kind, who
        stack.append((struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0], sp, blocks[context], context)); return
    p = of.get(uc.reg_read(UC_X86_REG_RCX)); sp = uc.reg_read(UC_X86_REG_RSP)
    kind = m.action(p).kind if p is not None else -1
    who = 'keeper' if p in KEEPERS else 'user' if p in user else ''
    stack.append((struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0], sp, blocks[name, kind, who], (name, kind, who)))
def block(uc, address, size, data):
    while stack and address == stack[-1][0] and uc.reg_read(UC_X86_REG_RSP) > stack[-1][1]: stack.pop()  # several at once after a tail jump
    if not stack: return
    top = stack[-1]
    seen = top[2]
    if address not in seen:
        seen[address] = size
        if address not in first: first[address] = (struct.unpack('<Q', bytes(uc.mem_read(uc.reg_read(UC_X86_REG_RSP), 8)))[0], top[3])
def trace(on):  # hooks only in the frames of the sample (env SAMPLE=<n>: every n-th frame)
    global hooks
    if on and not hooks and not quiet:
        hooks = [m.mu.hook_add(UC_HOOK_CODE, enter, n, begin=a, end=a) for a, n in {**STEPS, **NEST}.items()] + [m.mu.hook_add(UC_HOOK_BLOCK, block, begin=0x140001000, end=0x147000000)]
        m.mu.ctl_flush_tb()  # code translated while the hooks were off does not call them
    elif not on:
        for h in hooks: m.mu.hook_del(h)
        hooks = []; stack.clear()
hooks = []; sample = int(os.environ.get('SAMPLE', 1))
place = lambda p: struct.unpack('<3f', m.read(players[p] + 1572, 12)); speed = lambda p: struct.unpack('<3f', m.read(players[p] + 1596, 12))
ball = m.pointer(m.objects()['ballcontrol'] + 32) + 100
was = {}; last = {}; t = time.time()
for f in range(1, int(frames) + 1):
    for lo, hi, text, p in scripts:
        if lo <= f <= hi: m.messages[0] = text
    trace(f % sample == 0 or f == 1)
    stop = m.frame()
    for p in range(22):
        k = m.action(p).kind
        if last.get(p) != k and (last or p in user): last[p] = k; (p in user or os.environ.get('ALL')) and print('frame %d player %d action %d %s' % (f, p, k, tuple(m.action(p))))
        last[p] = k
    for p in sorted(user | {int(x) for x in os.environ.get('SHOW', '').split(',') if x}):
        if f % int(os.environ.get('EVERY', 6)) == 0:
            x = place(p); o = was.get(p, x); n = int(os.environ.get('EVERY', 6)); dx, dz = x[0] - o[0], x[2] - o[2]; was[p] = x
            print('  f%d p%d a%d at %.2f %.2f, %.1f km/h towards %.0f' % (f, p, m.action(p).kind, x[0], x[2], math.hypot(dx, dz) / n * 54 * 3.6, math.degrees(math.atan2(dx, dz))), 'ball %.2f %.2f %.2f' % struct.unpack('<3f', m.read(ball, 12)), 'clip %d' % struct.unpack('<H', m.read(m.pointer(players[p] + 2008) + 2784, 2)), flush=True)
    if stop != 'returned': print('stopped', f, stop); break
pickle.dump((dict(blocks), first, sys.argv), open(out, 'wb'))
if stack: print('left on the stack', [x[3][0] for x in stack])  # must not happen: a return was missed
print('frames', f, 'seconds %.0f' % (time.time() - t), {k: len(v) for k, v in blocks.items()} if len(blocks) < 12 else len(blocks))
