#!/usr/bin/env python3
"""A goalkeeper with the ball in his hands walks up in his area, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_after_catch_check.py <library> <exe> <image> <ucrtbase.img> <count of situations> <seed> [<calls to write>]
keeper_after_catch.h: way_after_catch against 0x1409E8880 (where to), 0x1409E86C0 (what he looks at) and 0x1409E8DE0 (how fast). Everybody is on the pitch.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from keeper_place_check import WORLD, Places, f32, three
from save_judge_check import BOARD

WHERE, LOOKS, PACE = 0x1409E8880, 0x1409E86C0, 0x1409E8DE0
GIVEN = '<' + BOARD + 'if2i'
OUT = '<6fi'


class Holds(Places):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.work = m.synthetic('the work of walking up', 64)
        m.define(self.work, bytes(64), 'made up', 'made up')

    def crowd(self) -> dict:
        r, pick = self.r, self.r.choice
        s = self.situation()
        side, me, wide = s['side'], s['me'], pick((8, 20, 33))
        half = self.half[0]
        him = three(-side * (half - pick((r.uniform(0, 6), r.uniform(0, 16), r.uniform(0, 16), r.uniform(10, 20)))), 0, r.uniform(-1, 1) * wide)
        spread, mates = pick((3, 8, 25)), r.random()
        around = lambda far: three(him[0] + r.uniform(-far, far), 0, him[2] + r.uniform(-far, far))
        s['players'] = [him if p == me else around(spread) if r.random() < (0.3 if p // 11 != me // 11 else mates) else three(r.uniform(-half, half), 0, r.uniform(-33, 33)) for p in range(22)]
        if r.random() < 0.3:                     # everybody is marked
            s['players'] = [at if p == me or p // 11 != me // 11 else three(*(v + r.uniform(-4, 4) for v in s['players'][21 - p])) for p, at in enumerate(s['players'])]
        s['plays'], s['seed'], s['owner'] = [1] * 22, 1, me
        return s

    def walks(self, s: dict) -> tuple[bytes, bytes]:
        m, put, whole, me = self.m, self.bodies.put, self.whole, s['me']
        players, _, _ = self.lay_out(s)
        for a in range(22):
            for t in (0, 1):
                far = sorted((1e9 if p == a else f32((players[p][0] - players[a][0]) ** 2 + (players[p][2] - players[a][2]) ** 2), p) for p in range(11 * t, 11 * t + 11))
                for n, (d, p) in enumerate(far): put(self.lists + 142924 + 200 * a + 88 * t + 8 * n, 'if', p, 0 if p == a else d), put(self.lists + 142924 + 200 * a + 178 + p, 'B', n)
        put(self.circumstances + 56, 'Q', self.bodies.shared), put(self.circumstances + 40, 'Q', 0)
        work, begun, side = self.work, self.r.random() < 0.3, s['side']
        put(work + 8, 'i', begun), put(self.squad[me // 11] + 46826, 'B', 0)   # no team mate named by the plan
        done = m.call(WHERE, work, self.vector, self.circumstances)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        target = whole(self.vector, '3f')
        looks = m.call(LOOKS, work, self.circumstances, self.vector, self.vector + 16)
        eyes = whole(self.vector + 16, '3f')
        pace = m.call(PACE, work, self.circumstances, self.vector)
        if not (looks.ok and pace.ok): sys.exit('the original stopped: ' + looks.stop + pace.stop)
        now = m.call(0x140A75BE0, self.data(me)).rax & 0xFFFFFFFF
        given = struct.pack(GIVEN, s['owner'], s['next'], 1, s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row), me, side, now, begun)
        return given, struct.pack(OUT, *target, *eyes, pace.rax & 0xFFFFFFFF)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Holds(m, r), [], collections.Counter()
    for _ in range(int(count)):
        frames.append(k.walks(k.crowd()))
        seen[struct.unpack_from('<i', frames[-1][1], 24)[0]] += 1
    print('paces', dict(seen))
    return compare(library, 'keeper_after_catch', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)], near=2e-4)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
