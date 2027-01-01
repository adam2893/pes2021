#!/usr/bin/env python3
"""The way of a player whom no user moves, against the original's functions, with made-up walks inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: way_plan_check.py <library> <exe> <image> <ucrtbase.img> <walks> <seed> [<calls to write>]
way_plan.h: plan_way against 0x142106110, way_points against the points it leaves, stop_offset against the vector it leaves. Each walk goes on for some frames with the way the original left.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM2

from command_check import MatchFrames, compare, into_a_frame
from save_check import f32
from save_judge_check import Judge

PLANS, EMPTIES, ADDS, ENDS = 0x142106110, 0x140A76270, 0x140A75030, 0x140A750A0
WAY = '10fi3f2i'.replace('10f', 'i9f')
WISH = '2i3f3i9f'
GIVEN = '<' + WAY + '3ffi3f3f3fi5i' + WISH
OUT = '<3f' + WAY + '3f60fi'
SIZE = 1400                                  # of a way, with all that belongs to it


class Walks(Judge):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.way, self.corner = m.synthetic('way', SIZE), m.synthetic('corner', 16)
        m.define(self.way, bytes(SIZE), 'made up', 'made up'), m.define(self.corner, bytes(16), 'made up', 'made up')
        self.whole = lambda at, kind='i': struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))
        self.bodies.put(self.users + 32, 'i', 9)

    def lay(self, way: int, corners: list[tuple]) -> None:
        self.m.call(EMPTIES, way)
        for corner in corners:
            self.bodies.put(self.corner, '3f', *corner), self.m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', -1))[0])   # no direction asked for there
            self.m.call(ADDS, way, self.corner, 0, 0)
        if corners: self.m.call(ENDS, way)

    def packed(self) -> tuple:
        way, whole = self.way, self.whole
        corners, at, points = whole(way + 1012, 'B')[0], whole(way + 3, 'B')[0], whole(way + 4, 'B')[0]
        end = whole(way + 24 + 12 * (points - 1), '3f') if points else whole(way + 8, '3f')
        leg = 16 * whole(way + 264, 'B')[0]
        kmh, action = whole(way + 1020 + leg, 'f')[0], whole(way + 1024 + leg)[0]
        pace = sum(kmh > v for v in (0.05, 8, 13.5, 22)) if corners else 0
        return corners, *(v for i in range(3) for v in (whole(way + 288 + 36 * i, '3f') if i < corners else (0.0,) * 3)), at, *end, pace, int(corners != 0 and action == 2)

    def walk(self, seen: collections.Counter) -> list:
        r, m, put, pick, whole = self.r, self.m, self.bodies.put, self.r.choice, self.whole
        three = lambda *v: tuple(f32(x) for x in v)
        near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
        place, target, facing = three(r.uniform(-50, 50), 0, r.uniform(-30, 30)), None, r.uniform(0, 360)
        self.lay(self.way, [])
        frames, action, before, bend = [], 2, 2, []
        kmh, wide = r.uniform(0, 30), pick((0.2, 1, 5, 20))
        for _ in range(pick((3, 12, 40))):
            if target is None or r.random() < 0.15: target, bend = near(place, wide), []
            if r.random() < 0.05: before, action = action, pick((0, 2, 2, 3, 3, 5, 7, 56, 61, 74, 4))
            if r.random() < 0.15: bend = [place, near(place, wide), target] if r.random() < 0.7 else [place, target]
            if not bend and target is not None and r.random() < 0.1: target = near(target, 0.05)
            if r.random() < 0.1: kmh = r.uniform(0, 30)
            # where the way he has been given leads now, and a step along it
            points = whole(self.way + 4, 'B')[0]
            to = whole(self.way + 24 + 12 * whole(self.way + 3, 'B')[0], '3f') if points else target
            far, step = math.hypot(to[0] - place[0], to[2] - place[2]), kmh / 3.6 / 54
            along = (r.uniform(-1, 1), r.uniform(-1, 1)) if far < 1e-6 or r.random() < 0.05 else ((to[0] - place[0]) / far, (to[2] - place[2]) / far)
            step = pick((step, step, step, far, far * 0.98)) if far < 0.6 else step
            move = three(along[0] * step, 0, along[1] * step)
            place, facing = three(place[0] + move[0], 0, place[2] + move[2]), f32((facing + r.uniform(-20, 20)) % 360)
            gait, work, style = pick((3, 3, 3, 1, 5)), pick((63, 63, 63, 17, 5, 62, 4)), r.randrange(1, 8)
            state, stop_way, time, limit = r.randrange(0, 26), f32(pick((0, r.uniform(0, 0.1), r.uniform(0, 1.5)))), f32(r.uniform(0, 1)), f32(pick((0, r.uniform(0.2, 1.2))))
            body = three(*(v * r.uniform(0.7, 1.3) for v in move))
            last = pick((2, 3, 3, 5, 7))
            task = pick((63, 63, 62, 77, 1, 3, 5, 17))
            asked, pace, sharp = pick((2, 2, 2, 2, 3, 3, 3, 3, 56, 71)), pick((0, 1, 2, 2, 3, 3, 4, 4)), int(r.random() < 0.8)
            wished = bend if asked < 4 or r.random() < 0.5 else []

            data, his, state_of = self.data(0), self.his, self.table(6600, 0)
            put(data + 1372, '3f', *place), put(data + 1364, 'f', facing), put(data + 1396, '3f', *move), put(data + 1456, 'i', gait), put(data + 1488, 'i', work), put(data + 1544, 'i', style)
            put(state_of + 1, 'B', action), put(state_of + 3, 'B', before), put(state_of + 64, 'B', gait), put(state_of + 336, 'B', 0)
            put(his + 8, '3f', *place), put(his + 20, '3f', *(f32(a - b) for a, b in zip(place, body))), put(his + 32, 'f', facing), put(his + 2761, 'B', action), put(his + 9308, 'B', state), put(his + 14117, 'B', 0)
            put(his + 10176, 'f', stop_way), put(his + 10108, '2f', time, limit)
            put(self.decided, '1664i', *(0,) * 1664), self.lay(self.decided + 2268, wished)
            order = self.decided + 2164
            put(order, 'i', task), put(order + 4, 'i', asked), put(order + 32, '3f', *target), put(order + 92, 'i', pace), put(order + 1468, 'B', sharp), put(order + 1480, 'f', (0, 5, 11, 16, 28)[pace])
            m.write(data, m.read(self.way, SIZE)[:28 + 12 * 20]), m.write(data + 264, m.read(self.way + 264, 1364 - 264))
            put(data + 1364, 'f', facing), put(data + 1504, 'i', last)
            if facing != whole(his + 32, 'f')[0]: raise ValueError('facing')
            before_it = self.packed()
            body = tuple(f32(a - b) for a, b in zip(place, whole(his + 20, '3f')))
            given = struct.pack(GIVEN, *before_it, *place, facing, state, stop_way, time, limit, *body, *move, gait, action, before, work, style, last, task, asked, *target, pace, sharp, len(wished), *(v for i in range(3) for v in (wished[i] if i < len(wished) else (0, 0, 0))))
            done = m.call(PLANS, self.circumstances, self.circumstances, self.decided, self.way)
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            after = self.packed()
            points = whole(self.way + 4, 'B')[0]
            all_points = [whole(self.way + 24 + 12 * i, '3f') if i < points else (0.0, 0.0, 0.0) for i in range(20)]
            now = all_points[after[10]] if points else after[11:14]
            frames.append((given, struct.pack(OUT, *whole(self.decided + 6504, '3f'), *after, *now, *(v for p in all_points for v in p), points)))
            seen['begun' if after[0] and not before_it[0] else 'ended' if before_it[0] and not after[0] else 'goes on' if after[0] else 'none'] += 1
            seen['bends'] += after[0] == 3
            seen['more points'] += points > 3
            seen['next point'] += after[10] > before_it[10] > 0
            seen['another'] += after[0] != 0 and before_it[0] != 0 and after[1:10] != before_it[1:10]
        return frames


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    walks, seen = Walks(m, r), collections.Counter()
    frames = [frame for _ in range(int(count)) for frame in walks.walk(seen)]
    print(dict(seen))
    return compare(library, 'way_plan', [frames], GIVEN, OUT, store)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
