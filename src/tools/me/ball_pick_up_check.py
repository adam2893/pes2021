#!/usr/bin/env python3
"""How a goalkeeper bends down for the ball, against the original's function, with made-up players and balls inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: ball_pick_up_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
ball_pick_up.h: choose_pick_up against 0x140744850. The mean of his last two steps (0x141EB50B0) and his foot are made up.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import Keeper, f32

CHOOSE, MEAN_STEP = 0x140744850, 0x141EB50B0
POINTS = 80
GIVEN, OUT = f'<6f2f2if{3 * POINTS}f', '<3if6fi'


def three(*v: float) -> tuple: return tuple(f32(x) for x in v)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, step, pick, cases, seen = Keeper(m, r), (0.0, 0.0, 0.0), r.choice, [], collections.Counter()
    put, whole = k.bodies.put, lambda at, kind: struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))
    size = m.pointer(m.pointer(k.his + 2568) + 240) + 192

    def mean(_) -> None:
        if m.reg('r8') & 0xFFFFFFFF != 2: sys.exit('it asks for another mean than that of two frames')
        m.write(m.reg('rdx'), struct.pack('<3f', *step)), m.reg('rax', m.reg('rdx'))
    m.replace(MEAN_STEP, mean), m.mu.ctl_flush_tb()
    for _ in range(int(count)):
        place, facing, body = three(r.uniform(-50, 50), 0, r.uniform(-30, 30)), f32(r.uniform(0, 360)), f32(r.uniform(0.95, 1.15))
        turn, metres = r.uniform(-1, 1) * pick((15, 25, 80, 180, 180)), pick((r.uniform(0, 1.2), r.uniform(0.2, 3.5), r.uniform(0.2, 3.5)))
        if r.random() < 0.2: turn = 180 + r.uniform(-12, 12)
        way, rolls, kmh = math.radians(facing + turn), math.radians(r.uniform(0, 360)), pick((0, r.uniform(0, 3), r.uniform(0, 9)))
        height, by = pick((0.11, 0.11, 0.11, r.uniform(0.11, 0.35))), kmh / 3.6 / k.bodies.rate
        there = place[0] + metres * math.sin(way), place[2] + metres * math.cos(way)           # about where it is when he has it
        path = [three(there[0] + (n - 22) * by * math.sin(rolls), height, there[1] + (n - 22) * by * math.cos(rolls)) for n in range(POINTS)]
        for n in range(250): put(k.ball + 136 + 40 * n, '3f', *path[min(n, POINTS - 1)])
        put(k.ball + 10568, '3f', *((b - a) * k.bodies.rate for a, b in zip(path[0], path[1])))
        ahead, fast = math.radians(facing + r.uniform(-1, 1) * pick((10, 60, 180))), pick((0, r.uniform(0, 5), r.uniform(8, 25))) / 3.6 / k.bodies.rate
        step = three(fast * math.sin(ahead), 0, fast * math.cos(ahead))
        left, others = r.randrange(2), pick((r.randrange(0, 40), r.randrange(40, 70), 200))
        k.able[52] = left
        put(k.his + 8, '3f', *place), put(k.his + 32, 'f', facing), put(size, 'f', body), put(k.his + 15128, 'f', body), put(k.lists + 149572 + 88, 'f', others + pick((0, 0.5)))
        done = m.call(CHOOSE, 0, k.his, k.ball, k.out)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        clip, mirrored, touch, turns_to = whole(k.out, 'iB3xif')
        refusal = whole(k.out + 40, 'i')[0]
        seen[clip, 'mirrored' if mirrored else 'plain'] += 1; seen['refused', refusal] += 1
        cases.append((struct.pack(GIVEN, *place, *step, facing, body, left, others, k.bodies.rate, *(v for p in path for v in p)), struct.pack(OUT, clip, mirrored, touch, turns_to, *whole(k.out + 16, '3f'), *whole(k.out + 28, '3f'), refusal)))
    print({' '.join(map(str, n)): seen[n] for n in sorted(seen, key=str)})
    return compare(library, 'ball_pick_up', [cases], GIVEN, OUT, store, [])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
