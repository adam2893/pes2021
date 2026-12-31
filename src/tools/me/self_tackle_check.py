#!/usr/bin/env python3
"""Whether a player tackles by himself (self_tackle.h) and whether he may take the ball without (take_ball.h), against the original's functions (0x14096F870, 0x1409F8220), with made-up
pitches inside a frame of a match. The second one is asked for a user's player. Research tool (docs/me/slice-c.md).

usage: self_tackle_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
Given instead of computed: whether his action lets him (0x1406B4C10), whether a movement reaches the ball (0x1406B4580; tackle_check.py pressed), and where he meets the ball (0x1405BEBD0; tackle_check.py aim).
"""
from __future__ import annotations

import collections
import math
import os
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from port_check import ACTION, ACTION_B, ACTION_STATE, BEARINGS, PLAYER_DATA, PLAYERS, REGISTRY, SITUATION, TEAM_DATA, direction_between, situation_of
from save_judge_check import BOARD
from save_check import LIVE_OF, WORLD

RULE, MAY_BEGIN, TRIAL, SOONEST, MEETING, AT_BALL, PERSON, NOBODY, LESS_PUSH = 0x14096F870, 0x1406B4C10, 0x1406B4580, 0x1406B3D60, 0x1405BEBD0, 0x140A50E00, 0x140A62FE0, 0x140A60500, 0x140A6C8F0
OBJECTS, OBJECT = 0x1437F4808, 0x141E5CA20
TAKES, FINDS_TRAP = 0x1409F8220, 0x1409F8640
STAGES = {0x140970E40: 'near enough', 0x14096FDA0: 'at hand', 0x1406B4580: 'stands right', 0x140971450: 'may wait', 0x1409F9600: 'may take it'}
GIVEN = BOARD + '22i88f2f' + '5i' + '7i' + '6fi2f' + '2i6ii' + '4i3fi' + '3f' + '360f' + '22i' + '6if'
PLAYER_FILE = os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_player.raw')


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    u, pick, flip = r.uniform, r.choice, lambda p: r.random() < p
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    put = lambda at, form, *v: m.write(at, struct.pack('<' + form, *v))
    get = lambda at, form: struct.unpack('<' + form, m.read(at, struct.calcsize('<' + form)))
    moved = lambda at, way, far: (f32(at[0] + far * math.sin(math.radians(way))), 0.0, f32(at[2] + far * math.cos(math.radians(way))))
    level = lambda a, b: (a[0] - b[0]) ** 2 + (a[2] - b[2]) ** 2
    registry = m.pointer(REGISTRY)
    ball, info, users = m.pointer(registry + 64), m.pointer(registry + 624), m.pointer(registry + 384)
    data = [m.pointer(registry + PLAYER_DATA + 40 * p) for p in range(22)]
    state = [m.pointer(registry + ACTION_STATE + 40 * p) for p in range(22)]
    mind = [m.pointer(registry + ACTION_B + 40 * p) for p in range(22)]
    live = [m.call(LIVE_OF, at).rax for at in mind]
    team = [m.pointer(registry + TEAM_DATA + 40 * t) for t in (0, 1)]
    objects = [m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION) for p in range(22)]
    lists, shared = situation_of(m, 0), m.pointer(m.pointer(PLAYERS) + 2016)
    log = m.pointer(shared + 224)
    tackling, trapping = (m.call(OBJECT, m.pointer(OBJECTS), n).rax for n in (60, 62))
    unit, order, message, room = (m.synthetic(name, 8192) for name in ('circumstances', 'order', 'message', 'room'))
    for at in (unit, order, message, room): m.define(at, bytes(8192), 'made up', 'made up')
    m.write(unit, m.read(m.pointer(PLAYERS) + 44264, 80))
    who = [m.call(PERSON, shared, p).rax for p in range(22)] + [m.call(NOBODY).rax]
    keepers = [11 * t + get(team[t] + 19412, '11i').index(0) for t in (0, 1)]
    given: dict = {}
    entered: list = []
    m.replace(MAY_BEGIN, lambda e: m.reg('rax', given['begin']))
    def trial(e) -> None:
        given['asked'] = m.reg('r9')
        given['request'] = m.read(given['asked'] + 140, 24)
        entered.append(TRIAL), m.reg('rax', given['reaches'])
    m.replace(TRIAL, trial)
    m.replace(FINDS_TRAP, lambda e: m.reg('rax', 1))   # trap_check.py
    for at in STAGES:
        if at != TRIAL: m.on(at, lambda e, at=at: entered.append(at))
    m.mu.ctl_flush_tb()
    m.checkpoint()
    frames, seen, odd = [], collections.Counter(), 0
    for _ in range(int(count)):
        m.rewind()
        p = r.randrange(22)
        own, side = p // 11, pick((-1, 1))
        him = r.randrange(11) + 11 * (1 - own)
        # The opponent, the ball at his feet, and the player who might tackle.
        his = f32(u(-48, 48)), 0.0, f32(u(-31, 31))
        his_way = f32(u(0, 360))
        flight = pick((his_way + r.gauss(0, 20), his_way + r.gauss(0, 20), u(0, 360)))
        ball_step = pick((0.0, u(0, 0.05), u(0.03, 0.12), u(0.1, 0.4), u(0.1, 0.6)))
        at_ball = moved(his, his_way + r.gauss(0, 40), pick((u(0.2, 1.1), u(0.2, 2.2))))
        height, rise = pick((0.11, 0.11, 0.11, u(0.1, 0.6), u(0, 3.6))), pick((0.0, 0.0, r.gauss(0, 0.05)))
        path = []
        for n in range(120):
            x, _, z = moved(at_ball, flight, ball_step * n)
            path.append((x, f32(max(0.11, height + rise * n)), z))
        mine = moved(pick((his, path[10], path[25])), pick((u(0, 360), his_way + r.gauss(0, 50), his_way + 180 + r.gauss(0, 50))), pick((u(0.3, 1.6), u(0.5, 3), u(1, 6))))
        facing = f32((direction_between(mine, pick((path[1], path[15], path[17], his))) + pick((r.gauss(0, 12), r.gauss(0, 12), r.gauss(0, 60)))) % 360)
        places, steps, facings = [], [], []
        home = 270.0 if side > 0 else 90.0
        for q in range(22):
            at = f32(u(-52, 52)), 0.0, f32(u(-33, 33))
            if q // 11 == own and flip(0.05): at = moved(mine, pick((home + r.gauss(0, 35), u(0, 360))), u(0.5, 12))
            elif flip(0.03): at = moved(path[1], u(0, 360), u(0.3, 4))
            if q in (p, him): at = mine if q == p else his
            front = facing if q == p else his_way if q == him else f32(u(0, 360))
            fast = pick((0.0, u(0, 0.02), u(0.02, 0.15), u(0.05, 0.15)))
            places.append(at), facings.append(front), steps.append(tuple(f32(v) for v in moved((0, 0, 0), front + pick((0, 0, r.gauss(0, 6), r.gauss(0, 60))), fast)))
        players, ways, broken_off = [], [], []
        for q in range(22):
            action = pick((2, 2, 3, 3, 5, 71, 1, 7, 13, 8))
            if q == p: action = pick((2, 2, 2, 3, 3, 3, 72, 4, 7 if flip(0.2) else 2, 21 if flip(0.2) else 3, 16, pick((2, 3, 8, 10, 18))))
            if q == him: action = pick((4, 5, 5, 6, 6, 7, 8, 9, 10, 10, 16, 17, 18, 72, 2, 3))
            played, touch = r.randrange(0, 40), pick((0, r.randrange(1, 60), r.randrange(1, 60)))
            row = pick((10, 40, 73, 75, 78, 80, 91)) if action == 18 else pick((5, 73))
            gait, work, goes = pick((1, 2, 3, 3, 4, 5)), pick((1, 5, 40)), int(flip(0.5))
            if q == p: work = pick((2, 2, 2, 17, 17, 17, 51, 52, 52, 53, 53, 1, 5, 40))
            tall, jump = get(live[q] + 49, 'B')[0], get(live[q] + 44, 'B')[0]
            put(mind[q] + 4775, 'B', tall)
            put(state[q] + 1, 'B', action), put(state[q] + 26, '2H', played, touch), put(state[q] + 52, 'h', row), put(state[q] + 64, 'B', gait)
            put(data[q] + 4, 'B', goes), put(data[q] + 1364, 'f', facings[q]), put(data[q] + 1372, '3f', *places[q]), put(data[q] + 1396, '3f', *steps[q]), put(data[q] + 1456, 'i', gait)
            put(data[q] + 1488, 'i', work), put(data[q] + 1633, 'B', 0)
            players.append([*places[q], *steps[q], 0, 0, 0, facings[q], action, 0, row, played, touch, 0, 0, work, gait, tall, jump]), ways.append(goes), broken_off.append(int(8 <= action <= 10 and flip(0.3)))
            put(state[q] + 8, 'I', 0x200 * broken_off[q]), put(mind[q] + 32, 'i', 0)
            near = sorted((level(places[q], places[o]), o) for o in range(22) if o != q)
            rows = [[(o, d) for d, o in near if o // 11 == t] for t in (0, 1)]
            rows[q // 11].append((255, 0.0))
            put(lists + SITUATION + 200 * q, 22 * 'if', *(v for part in rows for pair in part for v in pair))
            order_of = [[o for o, _ in part] for part in rows]
            m.write(lists + SITUATION + 200 * q + 178, bytes(order_of[o // 11].index(o) if o != q else 10 for o in range(22)))
            put(lists + BEARINGS + 88 * q, '22f', *(direction_between(places[q], places[o]) if o != q else 0.0 for o in range(22)))
        # What is kept of the distances to the ball and to the goals was measured a little earlier.
        kept_ball, kept_goal = (moved(at, u(0, 360), pick((0, u(0, 0.4)))) for at in (path[0], (0, 0, 0)))
        squared, from_ball = [f32(level(at, kept_ball)) for at in places], [f32(direction_between(kept_ball, at)) for at in places]
        for t in (0, 1):
            for rank, q in enumerate(sorted(range(11 * t, 11 * t + 11), key=lambda q: squared[q])): put(lists + 149260 + 88 * t + 8 * rank, 'if', q, squared[q]), put(lists + 149438 + q, 'B', rank)
        put(lists + 149460, '22f', *from_ball)
        goals = [[f32(direction_between((goal * 52.5, 0, 0), (at[0] + kept_goal[0], 0, at[2] + kept_goal[2]))) for at in places] for goal in (-1, 1)]
        put(lists + 141948, '22f', *goals[0]), put(lists + 142436, '22f', *goals[1])
        last_line = [f32(pick((u(-50, 50), mine[0] + r.gauss(0, 8)))) for _ in (0, 1)]
        for t in (0, 1): put(lists + 64 + 20 * t, 'f', last_line[t]), put(team[t] + 592, 'fb', *((90.0, 1) if (side > 0) == (t == own) else (270.0, -1)))
        put(info + 5960, '22B', *[1] * 22)
        # The ball.
        table = bytearray(m.read(ball + 136, 40 * 250))
        for n in range(250): struct.pack_into('<3f', table, 40 * n, *path[min(n, 119)])
        m.write(ball + 136, bytes(table))
        velocity = tuple(f32(54.0 * (b - a)) for a, b in zip(path[0], path[1])) if flip(0.9) else (0.0, 0.0, 0.0)
        ball_way = f32(flight % 360)
        put(ball + 10564, 'f', ball_way), put(ball + 10568, '3f', *velocity)
        owner = pick((him, him, him, him, him, 255, 255, him if flip(0.8) else p))
        put(lists + 155676, 'i', owner), put(team[1 - own] + 120, 'i', him)
        # The last touches.
        kind, by, before = pick((6, 6, 7, 7, 5, 9, 14, 1, 2, 3, 16, 8 if flip(0.3) else 6)), pick((him, him, him, him, 255, r.randrange(22), r.randrange(22))), pick((p, p, him, r.randrange(22)))
        had, had_before, had_for = pick((by, 255, 255, him)), pick((before, p, p, him)), pick((r.randrange(0, 60), r.randrange(0, 200)))
        since, now = pick((r.randrange(0, 12), r.randrange(0, 60), r.randrange(0, 200))), get(info + 4504, 'i')[0]
        put(log + 1574552, 'i', kind), put(log + 1574556, 'Q', who[min(by, 22)]), put(log + 1574568, 'i', now - since)
        put(log + 12808, '2i', 8, 3)
        for at, q in ((3, had), (2, had_before)): put(log + 6408 + 800 * at, 'i', kind), put(log + 6408 + 800 * at + 20, 'i', had_for), put(log + 6408 + 800 * at + 28, 'Q', who[min(q, 22)])
        restart, kind_before, by_before = pick((0, 0, 0, 0, 0, 0, 0, 8, pick((1, 2, 5)))), pick((5, 5, 6, 1)), pick((p, him, r.randrange(22), 255))
        had_until, peak = now - pick((r.randrange(0, 12), r.randrange(0, 60), r.randrange(0, 200))), f32(u(0, 1.5))
        if flip(0.2): kind = pick((5, 13, 3))
        put(log + 1574552, 'i', kind), put(log + 1574580, 'i', restart), put(log + 6400, '2i', 8, 5), put(log + 800 * 4, 'i', 0), put(log + 800 * 4 + 20, 'i', kind_before)
        put(log + 800 * 4 + 24, 'Q', who[min(by_before, 22)]), put(log + 6408 + 800 * 2 + 8, 'i', had_until), put(ball + 24, 'f', peak)
        # Who is there first, which has nothing to do with the places here.
        arrivals = []
        for t in (0, 1):
            times = sorted(u(0, 249) for _ in range(11))
            for rank, (q, time) in enumerate(zip(r.sample(range(11 * t, 11 * t + 11), 11), times)):
                put(lists + 149568 + 88 * t + 8 * rank, 'if', q, time), put(lists + 149746 + q, 'B', rank), arrivals.extend((q, f32(time)))
        winning, claims = pick((r.randrange(40, 100), 99, 40)), int(flip(0.3))
        put(live[p] + 30, 'B', winning), put(team[own] + 1767, 'B', claims), put(info + 4460, 'i', 1), put(lists + 155660, 'i', 255)
        held = flip(0.05)
        put(ball + 10519, 'B', held)
        # Himself, and his user.
        steered, pace = flip(0.6), r.randrange(0, 5)
        for i in range(24): put(users + 116 * i + 32, 'i', 255)
        if steered: put(users + 32, 'i', p), put(users + 13, 'B', 0)
        put(data[p] + 1, 'B', pace)
        bold, tactic = flip(0.35), pick((1, 1, 2, 3))
        put(live[p] + 72, 'I', get(live[p] + 72, 'I')[0] & ~0x1000 | 0x1000 * bold), put(team[own] + 41624, 'i', tactic)
        use = pick((0, 4, 4, 13))
        put(state[him] + 60, 'B', use), put(state[him] + 292, 'f', f32(u(0, 360)))
        for q in (p, him):
            if flip(0.05): put(data[q] + 1633, 'B', 1), put(data[q] + 1612, '3f', r.gauss(0, 0.03), 0, r.gauss(0, 0.03))
        a = objects[p]
        put(a + 8, '3f', *mine), put(a + 20, '3f', *(f32(v - w) for v, w in zip(mine, steps[p]))), put(a + 32, 'f', facing)
        other = flip(0.4)
        running, at_most, at_second, contested = (pick((0, 1, 2)), flip(0.5), flip(0.5), int(flip(0.5))) if other else (2, 0, 0, 1)
        if other: put(tackling + 132, 'i', running), put(tackling + 108, 'B', at_most), put(tackling + 136, 'B', at_second), put(trapping + 268, 'i', contested)
        put(unit + 4, 'i', p), put(unit + 40, 'Q', 0), put(unit + 56, '2Q', shared, a), put(order, '6000x')
        pace = m.call(0x140A75BE0, data[p]).rax & 0xFFFFFFFF
        opponent = m.call(AT_BALL, shared, p).rax & 0xFF
        soonest = [m.call(SOONEST, a, 13, far).rax & 0xFFFF for far in (0, 1, 2)]
        soonest_trap = m.call(SOONEST, a, 7).rax & 0xFFFF
        m.write(room, bytes(64)), m.call(MEETING, shared, p, soonest[0] or 17, room, 1, room + 16)
        meets, elsewhere = get(room, '3f'), get(room + 16, 'B')[0]
        goes = []
        for q in (p, opponent if opponent < 22 else him): m.call(LESS_PUSH, data[q], room), goes.extend(get(room, '3f'))
        begin = int(flip(0.97))
        given.update(begin=begin, reaches=int(flip(0.85)), asked=0, request=bytes(24))
        entered.clear()
        done = m.call(RULE, unit, order)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        does, asked = done.rax & 0xFF, given['asked'] != 0
        kind_asked = get(order + 4036, 'i')[0] if done.rax & 0xFF else 0
        # The same question for a user's player who could begin a trap and finds one.
        put(users + 32, 'i', p), put(users + 13, 'B', 0), put(mind[p] + 20, 'i', 0), put(mind[p] + 5207, 'B', 0), put(mind[p] + 5208, 'i', 0), put(unit + 72, 'B', 0), m.write(order, bytes(8192))
        reaches = given['reaches']
        given.update(begin=1, reaches=0)
        taking = m.call(TAKES, unit, order)
        if not taking.ok: sys.exit('the original stopped: ' + taking.stop)
        takes = int(taking.rax & 0xFF != 0)
        aim, asked_who, asked_kind, pressing, charges = *(lambda v: (v[:3], *v[3:]))(struct.unpack('<3f2i2B2x', given['request'])),
        if asked and (aim != meets or asked_who != opponent or pressing != 1 or charges): odd += 1
        out = struct.pack('<4i3ii', does, kind_asked, asked, asked_kind if asked else 0, *soonest, takes)
        board = struct.pack('<' + BOARD, owner, 255, 1, now, 0, 0, 0, *(v for q in players for v in q), *arrivals)
        packed = (board + struct.pack('<22i', *ways) + struct.pack('<88f', *squared, *from_ball, *goals[0], *goals[1]) + struct.pack('<2f', *last_line) +
                  (struct.pack('<5i', 1, running, at_most, at_second, contested) if other else struct.pack('<5i', 1, 2, 0, 0, 1)) +
                  struct.pack('<7i', p, opponent, reaches, steered, begin, pace, bold + (tactic == 3)) + struct.pack('<6fi2f', *goes, use, ball_way, side) +
                  struct.pack('<2i6ii', *keepers, kind, by, since, had, had_before, had_for, held and had in keepers) + struct.pack('<4i3fi', *soonest, soonest_trap, *meets, elsewhere) + struct.pack('<3f', *velocity) +
                  b''.join(struct.pack('<3f', *at) for at in path) + struct.pack('<22i6if', *broken_off, restart, kind_before, by_before, had_until, winning, claims, peak))
        frames.append((packed, out))
        seen['tackles' if does else 'no: ' + (STAGES[entered[-1]] if entered else 'too far')] += 1
        seen['takes ' + ('nobody\'s' if owner > 21 else 'his own' if owner == p else 'the other\'s')] += takes
    print(dict(seen.most_common()), 'requests with something else:', odd)
    constants = open(PLAYER_FILE, 'rb').read()
    sections = [constants[81120:81296], constants[81776:82784], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'self_tackle', [frames], GIVEN, '<8i', store, sections) or odd != 0


if __name__ == '__main__':
    if len(sys.argv) not in (7, 8): sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
