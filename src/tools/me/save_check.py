#!/usr/bin/env python3
"""A goalkeeper's save against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_check.py clips|step <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
clips: which movement of a group fits the place of the ball (save_clips.h against 0x14081FF70)
step: what he does before the dive (save_step.h against 0x14075E300)
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from contact_check import Bodies
from match_frames import PLAYERS

PICK, LAST_TOUCH, TABLE, STEP, SKILL, WORLD = 0x14081FF70, 0x140A3E190, 0x14348DAC0, 0x14075E300, 0x140751FF0, 0x1436F3DC8
FLAGS = 3, 18, 36, 37
HEIGHTS = 0.15, 0.335, 0.56, 0.785, 1.01, 1.235, 1.46, 1.685, 1.91, 2.135, 2.36, 2.585   # of the parts of the body
f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]


def clips(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put = bodies.put
    rows = [struct.unpack('<i4B4f', m.read(TABLE + 28 * i, 24)) for i in range(448)]
    groups = {g: [row for row in rows if row[1] == g] for g in range(1, 53)}
    place, wanted, nearest, off, ball = (m.synthetic(name, 64) for name in ('place', 'class', 'nearest', 'off', 'ball'))
    for at in (place, wanted, nearest, off, ball): m.define(at, bytes(64), 'made up', 'made up')
    last = m.call(LAST_TOUCH, m.pointer(bodies.shared + 224), 0).rax
    keeper = m.pointer(m.pointer(PLAYERS) + 2008)
    for _ in range(int(count)):
        group = r.randrange(1, 53)
        _, _, reach, height, depth, x, z, far_x, far_z = r.choice(groups[group])
        spread = r.choice((0.0, 0.1, 0.6))
        at = tuple(f32(v) for v in (r.uniform(x - spread, far_x + spread) * r.choice((1, 1, 1, -1)), HEIGHTS[height] + r.uniform(-0.25, 0.25), r.uniform(z - spread, far_z + spread)))
        step = lambda v, top: min(top, max(0, v + r.choice((0, 0, 0, 1, -1, 2, -3))))
        wants = step(reach, 5), step(height, 12), step(depth, 2)
        flags = sum(1 << f for f in FLAGS if r.random() < 0.3)
        until, penalty, ahead, body = r.randrange(0, 60), r.random() < 0.15, f32(r.uniform(-3, 9)), f32(r.uniform(0.95, 1.15))
        put(place, '3f', *at), put(wanted, '3h', *wants), put(nearest, 'i', 0), put(off, '3f', 0, 0, 0), put(ball, '3f', 1, 0, ahead)
        put(keeper + 15128, 'f', body), put(last + 28, 'i', 6 if penalty else 0)
        done = m.call(PICK, keeper, place, group, wanted, nearest, off, 0, flags, until, ball)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        clip = done.rax & 0xFFFFFFFF
        frames.append((struct.pack('<6i2I6f', group, *wants, until, penalty, flags & 0xFFFFFFFF, flags >> 32, *at, ahead, body, bodies.rate),
                       struct.pack('<2i', clip, struct.unpack('<i', m.read(nearest, 4))[0]) + struct.pack('<3i', *struct.unpack('<3h', m.read(wanted, 6))) + m.read(off, 12)))
        seen[clip] += 1
    print(len(seen), 'different movements,', seen[4389], 'times none')
    return compare(library, 'save_clip', [frames], '<6i2I6f', '<5i3f', store)


def step(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick = bodies.put, r.choice
    unit, out, order, choice = (m.synthetic(name, 512) for name in ('unit', 'step', 'order', 'choice'))
    for at in (unit, out, order, choice): m.define(at, bytes(512), 'made up', 'made up')
    m.replace(SKILL, lambda e: m.reg('rax', made['skill'])), m.mu.ctl_flush_tb()
    info, pitch = m.pointer(bodies.registry + 624), m.pointer(m.pointer(WORLD) + 0x2AA8)
    half_length = struct.unpack('<f', m.read(pitch, 4))[0]
    keeper = m.pointer(m.pointer(PLAYERS) + 2008)
    around = lambda at, off: f32((at + r.uniform(-1, 1) * pick(off)) % 360)
    now = [int(c) for c in (1845, 1894, 2233, 1366, 1978, 1370, 0, 0, 0)]
    for _ in range(int(count)):
        kind, facing = pick((56, 57, 58, 58, 58, 59, 60, 61)), f32(r.uniform(0, 360))
        way, new = around(facing, (0, 20, 90, 180)), around(facing, (5, 40, 100, 180))
        place = f32(r.uniform(-half_length - 0.5, -35)), 0.0, f32(r.uniform(-12, 12))
        going, fast = around(facing, (30, 180)), pick((0, 0, 3, 7, 10, 14, 20)) * r.random() / 3.6 / bodies.rate
        moves = f32(math.sin(math.radians(going)) * fast), 0.0, f32(math.cos(math.radians(going)) * fast)
        before = tuple(f32(a - b) for a, b in zip(place, moves))
        recent = tuple(f32(v * r.uniform(0.8, 1.1)) for v in moves)
        x, y, z = f32(r.uniform(-1, 1) * pick((0.4, 1.2, 2.5, 5))), f32(r.uniform(0.1, 2.6)), f32(r.uniform(-1.5, 1) * pick((0.5, 1.5, 3)))
        start = f32(r.uniform(-1, 1) * pick((0.4, 1.2, 2.5, 5))), y, f32(r.uniform(-1, 3))
        ball = tuple(f32(p + r.uniform(-1, 1) * pick((0.5, 3))) for p in place)
        head = tuple(f32(p + r.uniform(-0.3, 0.3)) for p in place)
        turn = f32((new - facing + 180) % 360 - 180)
        ahead, aside, body = f32(r.uniform(-8, 24)), f32(r.uniform(-1, 1) * pick((3, 9, 20))), f32(r.uniform(0.95, 1.15))
        wants = r.randrange(0, 6), r.randrange(0, 13), r.randrange(0, 3)
        flags = sum(1 << f for f in (3, 10, 15, 16, 17, 18, 18, 19, 28, 31, 33, 34) if r.random() < (0.12 if f in (17, 28, 33, 34) else 0.35))
        clip, made['skill'], until, close, other = pick(now), r.randrange(40, 100), r.randrange(0, 60), r.random() < 0.15, r.random() < 0.15
        available, manner, waits = pick((r.randrange(-3, 4), r.randrange(0, 50))), r.randrange(0, 6), r.random() < 0.02
        put(info + 4456, 'i', 9 if waits else 0)
        put(unit + 8, 'i', kind), put(out, '512x'), put(out + 72, 'i', 4389)
        put(keeper + 8, '6f', *place, *before), put(keeper + 32, '3f', facing, facing, way), put(keeper + 764, '3f', *recent)
        put(keeper + 1324, '3f', *head), put(keeper + 2784, 'H', clip), put(keeper + 15128, 'f', body)
        put(order + 68, '10f', *ball, *place, *moves, facing), put(order + 108, '2h2B', 0, until, close, other)
        put(choice, '3h', *wants), put(choice + 20, 'Q', flags), put(choice + 48, '9f', *start, x, y, z, x, y, z), put(choice + 132, '3f', new, 0, turn), put(choice + 180, '2f', ahead, aside)
        done = m.call(STEP, unit, out, keeper, order, choice, available, manner)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        got = m.read(out + 72, 32)
        found, wx, wy, wz, end, taken, least, whole, code, mirrored = struct.unpack('<i4f4hB', got[:29])
        frames.append((struct.pack('<10i2I', kind, waits, clip, made['skill'], until, close, other, *wants, flags & 0xFFFFFFFF, flags >> 32)
                       + struct.pack('<30f', *place, *moves, *ball, *head, *recent, *start, x, y, z, facing, way, ahead, aside, body, half_length, bodies.rate, turn, new) + struct.pack('<2i', available, manner),
                       struct.pack('<i4f5i', found, wx, wy, wz, end, taken, least, whole, code, mirrored)))
        seen[code if found != 4389 else 'none'] += 1
    print(len(seen), 'different steps,', seen['none'], 'times none')
    return compare(library, 'save_step', [frames], '<10i2I30f2i', '<i4f5i', store)


if __name__ == '__main__':
    sys.exit({'clips': clips, 'step': step}[sys.argv[1]](*sys.argv[2:]))
