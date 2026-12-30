#!/usr/bin/env python3
"""Where a player meets the ball, against the original's function, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: ball_meeting_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
ball_meeting.h: meets against 0x140677700, about_to_have against its part of 0x140457290. How long a run takes is made up on both sides: a time for the distance and the pace.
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

MEETS, VIEW, RUNS, SOONEST, DIRECTION, BETWEEN, MEASURES = 0x140677700, 0x140676A50, 0x1406B9270, 0x1406B3D60, 0x14046F230, 0x140474C40, 10920
POINTS = 160
GIVEN, OUT = '<' + BOARD + f'22f{3 * POINTS}f6f73i12f', '<6i3f'
three = lambda *v: tuple(f32(x) for x in v)
level = lambda a, b: math.hypot(a[0] - b[0], a[2] - b[2])


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Walks(m, r), [], collections.Counter(), r.choice
    put, lists, info, log, ball, registry, shared = k.bodies.put, k.lists, k.info, k.log, k.ball, k.bodies.registry, k.bodies.shared
    view, out, runner = m.synthetic('view', 256), m.synthetic('met', 64), m.synthetic('runner', 64)
    for at in (view, out, runner): m.define(at, bytes(64), 'made up', 'made up')
    m.define(view, bytes(256), 'made up', 'made up')
    made = {}

    def runs(e) -> None:   # seconds for the distance, to a place that both sides ask for
        stack = lambda n, kind: struct.unpack('<' + kind, m.read(m.reg('rsp') + 0x28 + 8 * n, struct.calcsize(kind)))
        to, pace = struct.unpack('<3f', m.read(stack(0, 'Q')[0], 12)), m.reg('r9') & 0xffffffff
        seconds = f32(f32(f32(level(to, made['place'])) * made['slow'][0]) + f32(made['slow'][1] * (5 - pace)))
        put(m.reg('rdx'), 'f', seconds)
        e.reg('rax', int(level(to, made['place']) < 60))
    m.replace(RUNS, runs), m.replace(SOONEST, lambda e: e.reg('rax', made['trap'] if m.reg('rdx') & 0xffffffff == 7 else made['tackle']))
    m.mu.ctl_flush_tb()
    pitch = m.read(m.pointer(registry + MEASURES), 128)
    line, wide = struct.unpack('<2f', pitch[:8])
    touches = m.pointer(shared + 224)
    run = touches + 6408 + 800 * k.whole(touches + 12812)[0]
    near = lambda at, far: three(at[0] + r.uniform(-far, far), 0, at[2] + r.uniform(-far, far))
    flip = lambda p: int(r.random() < p)
    ends = [m.synthetic(f'end {n}', 16) for n in (0, 1)]
    for at in ends: m.define(at, bytes(16), 'made up', 'made up')

    def direction(a: tuple, b: tuple) -> float:
        put(ends[0], '3f', *a), put(ends[1], '3f', *b), m.call(BETWEEN, ends[0], out, ends[1])
        return k.whole(out, 'f')[0]
    for _ in range(int(count)):
        at, way, speed, up = [r.uniform(-50, 50), pick((0.11, 0.11, r.uniform(0.11, 3))), r.uniform(-32, 32)], r.uniform(0, 2 * math.pi), pick((0, 3, 8, 14, 25)), pick((0, 0, r.uniform(-6, 12)))
        start_up, path = up, []
        for _ in range(POINTS):
            path.append(three(*at)); at[0] += speed / 54 * math.sin(way); at[2] += speed / 54 * math.cos(way); at[1] += up / 54; up -= 9.8 / 54; speed *= 0.995
            if at[1] < 0.11: at[1], up = 0.11, abs(up) * 0.6 if abs(up) > 1 else 0
        place, velocity = path[0], three((path[1][0] - path[0][0]) * 54, start_up, (path[1][2] - path[0][2]) * 54)
        me = r.randrange(22); side = me // 11
        rival = 11 * (1 - side) + r.randrange(11)
        spots = [near(pick((place, path[r.randrange(0, 80)])), pick((1, 3, 8, 20))) for _ in range(22)]
        step = [three(r.uniform(-0.14, 0.14) * q, 0, r.uniform(-0.14, 0.14) * q) for q in (pick((0, 0.5, 1, 1)) for _ in range(22))]
        face, gait = [f32(pick((r.uniform(0, 360), (math.degrees(way) + 180 + r.uniform(-20, 20)) % 360))) for _ in range(22)], [r.randrange(1, 6) for _ in range(22)]
        busy = pick((0.1, 0.5))
        action = [pick((2, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 14, 18, 56, 21)) if flip(busy) else 2 for _ in range(22)]
        if flip(0.6): action[rival] = pick((2, 4, 4, 5, 6, 7, 7, 18, 18, 9))
        played = [r.randrange(0, 40) for _ in range(22)]; touch = [pick((0, n + r.randrange(0, 25), r.randrange(0, 40))) for n in played]
        work = [pick((1, 5, 5, 16, 51, 52, 62, 63)) for _ in range(22)]
        aim = [pick((path[r.randrange(0, 60)], path[r.randrange(0, 60)], near(spots[p], 5))) for p in range(22)]
        size, jump = [r.randrange(160, 205) for _ in range(22)], [r.randrange(40, 100) for _ in range(22)]
        ball_way = [f32(pick((r.uniform(0, 360), (math.degrees(way) + r.uniform(-40, 40)) % 360))) for _ in range(22)]
        holder = pick((255, 255, rival, rival, rival, me, r.randrange(22)))
        owner = pick((holder, 255))
        kind, since, receiver = pick((1, 1, 2, 3, 4, 5, 6, 7, 12, 16)), pick((r.randrange(0, 12), r.randrange(0, 80))), pick((255, me, me, r.randrange(22)))
        restart, pass_kind = pick((0, 0, 0, 2)), pick((0, 0, 1, 3, 4))
        meant = near(path[r.randrange(0, 60)], pick((0.3, 3, 10))); meant = (meant[0], f32(r.uniform(-1, 3)), meant[2])
        first = [pick((rival, r.randrange(11) + 11 * t, 255)) if t != side else pick((me, r.randrange(11) + 11 * t, 255)) for t in (0, 1)]
        keepers, attack = [11 * t + r.randrange(11) for t in (0, 1)], pick((1, -1))
        has, spot, late = pick((0, 1, side, side)), pick((255, rival, holder, r.randrange(22))), pick((0, 0, r.randrange(0, 30)))
        sent, closes, marks = flip(0.1), flip(0.3), [pick((255, 0, receiver, r.randrange(22))) for _ in range(22)]
        before, how, plan, low = pick((path[r.randrange(0, 60)], near(spots[me], 6))), pick((0, 0, 2, 2, 3, 4, 5, 6)), pick((0, 0, 0, 18, 21, 22, 24, 25)), flip(0.2)
        goes_on, offset, hands = f32(pick((-1, r.uniform(0, 360)))), pick((three(0, 0, 0), three(r.uniform(-1, 1), 0, r.uniform(-1, 1)))), flip(0.1)
        soon = [pick((r.randrange(0, 80), r.randrange(0, 250))) for _ in range(22)]
        trap, tackle = r.randrange(0, 45), r.randrange(0, 25)
        pace_kmh, routed = f32(pick((0, 4, 11, 16, 25))), flip(0.85)
        shown, skill_turn = flip(0.4), f32(pick((r.uniform(-180, 180), 1000)))
        special = pick(('', '', 'races', 'races', 'skill', 'touch'))   # rules that made-up cases seldom reach
        if special == 'races':
            work[me], has = 5, side
            aim[me] = path[r.randrange(0, 90)]
            if flip(0.5): soon = [n + 40 for n in soon]
        elif special == 'skill':
            holder, owner, action[rival], played[rival] = rival, 255, 18, r.randrange(0, 30)
            spots[me], spots[rival], touch[rival], goes_on = near(place, 3), near(place, 2), played[rival] + r.randrange(0, 12), f32(r.uniform(0, 360))
        elif special == 'touch':
            action[me], played[me] = pick((4, 5, 6, 7, 8, 9, 10)), r.randrange(0, 20)
            touch[me] = played[me] + r.randrange(0, 20)
            spots[me], since, holder = near(path[touch[me] - played[me] + 1], 2), r.randrange(0, 60), pick((255, me, rival))
        pace, not_before = pick((4, 4, 3, 2, 1)), pick((0, 0, r.randrange(0, 80)))
        made.update(place=spots[me], slow=(f32(r.uniform(0.1, 0.25)), f32(r.uniform(0, 0.2))), trap=trap, tackle=tackle)

        put(info + 4456, '2i', 0, 1), put(info + 4504, '2i', 3000, 1000), m.write(info + 5960, b'\1' * 22)
        put(ball + 10568, '3f', *velocity), put(out, '3f', *velocity), m.call(DIRECTION, out, out + 16), put(ball + 10564, 'f', *k.whole(out + 16, 'f')), put(ball + 10156, '3f', *meant)
        for n in range(250): put(ball + 136 + 40 * n, '3f', *path[min(n, POINTS - 1)])
        put(log, '3i', kind, 0, 0), put(log + 16, 'i', 3000 - since), put(log + 28, 'i', restart), put(log + 56, '2i', *(divmod(receiver, 11) if receiver < 22 else (2, 255))), put(log + 64, 'i', pass_kind)
        put(run, 'i', 8), put(run + 20, 'i', 10), put(run + 28, '2i', *divmod(owner, 11) if owner < 22 else (2, 255))
        put(lists + 149560, 'i', spot), put(lists + 155664, 'i', holder), put(lists + 141524, 'f', 270.0), put(lists + 141528, 'f', 90.0)
        for t in (0, 1):
            sign = attack * (1 - 2 * t)
            put(k.squad[t] + 120, 'i', first[t]), put(k.squad[t] + 592, 'fbB', 90.0 if sign > 0 else 270.0, sign, t == has), put(k.squad[t] + 1700, '11i', *[late] * 11), put(k.squad[t] + 41632, '11i', *[58 if sent else 50] * 11)
            put(k.squad[t] + 42312, '4i', *((me, 99, 99, 99) if closes else (99,) * 4)), put(k.squad[t] + 1368, '11i', *marks[11 * t:11 * t + 11]), put(k.squad[t] + 19456, '11i', *(n - keepers[t] % 11 for n in range(11)))
            order = sorted(range(11 * t, 11 * t + 11), key=lambda p: level(spots[p], place))
            for i, p in enumerate(order): put(lists + 149260 + 8 * i + 88 * t, 'if', p, f32((spots[p][0] - place[0]) ** 2 + (spots[p][2] - place[2]) ** 2)), put(lists + 149438 + p, 'B', i)
        players = []
        for p in range(22):
            data, state, mind = k.data(p), k.table(6600, p), k.minds[p]
            put(state + 1, 'B', action[p]), put(state + 8, 'I', 0x800 * shown), put(state + 26, '2H', played[p], touch[p]), put(state + 64, 'B', gait[p]), put(state + 96, 'f', skill_turn), put(state + 284, 'f', ball_way[p])
            put(data + 4, 'B', 0), put(data + 8, '3f', *aim[p]), put(data + 1364, 'f', face[p]), put(data + 1372, '3f', *spots[p]), put(data + 1396, '3f', *step[p]), put(data + 1456, 'i', gait[p]), put(data + 1488, 'i', work[p])
            put(data + 264, 'B', 0), put(data + 1012, 'B', 1), put(data + 1020, 'f', pace_kmh)
            put(mind + 32, 'i', plan), put(mind + 300, 'f', goes_on), put(mind + 4775, 'B', size[p]), put(mind + 4796, '3f', *offset), put(mind + 5140, '3f', *before), put(mind + 5152, '3f', *before), put(mind + 5176, 'i', soon[p]), put(mind + 5192, 'i', how)
            put(mind + 5204, '4B', 0, 0, 0, 3 * low), put(k.stats[p] + 44, 'B', jump[p]), put(k.stats[p] + 49, 'B', size[p]), put(lists + 149460 + 4 * p, 'f', direction(place, spots[p]))
            players.append((*spots[p], *step[p], *aim[p], face[p], action[p], 100, 0, played[p], touch[p], 0, 0, work[p], gait[p], size[p], jump[p]))
        if holder < 22:   # a man with the ball has a route; whether it has an end told apart from it
            put(k.data(holder) + 4, 'B', int(routed)), put(k.data(holder) + 24, '3f', *aim[holder]), put(lists + 141524 + 88 * me + 4 * holder + 5800, 'f', direction(spots[me], spots[holder]))
        rival_first = first[1 - side]
        if rival_first < 22: put(lists + 142924 + 200 * me + 178 + rival_first, 'B', 0), put(lists + 142924 + 200 * me + 8 * (11 if rival_first > 10 else 0) + 4, 'f', f32((spots[me][0] - spots[rival_first][0]) ** 2 + (spots[me][2] - spots[rival_first][2]) ** 2))
        put(runner, 'i', me), m.call(VIEW, view, shared, runner, hands, 0), put(view + 104, 'i', pace), put(view + 120, 'i', not_before)
        put(out, '10i', 0, 6, *(0,) * 8)
        if not (done := m.call(MEETS, out + 48, shared, view, out, runner, max_insns=20_000_000)).ok: sys.exit('the original stopped: ' + done.stop)
        found, carried, skill, own, met_how, _, met_frames = k.whole(out, '4B3i'); there = k.whole(out + 16, '3f')
        whole = (me, late, holder, *first, *keepers, has, spot, kind, since, restart, pass_kind, receiver, sent, closes, how, plan, low, hands, trap, tackle, sum(pace_kmh > v for v in (0.05, 8, 13.5, 22)), routed, shown,
                 abs(skill_turn) <= 180, pace, not_before, 0, *soon, *marks)
        real = (attack, -attack, *before, goes_on, *offset, skill_turn, *made['slow'])
        frames.append((struct.pack(GIVEN, owner, 255, 1, 3000, 0.0, 0.0, 0.0, *(v for p in players for v in p), *(v for p in range(22) for v in (p, 0.0)), *ball_way, *(v for p in path for v in p), *velocity, *meant, *whole, *real),
                       struct.pack(OUT, found, carried, skill, own, met_how, met_frames, *there)))
        seen[special] += 1
        seen['own touch' if own else f'comes {met_how}' if carried else 'found' if found else 'never'] += 1
    print(dict(seen))
    return compare(library, 'ball_meeting', [frames], GIVEN, OUT, store, [pitch])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
