#!/usr/bin/env python3
"""Lets the original compute frames from a memory image and writes what the game asks of every player's body (clips, runs, turns) and where he then
is, one row for each player and frame, for body_check's chained comparison. Research tool.

usage: body_trace.py <exe> <image> <ucrtbase.img> <frames> <output> [<output of the trunks>]
trunks: for every row above the place (3 f32) and rotation (4 f32) of the shape by which others run into the player, as the physics engine has them after the frame (docs/me/slice-c.md).
The row, little-endian: u32 1, frame, player, phase, asked (1 clip, 2 run, 4 turn, 8 stop of a turn), i32 clip or run set, u32 mirrored, f32 from (of a run its phase),
speed, fade, i32 how; f32 turn to, i32 frames, u32 long way; f32 pace, body, rate; f32 x, z, facing;
u32 shift (1 path, 2 with the clip, 4 straight, 8 settles, 16 slides, 32 limited, 64 stop), f32 goal x, z, i32 frames, f32 first step x, z, last step x, z,
i32 frames to settle or slide, f32 factor or limit; i32 state of the action, i32 ease of the turn;
f32 direction of the lower trunk (action object +40), f32 lean of the belly in degrees, f32 x, y, z of what the chest turns to, i32 whether it does so, f32 its turn so far in
degrees and the share of it that shows (docs/me/animation.md, "What turns the trunk").
"""
import math
import os
import struct
import sys
import time

from unicorn.x86_const import UC_X86_REG_XMM1, UC_X86_REG_XMM2

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import PLAYERS, MatchFrames  # noqa: E402

RUN_BLENDS, RATE, PHASE = 0x14344E0E0, 0x14351AE54, 4460
MOVES, CLIP, RUN, TURN, EASED, STOP = 0x1406B8340, 0x1406F0F70, 0x1406F14E0, 0x141EB35A0, 0x141EB34B0, 0x141EB33C0
PART = {'clip': 0, 'run': 0, 'turn': 1232, 'stop': 1232}  # where in the action object the part lies that is told; the shift at 1064
ROW = '<5IiI3fifiI3f3fI2fi4fif2i5fi2f'
LEANS, CHEST = 184, 192   # the engine's layers that lean him and turn his chest
PATH, WITH, STRAIGHT, SETTLE, SLIDE, LIMIT = 0x141EB39A0, 0x141EB3910, 0x141EB36E0, 0x141EB3900, 0x141EB38F0, 0x141EB3AC0


SHIFTS = {'path': 1, 'with': 2, 'straight': 4, 'settle': 8, 'slide': 16, 'limit': 32, 'end': 64}


def main(exe: str, image: str, crt: str, frames: str, output: str, trunks: str | None = None) -> None:
    m = MatchFrames(exe, image, crt)
    players = [m.pointer(PLAYERS + 8 * i) for i in range(22)]
    actions = [m.pointer(p + 2008) for p in players]
    sets = {struct.unpack('<I', m.read(RUN_BLENDS + 4 * n, 4))[0]: n for n in reversed(range(17))}
    asked: dict[int, dict[str, tuple]] = {}
    f32 = lambda at: struct.unpack('<f', m.read(at, 4))[0]
    single = lambda bits: struct.unpack('<f', struct.pack('<I', bits & 0xffffffff))[0]
    stack = lambda n, kind: struct.unpack('<' + kind, m.read(m.reg('rsp') + 8 + 8 * n, struct.calcsize('<' + kind)))[0]

    def note(what, values):
        def call(e) -> None:
            of = m.reg('rcx')
            who = next((i for i, a in enumerate(actions) if of == a + PART.get(what, 1064)), None)
            if who is None: return                         # other objects use the same functions
            if what == 'stop': asked.setdefault(who, {}).pop('turn', None)
            asked.setdefault(who, {})[what] = values()
        return call
    x2 = lambda: single(m.mu.reg_read(UC_X86_REG_XMM2))
    m.on(CLIP, note('clip', lambda: (struct.unpack('<h', struct.pack('<H', m.reg('rdx') & 0xffff))[0], m.reg('r9') & 0xff, x2(), stack(4, 'f'), stack(5, 'f'), stack(6, 'i'))))
    m.on(RUN, note('run', lambda: (sets.get(m.reg('rdx') & 0xffffffff, 17), m.reg('r9') & 0xff, x2(), 1.0, stack(5, 'f'), stack(7, 'i'))))
    m.on(TURN, note('turn', lambda: (x2(), m.reg('r9') & 0xffffffff, stack(6, 'i') & 0xff, stack(5, 'i') & 0xff)))
    m.on(EASED, note('turn', lambda: (f32(m.reg('r8')), m.reg('r9') & 0xffffffff, stack(6, 'i') & 0xff, stack(5, 'i') & 0xff)))
    place = lambda at: struct.unpack('<f4xf', m.read(at, 12))
    word = lambda name: struct.unpack('<h', struct.pack('<H', m.reg(name) & 0xffff))[0]
    m.on(PATH, note('path', lambda: (*place(m.reg('rdx')), m.reg('r9') & 0xffffffff, *place(stack(4, 'Q')), *place(stack(5, 'Q')))))
    m.on(WITH, note('with', lambda: (*place(m.reg('rdx')), word('r9'), *place(stack(4, 'Q')), 0.0, 0.0)))
    m.on(STRAIGHT, note('straight', lambda: (*place(m.reg('rdx')), m.reg('r9') & 0xffffffff, 0.0, 0.0, 0.0, 0.0)))
    m.on(SETTLE, note('settle', lambda: (word('rdx'), 0.0)))
    m.on(SLIDE, note('slide', lambda: (word('rdx'), x2())))
    m.on(LIMIT, note('limit', lambda: (0, struct.unpack('<f', struct.pack('<I', m.mu.reg_read(UC_X86_REG_XMM1) & 0xffffffff))[0])))
    m.on(STOP, note('end', lambda: ()))
    m.on(STOP, note('stop', lambda: ()))

    def trunk(a: int) -> tuple:
        layers = m.pointer(m.pointer(a + 2568) + 280)
        leans, chest = m.pointer(layers + LEANS), m.pointer(layers + CHEST)
        state, = struct.unpack('<i', m.read(chest + 148, 4))                      # 0 off, 1 coming, 2 on, 3 going
        whole, gone = struct.unpack('<2f', m.read(chest + 52, 8))
        share = {0: 0.0, 2: 1.0}.get(state, min(gone / whole, 1.0) if whole > 0 else 1.0)
        return (f32(a + 40), f32(leans + 212) if struct.unpack('<i', m.read(leans + 148, 4))[0] else 0.0, *struct.unpack('<3f', m.read(chest + 208, 12)), state in (1, 2),
                math.degrees(f32(chest + 228)), 1.0 - share if state == 3 else share)
    phase = 0

    def look(e) -> None:                                   # the registry is empty between two frames
        nonlocal phase
        phase = struct.unpack('<I', m.read(m.pointer(m.pointer(0x1436F3DC8) + 624) + PHASE, 4))[0]
    m.on(MOVES, look)
    m.mu.ctl_flush_tb()
    start, n = time.time(), 0
    shapes = open(trunks, 'wb') if trunks else None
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
                turn = w.get('turn', (0.0, 0, 0, 0))
                shift = w.get('path') or w.get('with') or w.get('straight') or (0.0, 0.0, 0, 0.0, 0.0, 0.0, 0.0)
                after = w.get('settle') or w.get('slide') or w.get('limit') or (0, 0.0)
                x, _, z = struct.unpack('<3f', m.read(p + 1572, 12))
                if shapes:
                    shape = m.pointer(m.pointer(m.pointer(m.pointer(p + 2040) + 8) + 16))
                    shapes.write(m.read(shape + 60, 12) + m.read(shape + 84, 16))
                out.write(struct.pack(ROW, 1, frame, i, phase, ('clip' in w) | ('run' in w) << 1 | ('turn' in w) << 2 | ('stop' in w) << 3, *clip, *turn[:3], f32(a + 10164), f32(p + 1684), rate, x, z, f32(a + 8 + 24),
                                      sum(bit for name, bit in SHIFTS.items() if name in w), *shift, *after, struct.unpack('<b', m.read(a + 9308, 1))[0], turn[3], *trunk(a)))
            n += 1
    print('%s: %d frames in %.0f s' % (os.path.basename(image), n, time.time() - start))


if __name__ == '__main__':
    if len(sys.argv) not in (6, 7): sys.exit(__doc__)
    main(*sys.argv[1:])
