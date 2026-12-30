#!/usr/bin/env python3
"""Where the ball is played next, by whom, and who is expected to have it while nobody has it, against the original's functions, with made-up situations inside a frame of a match. Research
tool (docs/me/slice-c.md).

usage: next_play_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
next_play.h: played_next against 0x1404626A0, then next_at_ball against 0x140461420 with 0x140461C10. The place where a player would meet the ball (made up in the original's record) is what
meets_ball() says. Not made up: a trap of kind 3, which lets the ball by, one given up, and what the original remembers of a player who goes for the ball (mind +5204 to +5207).
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import f32
from save_judge_check import BOARD
from way_plan_check import Walks

PLACES, SETTLES, ROSTER, DIRECTION = 0x1404626A0, 0x140461420, 0x140A489D0, 0x14046F230
POINTS = 120
GIVEN, OUT = '<' + BOARD + f'22i{3 * POINTS}f3ffi3fi2f3f2i4i3f2i2i', '<3f2i'
three = lambda *v: tuple(f32(x) for x in v)
level = lambda a, b: math.hypot(a[0] - b[0], a[2] - b[2])


def meets(path: list, place: tuple) -> tuple:   # next_play.cpp: meets_ball
    for n in range(249):
        at = path[min(n, POINTS - 1)]
        if at[1] <= 1 and level(at, place) <= 28 / 3.6 / 54 * n + 0.5: return at
    return path[-1]


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Walks(m, r), [], collections.Counter(), r.choice
    put, lists, info, log, ball, registry = k.bodies.put, k.lists, k.info, k.log, k.ball, k.bodies.registry
    world, about = m.synthetic('world', 1536), m.synthetic('about', 1536)
    for at in (world, about): m.define(at, bytes(1536), 'made up', 'made up')
    vector = m.synthetic('vector', 32); m.define(vector, bytes(32), 'made up', 'made up')
    put(world, 'Q', info), put(world + 32, 'Q', ball), put(world + 56, 'Q', m.pointer(k.bodies.shared + 224)), put(about + 8, 'Q', world), put(about + 1288, 'Q', lists)
    for p in range(22): put(world + 64 + 8 * p, 'Q', k.data(p)), put(world + 240 + 8 * p, 'Q', k.minds[p]), put(world + 416 + 8 * p, 'Q', k.table(6600, p))
    for t in (0, 1): put(world + 592 + 8 * t, 'Q', m.call(ROSTER, registry, t).rax), put(world + 608 + 8 * t, 'Q', k.squad[t])
    touches = m.pointer(k.bodies.shared + 224)
    run = touches + 6408 + 800 * k.whole(touches + 12812)[0]
    near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
    flip = lambda p: int(r.random() < p)
    for _ in range(int(count)):
        at, way, speed, up = [r.uniform(-50, 50), pick((0.11, 0.11, r.uniform(0.11, 4))), r.uniform(-32, 32)], r.uniform(0, 2 * math.pi), pick((0, 3, 12, 25)), pick((0, 0, r.uniform(-6, 9)))
        start_up, path = up, []
        for _ in range(POINTS):
            path.append(three(*at)); at[0] += speed / 54 * math.sin(way); at[2] += speed / 54 * math.cos(way); at[1] += up / 54; up -= 9.8 / 54
            if at[1] < 0.11: at[1], up = 0.11, 0
        place, velocity = path[0], three(speed * math.sin(way), start_up, speed * math.cos(way))
        peak, bounced = f32(pick((0.11, r.uniform(0.11, 6)))), flip(0.5)
        next_place = near(path[r.randrange(0, 60)], pick((0.5, 6, 15)))
        men = [11 * t + r.randrange(11) for t in (0, 1)]
        places = [near(pick((place, next_place)), pick((2, 6, 15, 40))) for _ in range(22)]
        step = [three(r.uniform(-0.1, 0.1) * q, 0, r.uniform(-0.1, 0.1) * q) for q in (pick((0, 1, 1)) for _ in range(22))]
        face, gait = [f32(r.uniform(0, 360)) for _ in range(22)], [r.randrange(1, 6) for _ in range(22)]
        for p in range(22):   # some run to where they meet the ball
            to = meets(path, places[p])
            if flip(0.5) and (far := level(to, places[p])) > 0.01: step[p] = three((to[0] - places[p][0]) / far * 0.09, 0, (to[2] - places[p][2]) / far * 0.09)
        action = [pick((2, 2, 2, 3, 5, 7, 8, 9, 10, 56, 72, 15, 87)) if flip(0.4) else 2 for _ in range(22)]
        played = [r.randrange(0, 30) for _ in range(22)]; touch = [pick((0, n + r.randrange(0, 25), r.randrange(0, 30))) for n in played]
        work = [pick((1, 5, 52, 63)) for _ in range(22)]
        soon, order = r.uniform(0, 60), []
        for t in (0, 1):
            squad = list(range(11 * t, 11 * t + 11)); r.shuffle(squad)
            if flip(0.3): squad.remove(11 * t); squad.insert(0, 11 * t)
            order.append(list(zip(squad, sorted(f32(max(0, soon + r.uniform(-15, 15) * pick((0.2, 1, 1)) if n == 0 else soon + r.uniform(0, 100))) for n in range(11)))))
        first = [pick((order[t][0][0], order[t][0][0], men[t], 255)) for t in (0, 1)]
        kind, since, by, receiver = pick((1, 1, 2, 3, 4, 7, 12, 16)), pick((r.randrange(0, 12), r.randrange(0, 80))), r.randrange(22), pick((255, *first, r.randrange(22)))
        before = pick((255, *first, *first, receiver, r.randrange(22)))
        if flip(0.5): next_place = path[r.randrange(0, 60)]
        spot = pick((255, *first, r.randrange(22)))
        owner, held = pick((255, 255, r.choice(men), pick((0, 11)))), r.randrange(0, 20)
        if owner < 22 and flip(0.4): kind = 8
        if flip(0.1): kind = 5
        drop, lands = (path[n := r.randrange(1, 60)], n) if flip(0.3) else (three(0, -1, 0), 0)
        meant = near(path[r.randrange(0, 60)], pick((1, 6, 20))) if flip(0.7) else three(0, -1, 0)
        aim = [pick((path[r.randrange(0, 60)], near(places[p], 5))) for p in range(22)]
        action = [21 if flip(0.03) else a for a in action]
        gave_up = [int(a in (8, 9, 10) and flip(0.2)) for a in action]
        size = [r.randrange(160, 205) for _ in range(22)]
        has, frame, lines = pick((0, 1, 2)), r.randrange(1000, 5000), tuple(f32(pick((next_place[0] + r.uniform(-15, 15), r.uniform(-50, 50)))) for _ in range(2))

        put(info + 4456, '2i', 0, 1), put(info + 4504, '2i', frame, 1000), m.write(info + 5960, b'\1' * 22)
        put(ball, '3f', 0, peak, 0), put(ball + 128, 'B', bounced), put(vector, '3f', *velocity), m.call(DIRECTION, vector, vector + 16), put(ball + 10564, 'f3f', *k.whole(vector + 16, 'f'), *velocity), put(ball + 28, '3f', *drop), put(ball + 64, 'i', lands), put(ball + 10156, '3f', *meant)
        for n in range(250): put(ball + 136 + 40 * n, '3f', *path[min(n, POINTS - 1)])
        put(log, '3i', kind, by // 11, by % 11), put(log + 16, 'i', frame - since), put(log + 56, '2i', *((receiver // 11, receiver % 11) if receiver < 22 else (2, 255)))
        put(lists + 149548, '3f3i', *next_place, spot, before, 0), put(lists + 155676, 'i', owner)
        put(run, 'i', 55 if owner > 21 else 0), put(run + 20, 'i', held), put(run + 28, '2i', *divmod(owner, 11) if owner < 22 else (2, 255))
        for t in (0, 1):
            put(k.squad[t] + 596, 'b', 1 - 2 * t), put(k.squad[t] + 597, 'B', t == has), put(k.squad[t] + 120, 'i', first[t]), put(k.squad[t] + 19412, '11i', *range(11)), put(k.squad[t] + 19456, '11i', *range(11)), put(lists + 64 + 20 * t, 'f', lines[t])
            for i, (p, n) in enumerate(order[t]): put(lists + 149568 + 88 * t + 8 * i, 'if', p, n), put(lists + 149568 + 178 + p, 'B', i)
        players = []
        for p in range(22):
            data, state = k.data(p), k.table(6600, p)
            put(state + 1, 'B', action[p]), put(state + 8, 'I', 0x200 * gave_up[p]), put(state + 24, '3h', 100, played[p], touch[p]), put(state + 56, '2B', 0, 0), put(state + 64, 'B', gait[p])
            put(data + 4, 'B', 0), put(data + 8, '3f', *aim[p]), put(data + 1364, 'f', face[p]), put(data + 1372, '3f', *places[p]), put(data + 1396, '3f', *step[p]), put(data + 1456, 'i', gait[p]), put(data + 1488, 'i', work[p])
            put(k.minds[p] + 5128, '3f', *meets(path, places[p])), put(k.minds[p] + 5140, '3f', *meets(path, places[p])), put(k.minds[p] + 5204, '4B', 0, 0, 0, 0), put(k.minds[p] + 4775, 'B', size[p])
            players.append((*places[p], *step[p], *aim[p], face[p], action[p], 100, 0, played[p], touch[p], 0, 0, work[p], gait[p], size[p], 40))
        for rule in (PLACES, SETTLES):
            if not (done := m.call(rule, about)).ok: sys.exit('the original stopped: ' + done.stop)
        *there, who, after = k.whole(lists + 149548, '3f2i')
        frames.append((struct.pack(GIVEN, owner, 255, 1, frame, *next_place, *(v for p in players for v in p), *(v for row in order for v in (x for pair in row for x in pair)), *gave_up, *(v for p in path for v in p), *velocity, peak, bounced, *drop, lands, lines[0], lines[1],
                                   *next_place, spot, before, since, kind, by // 11, receiver, *meant, held, has, *first), struct.pack(OUT, *there, who, after)))
        seen['somebody has it' if owner < 22 else 'played by nobody' if who > 21 else 'by the same' if who == spot else 'by another'] += 1
        seen['nobody' if after > 21 else 'as before' if after == before else 'the first of a side' if after in first else 'another'] += 1
    print(dict(seen))
    return compare(library, 'next_play', [frames], GIVEN, OUT, store, [])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
