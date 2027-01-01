#!/usr/bin/env python3
"""A goalkeeper with the ball in his hands walks up in his area, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_after_catch_check.py <library> <exe> <image> <ucrtbase.img> <count of situations> <seed> [<calls to write>]
       keeper_after_catch_check.py area <library> <exe> <image with a goalkeeper who holds the ball> <ucrtbase.img> <that goalkeeper> <count of situations> <seed> [<calls to write>]
keeper_after_catch.h: way_after_catch against 0x1409E8880 (where to), 0x1409E86C0 (what he looks at) and 0x1409E8DE0 (how fast); way_by_stick against 0x1409E8F50. Everybody is on the pitch. area: keep_in_area against 0x142103A20.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from keeper_place_check import PLAYERS, WORLD, Places, f32, three
from save_judge_check import BOARD

WHERE, LOOKS, PACE, BY_STICK, WORK = 0x1409E8880, 0x1409E86C0, 0x1409E8DE0, 0x1409E8F50, 84704   # the last one: the work in the player's unit
RUNS, SPRINTS = 0x46, 0x47   # a user's commands
GIVEN = '<' + BOARD + 'if2i'
STICK = '<' + BOARD + 'ifii'
OUT = '<6fi'
AVOIDS, PLACE = 0x142103A20, 1372   # the second: in a player's data
WISH, KEPT = '<7fi', '<3fi'


class Holds(Places):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.work, self.command = m.synthetic('the work of walking up', 64), m.synthetic('a command', 64)
        for at in (self.work, self.command): m.define(at, bytes(64), 'made up', 'made up')
        m.write(self.work, m.read(m.pointer(PLAYERS) + WORK, 8))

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

    def steered(self, s: dict) -> tuple[bytes, bytes]:
        m, r, put, whole, me, side = self.m, self.r, self.bodies.put, self.whole, s['me'], s['side']
        way, sprints, half = r.choice((r.randrange(0, 360), r.randrange(0, 5) * 90 % 360)), r.random() < 0.4, self.half[0]
        at = -side * (half - r.uniform(0, 24)), r.uniform(-24, 24)
        s['players'][me] = three(at[0], 0, at[1])
        players, _, _ = self.lay_out(s)
        put(self.circumstances + 56, 'Q', self.bodies.shared), put(self.circumstances + 40, 'Q', self.command)
        put(self.command, 'B', SPRINTS if sprints else RUNS), put(self.command + 4, 'I', way | r.randrange(1, 128) << 9)
        done = m.call(BY_STICK, self.work, self.circumstances, self.decided, 0, self.vector, self.vector + 32, self.vector + 36, self.vector + 40)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        target, pace = whole(self.vector, '3f'), whole(self.vector + 32, 'i')[0]
        if not m.call(LOOKS, self.work, self.circumstances, self.vector, self.vector + 16).ok: sys.exit('the original stopped')
        put(self.circumstances + 40, 'Q', 0)
        given = struct.pack(STICK, s['owner'], s['next'], 1, s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row), me, side, way, sprints)
        return given, struct.pack(OUT, *target, *whole(self.vector + 16, '3f'), pace)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Holds(m, r), [], collections.Counter()
    for _ in range(int(count)):
        frames.append(k.walks(k.crowd()))
        seen[struct.unpack_from('<i', frames[-1][1], 24)[0]] += 1
    print('paces', dict(seen))
    steered = [k.steered(k.crowd()) for _ in range(int(count))]
    pitch = [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'keeper_after_catch', [frames], GIVEN, OUT, store, pitch, near=2e-4) | compare(library, 'keeper_by_stick', [steered], STICK, OUT, store, pitch, near=2e-4)


def area(library: str, exe: str, image: str, crt: str, player: str, count: str, seed: str, store: str | None = None) -> int:
    m, r, me = MatchFrames(exe, image, crt), random.Random(int(seed)), int(player)
    into_a_frame(m, AVOIDS, lambda: struct.unpack('<i', m.read(m.reg('r8') + 4, 4))[0] == me)
    unit, request, think, world = m.reg('rcx'), m.reg('rdx'), m.reg('r8'), m.pointer(WORLD)
    his, side = m.pointer(world + 40 * 0xBF + 40 * me) + PLACE, 1.0 if me < 11 else -1.0
    pitch, frames, seen = m.read(m.pointer(world + 0x2AA8), 88), [], collections.Counter()
    for _ in range(int(count)):
        place = three(-side * (52.5 - r.uniform(-1, 20)), 0, r.uniform(-24, 24))
        far = r.choice((0, 0.3, 1.5, 6))
        target, pace = three(place[0] + r.uniform(-far, far), 0, place[2] + r.uniform(-far, far)), r.choice((0, 0, 1, 2, 4))
        m.write(his, struct.pack('<3f', *place)), m.write(request + 32, struct.pack('<3f', *target)), m.write(request + 92, struct.pack('<i', pace))
        if not (done := m.call(AVOIDS, unit, request, think)).ok: sys.exit('the original stopped: ' + done.stop)
        after = m.read(request + 32, 12) + m.read(request + 92, 4)
        frames.append((struct.pack(WISH, *place, side, *target, pace), after))
        seen['kept in' if after[:12] != struct.pack('<3f', *target) else 'as asked', struct.unpack_from('<i', after, 12)[0] - pace] += 1
    print(dict(seen))
    return compare(library, 'keeper_in_area', [frames], WISH, KEPT, store, [pitch])


if __name__ == '__main__':
    sys.exit(area(*sys.argv[2:]) if sys.argv[1] == 'area' else main(*sys.argv[1:]))
