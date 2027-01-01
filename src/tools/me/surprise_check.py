#!/usr/bin/env python3
"""Whether something that happens to the ball surprises a player, and with which movement (surprise_choice.h), against the original's 0x140784DF0, 0x140785420 and 0x140783FF0, with made-up pitches inside
a frame of a match. Research tool (docs/me/slice-c.md).

usage: surprise_check.py <library> <exe> <image> <ucrtbase.img> <cases> <seed> [<calls to write>]
Given instead of computed: whether his action lets him (0x1407859B0), his last steps (0x141EB50B0) and his feet (0x141EB51A0).
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from contact_follow import GENERATOR
from duel_check import SIZE
from port_check import ACTION, ACTION_B, ACTION_STATE, PLAYER_DATA, PLAYERS, REGISTRY, TEAM_DATA, direction_between, situation_of
from save_judge_check import BOARD

LOST, TRIAL, CHOOSE, MAY_BEGIN, MEAN_STEP, JOINT, CLASS_OF, PERSON, NOBODY = 0x140784DF0, 0x140785420, 0x140783FF0, 0x1407859B0, 0x141EB50B0, 0x141EB51A0, 0x1406D9010, 0x140A62FE0, 0x140A60500
CHOICES, HAS_CLIP, CLIP_OF, DIRECTION = 0x1406ABBA0, 0x1406ABDD0, 0x1406ABB30, 0x140439E50
NEIGHBOURS, BEARINGS, OWN, SURPRISE = 142924, 141524 + 5800, 2760, 20
GIVEN = BOARD + '44f' + 5 * '2i' + 8 * '4i' + '4i' + 22 * '2i3f' + '3f3f6f' + 11 * 'if' + '3f' + '360f' + 'I'
RESULT = '<2iI' + '6iI'


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    u, pick, flip = r.uniform, r.choice, lambda p: r.random() < p
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    put = lambda at, form, *v: m.write(at, struct.pack('<' + form, *v))
    get = lambda at, form: struct.unpack('<' + form, m.read(at, struct.calcsize('<' + form)))
    moved = lambda at, way, far: (f32(at[0] + far * math.sin(math.radians(way))), 0.0, f32(at[2] + far * math.cos(math.radians(way))))
    level = lambda a, b: (a[0] - b[0]) ** 2 + (a[2] - b[2]) ** 2
    recorded = lambda v: int(max(-32768.0, min(32767.0, v * 16)))
    registry = m.pointer(REGISTRY)
    ball, info = m.pointer(registry + 64), m.pointer(registry + 624)
    data = [m.pointer(registry + PLAYER_DATA + 40 * p) for p in range(22)]
    state = [m.pointer(registry + ACTION_STATE + 40 * p) for p in range(22)]
    mind = [m.pointer(registry + ACTION_B + 40 * p) for p in range(22)]
    team = [m.pointer(registry + TEAM_DATA + 40 * t) for t in (0, 1)]
    objects = [m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION) for p in range(22)]
    lists, shared = situation_of(m, 0), m.pointer(m.pointer(PLAYERS) + 2016)
    log = m.pointer(shared + 224)
    rate = 54.0
    request, out, cells = (m.synthetic(name, 512) for name in ('request', 'choice', 'cells'))
    for at in (request, out, cells): m.define(at, bytes(512), 'made up', 'made up')
    who = [m.call(PERSON, shared, p).rax for p in range(22)] + [m.call(NOBODY).rax]
    choices, given = m.call(CHOICES).rax, {}

    def gives(table: str):
        def give(e) -> None:
            at = m.reg('rdx')
            m.write(at, struct.pack('<3f', *given[table][m.reg('r8') & 0xFFFFFFFF])), m.reg('rax', at)
        return give
    m.replace(MAY_BEGIN, lambda e: m.reg('rax', 1)), m.replace(MEAN_STEP, gives('steps')), m.replace(JOINT, gives('joints'))
    m.mu.ctl_flush_tb()
    m.checkpoint()
    frames, seen = [], collections.Counter()
    for _ in range(int(count)):
        m.rewind()
        p, scene = r.randrange(22), pick(('lost', 'lost', 'lost', 'over', 'feet', 'feet', 'any'))
        own = p // 11
        others, mates = [q for q in range(22) if q // 11 != own], [q for q in range(22) if q // 11 == own and q != p]
        him = pick(others) if flip(0.97) else pick(mates)
        # Himself, the opponent and the ball between them.
        facing, kmh = f32(u(0, 360)), pick((0.0, u(0, 9), u(7, 14), u(10, 23), u(20, 31)))
        me = f32(u(-48, 48)), 0.0, f32(u(-31, 31))
        goes = facing + pick((0, r.gauss(0, 10), r.gauss(0, 60), r.gauss(0, 20)))
        step, recent = (tuple(f32(v) for v in moved((0, 0, 0), goes + turned, fast / 3.6 / rate)) for turned, fast in ((0, kmh), (r.gauss(0, 15), max(0.0, kmh + pick((0, r.gauss(0, 3), r.gauss(0, 10)))))))
        ahead = facing + r.gauss(0, 60) if scene != 'over' or flip(0.3) else goes + r.gauss(0, 18)
        his = moved(me, pick((ahead, ahead, u(0, 360))), pick((u(0.4, 1.8), u(0.4, 1.8), u(1, 4.9), u(1, 6))))
        feet_way = facing + 90 + r.gauss(0, 25)
        half = u(0.08, 0.4)
        left, right = ((lambda at: (at[0], f32(u(0.05, 0.3)), at[2]))(moved(me, feet_way + turned, half)) for turned in (180, 0))
        if flip(0.5): left, right = right, left
        if scene == 'feet':
            flight, speed = pick((facing + 180 + r.gauss(0, 60), facing + r.gauss(0, 60), u(0, 360))), u(2, 45)
            at_ball, rise = moved(moved(me, u(0, 360), u(0, 0.08)), flight, speed / 3.6 / rate * u(-4, 3)), 0.0
            height = pick((0.11, 0.11, 0.11, u(0.11, 0.6)))
        elif scene == 'over':
            flight, speed = direction_between(his, me) + r.gauss(0, 25), pick((u(8, 40), u(15, 30)))
            at_ball, height, rise = moved(his, flight, u(0, 2)), pick((u(0.3, 2), u(1, 3))), pick((u(0, 0.09), u(0, 0.05)))
        else:
            flight, speed = u(0, 360), pick((0.0, u(0, 12), u(5, 40)))
            at_ball, height, rise = moved(pick((me, me, me, his)), u(0, 360), pick((u(0, 1.4), u(0, 1.6), u(0, 4)))), pick((0.11, 0.11, u(0.1, 1.5))), pick((0.0, r.gauss(0, 0.03)))
        path = []
        for n in range(120):
            x, _, z = moved(at_ball, flight, speed / 3.6 / rate * n)
            path.append((x, f32(max(0.11, height + rise * n)), z))
        velocity = tuple(f32(rate * (b - a)) for a, b in zip(path[0], path[1])) if flip(0.95) else (0.0, 0.0, 0.0)
        places, steps, facings = [], [], []
        for q in range(22):
            at, front = (f32(u(-52, 52)), 0.0, f32(u(-33, 33))), f32(u(0, 360))
            if flip(0.12): at = moved(me, u(0, 360), u(0.3, 6))
            if q == him: front = f32((direction_between(his, me) + r.gauss(0, 60)) % 360)
            places.append(me if q == p else his if q == him else at), facings.append(facing if q == p else front)
            fast = pick((0.0, u(0, 0.02), u(0.02, 0.15), u(0.05, 0.15)))
            steps.append(step if q == p else tuple(f32(v) for v in moved((0, 0, 0), front + pick((0, r.gauss(0, 10), r.gauss(0, 90))), fast)))
        players, doing = [], []
        for q in range(22):
            action = pick((2, 2, 3, 4, 5, 7, 18, 13, 8))
            if q == him: action = {'lost': pick((13, 13, 13, 7, 7, 4, 2, 12)), 'over': pick((7, 7, 7, 18, 18, 4)), 'feet': pick((4, 5, 6, 7, 18, 18, 8)), 'any': action}[scene]
            if q == p: action = pick((2, 2, 3, 4, 5, 7, 18, 72))
            played, touch, gait = r.randrange(0, 40), pick((0, r.randrange(1, 60), r.randrange(1, 30))), pick((1, 2, 3, 3, 4, 5, 0))
            trap, trick = pick((0, 2, 5, 1, 1, 1 if scene == 'over' else 0)), pick((25, 26, 26, 3)) if scene == 'over' or flip(0.3) else pick((3, 40))
            aim = moved(places[q], facings[q] + r.gauss(0, 40), u(0.2, 1.6)) if q != him or flip(0.3) else moved(me, facing + r.gauss(0, 60), u(0, 1.7))
            way = f32(u(0, 360))
            tall = get(mind[q] + 4775, 'B')[0]
            put(state[q] + 1, 'B', action), put(state[q] + 26, '2H', played, touch), put(state[q] + 52, 'i', 0), put(state[q] + 64, 'B', gait), put(state[q] + 284, 'f', way), put(state[q] + 100, '3f', *aim)
            if action == 18: put(state[q] + 54, 'h', trick)
            put(state[q] + 56, 'B', trap)
            put(data[q] + 1364, 'f', facings[q]), put(data[q] + 1372, '3f', *places[q]), put(data[q] + 1396, '3f', *steps[q]), put(data[q] + 1456, 'i', gait), put(data[q] + 1633, 'B', 0)
            players.append([*places[q], *steps[q], way, 0, 0, facings[q], action, 0, 0, played, touch, 0, 0, 2, gait, tall, 40]), doing.append((trap, trick if action == 18 else 0, *aim))
            near = sorted((level(places[q], places[o]), o) for o in range(22) if o != q)
            rows = [[(o, d) for d, o in near if o // 11 == t] for t in (0, 1)]
            if q == p: opponents = [(o, f32(d)) for o, d in rows[1 - own]]
            rows[q // 11].append((255, 0.0))
            put(lists + NEIGHBOURS + 200 * q, 22 * 'if', *(v for part in rows for pair in part for v in pair))
            order_of = [[o for o, _ in part] for part in rows]
            m.write(lists + NEIGHBOURS + 200 * q + 178, bytes(order_of[o // 11].index(o) if o != q else 10 for o in range(22)))
            put(lists + BEARINGS + 88 * q, '22f', *(direction_between(places[q], places[o]) if o != q else 0.0 for o in range(22)))
        kept_ball = moved(path[0], u(0, 360), pick((0, u(0, 0.4))))
        squared, from_ball = [f32(level(at, kept_ball)) for at in places], [f32(direction_between(kept_ball, at)) for at in places]
        for t in (0, 1):
            for rank, q in enumerate(sorted(range(11 * t, 11 * t + 11), key=lambda q: squared[q])): put(lists + 149260 + 88 * t + 8 * rank, 'if', q, squared[q]), put(lists + 149438 + q, 'B', rank)
        put(lists + 149460, '22f', *from_ball)
        table = bytearray(m.read(ball + 136, 40 * 250))
        for n in range(250): struct.pack_into('<3f', table, 40 * n, *path[min(n, 119)])
        m.write(ball + 136, bytes(table)), put(ball + 10564, 'f', f32(flight % 360)), put(ball + 10568, '3f', *velocity)
        # Who had the ball, and the touches.
        now = get(info + 4504, 'i')[0]
        lost = scene == 'lost' or flip(0.1)
        runs = [(pick((255, him, him, p, r.randrange(22))), r.randrange(0, 8)) for _ in range(5)]
        if lost:
            i = pick((0, 1, 1, 1, 2))
            runs[i] = (p, pick((r.randrange(5, 200), r.randrange(5, 200), r.randrange(0, 7))))
            runs = [(pick((255, him, him)), pick((r.randrange(1, 5), r.randrange(1, 11)))) if n < i else run for n, run in enumerate(runs)]
        touches, frame = [], now - pick((0, 1, r.randrange(0, 5), r.randrange(0, 25)))
        for n in range(8):
            by, kind = pick((p, him, him, 255, r.randrange(22))), pick((6, 7, 1, 2, 5, 9, 10, 12, 13, 14))
            if lost and flip(0.95): by, kind = (him, pick((12, 13, 12, 10, 7))) if n == 0 else (p, pick((6, 7))) if n == 1 or flip(0.5) else (by, pick((6, 9, 13)))
            before = [u(-9, 9) for _ in range(3)]
            after = [v + pick((0, r.gauss(0, 1.2), r.gauss(0, 5))) for v in before] if flip(0.8) else before
            before, after = [recorded(v) for v in before], [recorded(v) for v in after]
            at = log + 800 * (7 - n) + 20 if n else log + 1574552   # the newest one on its own, the seven before it in turn
            if n: put(at - 20, 'i', kind)
            m.write(at, bytes(100)), put(at, 'i', kind), put(at + 4, 'Q', who[min(by, 22)]), put(at + 16, 'i', frame), put(at + 86, '3h', *after), put(at + 92, '3h', *before)
            changed = f32(f32((after[2] - before[2]) * 0.0625) ** 2) + f32(f32((after[0] - before[0]) * 0.0625) ** 2) > 2.7777781
            touches += [by, frame, kind, changed]
            frame -= pick((r.randrange(1, 9), r.randrange(1, 30)))
        put(log + 6400, '2i', 8, 7), put(log + 12808, '2i', 8, 7)
        for n in range(8):
            by, for_frames = runs[n] if n < 5 else (255, 0)
            at = log + 6408 + 800 * (7 - n)
            put(at, 'i', 6), put(at + 20, 'i', for_frames), put(at + 28, 'Q', who[min(by, 22)])
        owner = pick((him, him, him, 255, 255, 255, p if flip(0.2) else him))
        put(lists + 155676, 'i', owner)
        reaction = pick((r.randrange(1, 20), r.randrange(1, 60)))
        put(team[own] + 1700, '11i', *[reaction if q == p % 11 else 0 for q in range(11)])
        a, body = objects[p], f32(r.randint(165, 200) / 180)
        kmh = f32(math.dist((0, 0, 0), step) * rate * 3.6)
        put(a + 8, '3f', *me), put(a + 20, '3f', *(f32(v - w) for v, w in zip(me, step))), put(a + 32, 'f', facing), put(a + SIZE, 'f', body), put(a + OWN + 84, 'f', kmh), put(state[p] + 84, 'f', kmh)
        given.update(steps={1: step, 5: recent}, joints={3: left, 6: right})
        put(request + 276, 'i', SURPRISE), put(request + 292, 'i', owner)
        seed_now = r.randrange(1, 2 ** 31)

        def call(at: int, *arguments: int) -> int:
            done = m.call(at, *arguments)
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            return done.rax

        lost_it, kind_of = call(LOST, a) & 0xFF, call(CLASS_OF, a + 3136, SURPRISE)
        put(a + GENERATOR, 'I', seed_now)
        surprised, seed_trial = call(TRIAL, kind_of, a, ball, request) & 0xFF, get(a + GENERATOR, 'I')[0]
        other = owner if owner < 22 else opponents[0][0]
        put(cells, '6f', *places[other], *me), call(DIRECTION, cells + 32, cells, cells + 12), m.write(lists + BEARINGS + 88 * other + 4 * p, m.read(cells + 32, 4))   # as the match works it out
        put(a + GENERATOR, 'I', seed_now)
        call(CHOOSE, kind_of, out, a, SURPRISE, request + 304, other)
        row, column, mirrored, kind = struct.unpack('<iiB3xi', m.read(out, 16))
        put(cells, '2i', row, column)
        does = call(HAS_CLIP, choices, cells, cells + 4) & 0xFF
        clip = call(CLIP_OF, choices, cells, cells + 4, 0) & 0xFFFF if does else 0
        chosen = (1, row, column, clip, mirrored, kind) if does else (0,) * 6
        result = struct.pack(RESULT, lost_it, surprised, seed_trial, *chosen, get(a + GENERATOR, 'I')[0])
        board = struct.pack('<' + BOARD, owner, 255, 1, now, 0, 0, 0, *(v for q in players for v in q), *([255, 250.0] * 22))
        packed = (board + struct.pack('<44f', *squared, *from_ball) + struct.pack('<10i', *(v for run in runs for v in run)) + struct.pack('<32i', *touches) + struct.pack('<4i', p, owner, other, reaction) +
                  b''.join(struct.pack('<2i3f', *d) for d in doing) + struct.pack('<3f3f6f', body, kmh, f32(flight % 360), *recent, *left, *right) + struct.pack('<' + 11 * 'if', *(v for o in opponents for v in o)) +
                  struct.pack('<3f', *velocity) + b''.join(struct.pack('<3f', *at) for at in path) + struct.pack('<I', seed_now))
        frames.append((packed, result))
        seen['lost' if lost_it else 'not lost', row if does else 'none', 'surprised' if surprised else 'no'] += 1
    for key, n in sorted(seen.items(), key=str): print(*key, n)
    return compare(library, 'surprise', [frames], GIVEN, RESULT, store)


if __name__ == '__main__':
    if len(sys.argv) not in (7, 8): sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
