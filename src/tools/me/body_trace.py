#!/usr/bin/env python3
"""Lets the original compute frames from a memory image and writes what the game asks of every player's body (clips, runs, turns) and where he then
is, one row for each player and frame, for body_check's chained comparison. Research tool.

usage: body_trace.py <exe> <image> <ucrtbase.img> <frames> <output>
The row, little-endian: u32 1, frame, player, phase, asked (1 clip, 2 run, 4 turn, 8 stop of a turn), i32 clip or run set, u32 mirrored, f32 from (of a run its phase),
speed, fade, i32 how; f32 turn to, i32 frames, u32 long way; f32 pace, body, rate; f32 x, z, facing.
"""
import os
import struct
import sys
import time

from unicorn.x86_const import UC_X86_REG_XMM2

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import PLAYERS, MatchFrames  # noqa: E402

RUN_BLENDS, RATE, PHASE = 0x14344E0E0, 0x14351AE54, 4460
MOVES, CLIP, RUN, TURN, STOP, SIZE = 0x1406B8340, 0x1406F0F70, 0x1406F14E0, 0x141EB35A0, 0x141EB33C0, 16000  # SIZE: of the action object, enough for its parts
ROW = '<5IiI3fifiI3f3f'


def main(exe: str, image: str, crt: str, frames: str, output: str) -> None:
    m = MatchFrames(exe, image, crt)
    players = [m.pointer(PLAYERS + 8 * i) for i in range(22)]
    actions = [m.pointer(p + 2008) for p in players]
    sets = {struct.unpack('<I', m.read(RUN_BLENDS + 4 * n, 4))[0]: n for n in reversed(range(17))}
    asked: dict[int, dict[str, tuple]] = {}
    f32 = lambda at: struct.unpack('<f', m.read(at, 4))[0]
    single = lambda bits: struct.unpack('<f', struct.pack('<I', bits & 0xffffffff))[0]
    stack = lambda n, kind: struct.unpack('<' + kind, m.read(m.reg('rsp') + 8 + 8 * n, 4))[0]

    def note(what, values):
        def call(e) -> None:
            of = m.reg('rcx')
            who = next((i for i, a in enumerate(actions) if a <= of < a + SIZE), None)
            if who is None or (what == 'stop' and of != actions[who] + 1232): return  # other objects stop with the same function
            if what == 'stop': asked.setdefault(who, {}).pop('turn', None)
            asked.setdefault(who, {})[what] = values()
        return call
    x2 = lambda: single(m.mu.reg_read(UC_X86_REG_XMM2))
    m.on(CLIP, note('clip', lambda: (struct.unpack('<h', struct.pack('<H', m.reg('rdx') & 0xffff))[0], m.reg('r9') & 0xff, x2(), stack(4, 'f'), stack(5, 'f'), stack(6, 'i'))))
    m.on(RUN, note('run', lambda: (sets.get(m.reg('rdx') & 0xffffffff, 17), m.reg('r9') & 0xff, x2(), 1.0, stack(5, 'f'), stack(7, 'i'))))
    m.on(TURN, note('turn', lambda: (x2(), m.reg('r9') & 0xffffffff, stack(6, 'i') & 0xff)))
    m.on(STOP, note('stop', lambda: ()))
    phase = 0

    def look(e) -> None:                                   # the registry is empty between two frames
        nonlocal phase
        phase = struct.unpack('<I', m.read(m.pointer(m.pointer(0x1436F3DC8) + 624) + PHASE, 4))[0]
    m.on(MOVES, look)
    m.mu.ctl_flush_tb()
    start, n = time.time(), 0
    with open(output, 'wb') as out:
        for frame in range(1, int(frames) + 1):
            asked.clear()
            if (state := m.frame()) != 'returned':
                print('frame', frame, state)
                break
            rate = f32(RATE)
            for i, (p, a) in enumerate(zip(players, actions)):
                w = asked.get(i, {})
                clip = w.get('run') or w.get('clip') or (-1, 0, 0.0, 1.0, 0.0, 0)
                turn = w.get('turn', (0.0, 0, 0))
                x, _, z = struct.unpack('<3f', m.read(p + 1572, 12))
                out.write(struct.pack(ROW, 1, frame, i, phase, ('clip' in w) | ('run' in w) << 1 | ('turn' in w) << 2 | ('stop' in w) << 3, *clip, *turn, f32(a + 10164), f32(p + 1684), rate, x, z, f32(a + 8 + 24)))
            n += 1
    print('%s: %d frames in %.0f s' % (os.path.basename(image), n, time.time() - start))


if __name__ == '__main__':
    if len(sys.argv) != 6: sys.exit(__doc__)
    main(*sys.argv[1:])
