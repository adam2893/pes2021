#!/usr/bin/env python3
"""Which side a ball counts for that nobody has, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: possession_side_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
possession.h: side_with_ball(FreeBall) against 0x1404FE9C0 with 0x1404F4BE0, asked for both sides. Not made up: restarts, and a player who has just let the ball by in a trap of kind 4.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import f32
from way_plan_check import Walks

SETTLES = 0x1404FE9C0
GIVEN, OUT = '<6if9fif3f2ifif3ff', '<i'
three = lambda *v: tuple(f32(x) for x in v)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Walks(m, r), [], collections.Counter(), r.choice
    put, lists, info, log, ball = k.bodies.put, k.lists, k.info, k.log, k.ball
    side_of = m.synthetic('side', 28672)
    m.define(side_of, bytes(28672), 'made up', 'made up')
    near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
    flip = lambda p: int(r.random() < p)
    for _ in range(int(count)):
        has, ups = r.randrange(2), pick(((1, -1), (-1, 1)))
        place = three(r.uniform(-52, 52), pick((0.11, 0.11, r.uniform(0.11, 3), r.uniform(1.4, 6))), r.uniform(-33, 33))
        speed, way = pick((0, 3, 12, 25)), r.uniform(0, 2 * math.pi)
        velocity = three(speed * math.sin(way), r.uniform(-5, 5), speed * math.cos(way))
        peak, bounced, kind, cross = f32(pick((0.11, r.uniform(0.11, 8)))), flip(0.5), pick((1, 1, 2, 3, 3, 4, 5, 7, 12, 16)), flip(0.3)
        since, toucher = pick((r.randrange(0, 12), 2 + 5 * r.randrange(1, 24), 2 + 5 * r.randrange(1, 24), r.randrange(0, 130))), pick((r.randrange(22), r.randrange(22), r.randrange(22), 255))
        next_place = near(place, pick((1, 15)))
        side = pick((1 - has, 1 - has, 1 - has, has))
        him, other = 11 * side + r.randrange(11), 11 * (1 - side) + r.randrange(11)
        places = {him: near(pick((place, next_place)), pick((1, 3, 10))), other: near(pick((place, next_place)), pick((1, 3, 10, 25)))}
        soon = f32(r.uniform(0, 60)); times = {him: soon, other: f32(max(0, soon + r.uniform(-20, 200) * pick((0.3, 1))))}
        first = {t: pick((him, 11 * t + r.randrange(11))) if t == side else other for t in (0, 1)}
        action, given_up = pick((2, 3, 5, 7, 7, 9, 10, 8)), flip(0.3)
        keeps, frame = flip(0.2), r.randrange(1000, 5000)

        put(info + 4456, '2i', 0, 1), put(info + 4504, '2i', frame, 1000), put(info + 5460, '3i', 0, 0, 0), m.write(info + 5960, b'\1' * 22)
        put(ball, '3f', 0, peak, 0), put(ball + 128, 'B', bounced), put(ball + 136, '3f', *place), put(ball + 10568, '3f', *velocity)
        put(log, '3i', kind, *((toucher // 11, toucher % 11) if toucher < 22 else (2, 255))), put(log + 16, 'i', frame - since), put(log + 28, 'i', 0), put(log + 45, 'B', 0), put(log + 64, 'i', pick((3, 4)) if cross else pick((0, 1, 2, 5)))
        put(lists + 149548, '3f3i', *next_place, him, him, 0), put(lists + 155676, 'i', 255)
        for t in (0, 1):
            squad, row = k.squad[t], [first[t]] + [p for p in range(11 * t, 11 * t + 11) if p != first[t]]
            put(squad + 596, 'b', ups[t]), put(squad + 597, 'B', t == has), put(squad + 120, 'i', other if t != side else first[t]), put(squad + 19412, '11i', *range(1, 12))
            put(squad + 19456, '11i', *(0 if keeps and 11 * t + n == him else 1 + n for n in range(11)))
            for i, p in enumerate(row): put(lists + 149568 + 88 * t + 8 * i, 'if', p, times.get(p, 240)), put(lists + 149568 + 178 + p, 'B', i)
        for p in range(22):
            put(k.minds[p] + 5232, 'B', 0), put(k.table(6600, p) + 1, 'B', action if p == him else 2), put(k.table(6600, p) + 8, 'I', 0x400200 if p == him and given_up else 0)
            put(k.data(p) + 1372, '3f', *places.get(p, (0, 0, 0)))
        far = lambda a, b: f32(f32(f32(a[2] - b[2]) ** 2) + f32(f32(a[0] - b[0]) ** 2))
        put(lists + 149438 + him, 'B', 3), put(lists + 149260 + 88 * side + 24, 'if', him, far(place, places[him])), put(lists + 149460 + 4 * him, 'f', k_way(k, place, places[him]))
        for a, b in ((him, other), (other, him)): put(lists + 142924 + 200 * a + 178 + b, 'B', 2), put(lists + 142924 + 200 * a + 88 * (b // 11) + 16, 'if', b, far(places[a], places[b]))
        after = []
        for t in (0, 1):
            put(side_of + 8, 'i', t), put(side_of + 27976, '2Q', k.bodies.shared, k.squad[t])
            if not (done := m.call(SETTLES, side_of)).ok: sys.exit('the original stopped: ' + done.stop)
            after.append(k.whole(k.squad[t] + 597, 'B')[0]), put(k.squad[t] + 597, 'B', t == has), put(k.squad[t] + 596, 'b', ups[t])
        if after[0] == after[1]: sys.exit('both sides or none')
        plays = int(action in (7, 8, 9, 10) and not given_up)
        frames.append((struct.pack(GIVEN, has, since, kind, toucher // 11 if toucher < 22 else 2, kind == 3 and cross, bounced, peak, *place, *velocity, *next_place, him, times[him], *places[him], plays, keeps, ups[side], other, times[other], *places[other], 54.0),
                       struct.pack(OUT, after[1])))
        seen['changes' if after[1] != has else 'stays', 'late' if since >= 9 else 'at once'] += 1
    print(dict(seen))
    return compare(library, 'side_with_ball', [frames], GIVEN, OUT, store, [])


def k_way(k: Walks, a: tuple, b: tuple) -> float:   # the game's own direction from one place to another
    k.bodies.put(k.vector, '3f', *a), k.bodies.put(k.vector + 32, '3f', *b), k.m.call(0x140474C40, k.vector, k.vector + 16, k.vector + 32)
    return k.whole(k.vector + 16, 'f')[0]


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
