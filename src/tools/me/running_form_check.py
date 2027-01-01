#!/usr/bin/env python3
"""A player's own form of running, how he runs on and the low, wide stance (running_form.h), against the original's 0x1406F52C0 with made-up clips and movements inside a frame of a match.
Research tool (docs/me/slice-c.md).

usage: running_form_check.py <library> <exe> <image> <ucrtbase.img> <cases> <seed> [<calls to write>]
Given instead of computed: his last step (0x141EB50B0), how long the clip has played (0x1406E68C0) and the number of the player (0x140A62D90).
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from port_check import ACTION, ACTION_STATE, PLAYERS, REGISTRY

FORM, MEAN_STEP, PLAYED, NUMBER = 0x1406F52C0, 0x141EB50B0, 0x1406E68C0, 0x140A62D90
POSE, ANGLES, LAYERS, LOWER, STANCE_BY = 2568, 272, 280, 176, 14136
GIVEN = '<7i5f5i25fi4f'
RESULT = '<25fi4f'
# Every clip that the rule names, by what it asks of it, and neighbours.
NAMED = [31, 35, 36, 38, 39, *range(44, 55), 57, 58, 59, 61, 63, 65, 67, 68, 69, 71, 73, 74, 76, *range(552, 562), 665, 667, 672, 674, 675, 678, 682, 683, 699, 702, 704, 706, 711, 715, 721, 767, 768, 770, 772, 773, 789,
         790, 791, 793, 795, 825, 856, 857, 859, 860, 862, 863, 1029, 1030, 1031, 1032, *range(2214, 2227), *range(2229, 2251), 2826, 2827, 2828, *range(2829, 2848), 2890, 2892, 2893, 2897, *range(3007, 3032), 3038, 3041,
         3042, 3044, 3046, 3048, *range(3050, 3059), *range(3070, 3078), *range(3094, 3105), 3136, 3138, 3140, 3148, *range(3151, 3198), 3203, *range(3936, 3942), 3991, *range(4031, 4037), *range(4283, 4289)]


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    u, pick, flip = r.uniform, r.choice, lambda p: r.random() < p
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    put = lambda at, form, *v: m.write(at, struct.pack('<' + form, *v))
    get = lambda at, form: struct.unpack('<' + form, m.read(at, struct.calcsize('<' + form)))
    registry = m.pointer(REGISTRY)
    objects = [m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION) for p in range(22)]
    figures = [m.call(0x14124DAD0, m.call(0x140A489F0, registry, p).rax).rax for p in range(22)]
    order = m.synthetic('order', 256)
    m.define(order, bytes(256), 'made up', 'made up')
    given = {}

    def step(e) -> None:
        at = m.reg('rdx')
        m.write(at, struct.pack('<3f', *given['step'])), m.reg('rax', at)
    m.replace(MEAN_STEP, step), m.replace(PLAYED, lambda e: m.reg('rax', given['played'])), m.replace(NUMBER, lambda e: m.reg('rax', given['number'] << 32 | given['number']))
    m.mu.ctl_flush_tb()
    m.checkpoint()
    frames, seen = [], collections.Counter()
    for _ in range(int(count)):
        m.rewind()
        p = r.randrange(22)
        a = objects[p]
        pose = m.pointer(a + POSE)
        angles, layer = m.pointer(pose + ANGLES), m.pointer(m.pointer(pose + LAYERS) + LOWER)
        clip = pick(NAMED) if flip(0.8) else r.randrange(4389)
        action = pick((2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10, 18, 72, 13, 16, 17, 14, 20, 21, 74, 57, 69, 71))
        style, busy = pick((0, 1, 1, 1, 2, 2, 3, 4)), flip(0.1)
        facing, kmh = f32(u(0, 360)), pick((0.0, u(0, 6), u(4, 6), u(9, 13), u(12, 15), u(20, 24), u(5, 32)))
        way = facing + pick((0.0, r.gauss(0, 12), r.gauss(0, 30), r.gauss(0, 60), u(0, 360)))
        given['step'] = tuple(f32(v) for v in (kmh / 3.6 / 54 * math.sin(math.radians(way)), 0.0, kmh / 3.6 / 54 * math.cos(math.radians(way))))
        given['played'] = r.randrange(0, 60)
        given['number'] = number = pick((840, 11, 5000, 5000, 7511, 4522))
        runs, pace = flip(0.4), f32(pick((u(0, 0.4), u(0, 1), 0.0, 0.2)))
        own = [pick((4, 4, 0, 1, 2, 3, 5)), r.randrange(0, 11), pick((4, 4, 0, 1, 2, 3, 5)), r.randrange(0, 11), pick((0, 1))]
        near = pick(((0.0,), (0.0, 0.5, -0.5, 1.0), (-22.5, 22.5, 20.0, 5.0, -5.0, 3.0, 0.0), None))
        # Only a save turns the trunk about its length, all three parts alike; nothing leans it to a side.
        shows = [0.0 if i in (1, 2, 4, 5, 7, 8) else f32(pick(near) if near else u(-40, 40)) for i in range(25)]
        shows[1] = shows[4] = shows[7] = pick((0.0, 0.0, f32(u(-20, 20))))
        state = pick((0, 0, 1, 2, 2, 3))
        hips = tuple(f32(v) for v in ((0.0, -u(0, 0.16), u(0, 0.05)) if flip(0.7) else pick(((0.0, -0.15, 0.05), (0.0, -0.1, 0.0), (0.0, -0.05, 0.0), (0.0, 0.0, 0.0)))))
        apart = f32(pick((-hips[1], u(0, 0.16), 0.0)))
        put(a + 2784, 'H', clip), put(a + 2761, 'B', action), put(a + 32, 'f', facing), put(a + 10212, 'h', 2788 if busy else -1), put(order + 88, 'i', style)
        put(pose + 434, 'B', runs), put(pose + 436, 'f', pace)
        put(figures[p] + 56, '4B', *own[:4]), put(figures[p] + 52, 'B', own[4])
        put(angles + 132, '25f', *(f32(v * f32(0.017453292)) for v in shows)), put(a + 14164, '3B', 1, 1, 1), put(angles + 128, 'B', 1)
        put(layer + 148, 'i', state), put(layer + 336, '3f', *hips), put(layer + 240, '3f', apart, 0.0, 0.0), put(layer + 256, '3f', -apart, 0.0, 0.0), put(a + STANCE_BY, 'i', int(state != 0))
        done = m.call(FORM, a, order)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        after = [f32(math.degrees(v)) for v in get(angles + 132, '25f')]
        off = [v for v in get(layer + 240, '3f')]
        other = get(layer + 256, '3f')
        if off[0] != -other[0] or off[1:] != [0.0, 0.0] or other[1:] != (0.0, 0.0): sys.exit(f'the feet are not alike: {off} {other}')
        result = struct.pack(RESULT, *after, get(layer + 148, 'i')[0], *get(layer + 336, '3f'), off[0])
        put_in = struct.pack(GIVEN, clip, given['played'], runs, busy, action, style, own[4], pace, facing, *given['step'], *own[:4], number, *shows, state, *hips, apart)
        frames.append((put_in, result))
        seen['stance', result[100:104] != struct.pack('<i', state)] += 1
    print(dict(seen))
    return compare(library, 'running_form', [frames], GIVEN, RESULT, store, near=2e-4)


if __name__ == '__main__':
    if len(sys.argv) not in (7, 8): sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
