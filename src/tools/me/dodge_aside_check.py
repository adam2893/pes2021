#!/usr/bin/env python3
"""How a player gets out of the way of the ball, of the net of a goal or of its post (dodge_aside.h), against the original's rules 0x140A070E0, 0x140A07DD0 and 0x140A08340 and the beginning
0x140734A80, with made-up pitches inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: dodge_aside_check.py <library> <exe> <image> <ucrtbase.img> <cases> <seed> [<calls to write>]
Given instead of computed: whether his action lets him (0x1406B4C10, 0x14073CBC0). The clip itself is not started (0x1406F0F70).
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from duel_check import SIZE
from port_check import ACTION, ACTION_B, ACTION_STATE, PLAYER_DATA, PLAYERS, REGISTRY, TEAM_DATA, direction_between, situation_of
from save_check import LIVE_OF, WORLD
from save_judge_check import BOARD

RULES = {1: 0x140A070E0, 2: 0x140A07DD0, 3: 0x140A08340}
MAY_BEGIN, MAY_DODGE, BEGIN, START_CLIP, GLIDE, SPIN, CLASS_OF, PERSON, NOBODY, SCORES = 0x1406B4C10, 0x14073CBC0, 0x140734A80, 0x1406F0F70, 0x141EB39A0, 0x141EB34B0, 0x1406D9010, 0x140A62FE0, 0x140A60500, 0x140A18510
STAGES = {0x140A07BF0: 'lets it pass', 0x140A07570: 'a flight', 0x140A07880: 'a kick', 0x14073BD80: 'clip for the ball', 0x14073C5D0: 'clip for the net', 0x14073C9C0: 'clip for a post', 0x1406ECBB0: 'reach'}
OWN = 2760   # in the player's action object: his record, of which the others see a copy
GIVEN = BOARD + '44f' + '14i' + '6f' + '360f'
RESULT = '<i4if' + 'i2f' + 'i9f' + 'ifi' + 'i'
WORKS = {1: 41, 2: 11, 3: 12}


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
    team = [m.pointer(registry + TEAM_DATA + 40 * t) for t in (0, 1)]
    objects = [m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION) for p in range(22)]
    lists, shared = situation_of(m, 0), m.pointer(m.pointer(PLAYERS) + 2016)
    log = m.pointer(shared + 224)
    line, _, half = get(m.pointer(registry + 10920), '3f')
    rate = 54.0
    unit, order, cell = (m.synthetic(name, 8192) for name in ('circumstances', 'order', 'cell'))
    for at in (unit, order, cell): m.define(at, bytes(8192), 'made up', 'made up')
    m.write(unit, m.read(m.pointer(PLAYERS) + 44264, 80)), put(cell, 'Q', order + 2164)
    who = [m.call(PERSON, shared, p).rax for p in range(22)] + [m.call(NOBODY).rax]
    keepers = [11 * t + get(team[t] + 19412, '11i').index(0) for t in (0, 1)]
    if keepers != [11 * t + get(team[t] + 19456, '11i').index(0) for t in (0, 1)]: sys.exit('two goalkeepers of one team')
    entered, begun = [], {}
    for at in (MAY_BEGIN, MAY_DODGE): m.replace(at, lambda e: m.reg('rax', 1))
    starts = lambda e: (put(a + OWN + 24, 'H', m.reg('rdx') & 0xFFFF), put(a + OWN + 8, 'Q', get(a + OWN + 8, 'Q')[0] & ~(1 << 36) | (m.reg('r9') & 1) << 36))   # what he notes of it
    m.replace(START_CLIP, starts)
    for at in STAGES: m.on(at, lambda e, at=at: entered.append(at))
    m.on(GLIDE, lambda e: begun.update(glide=struct.pack('<i', m.reg('r9') & 0xFFFFFFFF) + m.read(m.reg('rdx'), 12) + m.read(m.pointer(m.reg('rsp') + 0x28), 12) + m.read(m.pointer(m.reg('rsp') + 0x30), 12)))
    m.on(SPIN, lambda e: begun.update(spin=struct.pack('<i', 1) + m.read(m.reg('r8'), 4) + struct.pack('<i', m.reg('r9') & 0xFFFFFFFF)))
    m.mu.ctl_flush_tb()
    m.checkpoint()
    frames, seen, odd = [], collections.Counter(), 0
    for _ in range(int(count)):
        m.rewind()
        occasion = pick((1, 1, 1, 2, 3))
        p, side = r.randrange(22), pick((-1, 1))
        own, steered, willing = p // 11, flip(0.4), occasion == 1 and flip(0.6)   # willing: nothing but the ball's way and his own decides
        if willing: steered = False
        # Himself.
        facing, fast = f32(u(0, 360)), pick((0.0, u(0, 11), u(8, 24), u(20, 31)))
        me = f32(u(-48, 48)), 0.0, f32(u(-31, 31))
        behind = pick((0, 0, 0, 0, 1, 2))
        if occasion != 1:
            fast = pick((u(0, 9), u(6, 16), u(12, 24), u(20, 31)))
            end, across = pick((-1, 1)), pick((-1, 1))
            if occasion == 2: me = f32(end * pick((u(line - 1.2, line), u(line, line + 3), u(line, line + 6)))), 0.0, f32(across * pick((u(0, half), u(half, half + 3), u(0, 8))))
            else: me = f32(end * (line + u(-1.1, 1.1) if flip(0.6) else line + u(-1, 3))), 0.0, f32(across * (half + u(-1.05, 1.05)))
            straight = occasion == 2 and flip(0.6)   # straight at the net, about as far from it as the clip needs
            if straight:
                off, back = u(0.1, 0.7 + fast / 3.6 * 0.45), get(m.pointer(registry + 10920) + 56, 'f')[0]
                me = (f32(end * (back + off)), 0.0, f32(u(-half, half))) if flip(0.5) else (f32(end * u(line + 0.1, back)), 0.0, f32(across * (half + off)))
            behind = 0 if abs(me[0]) < line else 1 if abs(me[2]) < half and flip(0.6) else 2
            to = (end * line, 0, across * half) if occasion == 3 or flip(0.2) else (end * (line + u(0, 2)), 0, u(-half, half))
            facing = f32(pick((direction_between(me, to), direction_between(me, to) + r.gauss(0, 12), pick((0, 90, 180, 270)) + r.gauss(0, 20), u(0, 360))) % 360)
            if straight: facing = f32(((-90.0 * end if abs(me[0]) > back else 180.0 if across > 0 else 0.0) + r.gauss(0, 20)) % 360)
        goes = facing + pick((0, r.gauss(0, 8), r.gauss(0, 8), r.gauss(0, 50), u(60, 120) * pick((-1, 1))))
        step = tuple(f32(v) for v in moved((0, 0, 0), goes, fast / 3.6 / rate))
        # The ball flies past him, or it lies about.
        flight = facing + pick((180 + u(-130, 130), 180 + r.gauss(0, 40), r.gauss(0, 8)))
        speed, soon = pick((u(5, 35), u(8, 22), u(0, 6))), u(0.02, 0.33)
        if occasion != 1 and flip(0.6): at_him, speed = moved(me, u(0, 360), u(0, 6)), u(0, 10)
        else: at_him = moved(me, u(0, 360), abs(r.gauss(0, 0.7)))
        begins, low, high = moved(at_him, flight, -speed * soon), 0.11, pick((0.11, u(0.11, 1), u(0.11, 2.4)))
        height, rise = pick((low, high)), pick((0.0, r.gauss(0, 0.03)))
        path = []
        for n in range(120):
            x, _, z = moved(begins, flight, speed / rate * n)
            path.append((x, f32(max(0.11, height + rise * n)), z))
        velocity = tuple(f32(rate * (b - a)) for a, b in zip(path[0], path[1])) if speed and flip(0.97) else (0.0, 0.0, 0.0)
        # The others; a mate behind him, and one who is about to kick.
        mates, others = [q for q in range(22) if q // 11 == own and q != p], [q for q in range(22) if q // 11 != own]
        kicks, further = r.sample(mates, 2)
        places, steps, facings = [], [], []
        for q in range(22):
            at, front = (f32(u(-52, 52)), 0.0, f32(u(-33, 33))), f32(u(0, 360))
            if q == further: at = moved(me, flight + r.gauss(0, 40), u(1, 15))
            if q == kicks: at = moved(path[8], u(0, 360), u(0.3, 1))
            places.append(me if q == p else at), facings.append(facing if q == p else front)
            steps.append(step if q == p else tuple(f32(v) for v in moved((0, 0, 0), front, u(0, 0.12))))
        waits_for_kick = flip(0.35)
        players = []
        for q in range(22):
            action = pick((2, 2, 3, 71, 13, 72)) if not flip(0.02) else pick((4, 7, 8, 10))
            if q == p: action = pick((2, 2, 3, 4, 5, 20)) if not flip(0.05) else pick((7, 53, 16, 40, 44, 13))
            played, touch = r.randrange(0, 40), pick((0, r.randrange(1, 60)))
            if q == kicks and waits_for_kick: action, played = pick((10, 10, 10, 10, 8, 9, 7)), r.randrange(0, 30); touch = played + r.randrange(-1, 11)
            gait, work = pick((1, 2, 3, 3, 4, 5)), pick((1, 2, 3, 5, 40)) if q == p else 2
            if q == p and fast > 5 and flip(0.9): gait = 3
            if q == p and willing: action, work = pick((2, 2, 3)), pick((1, 2, 3))
            touch, tall = max(0, touch), get(mind[q] + 4775, 'B')[0]
            put(state[q] + 1, 'B', action), put(state[q] + 26, '2H', played, touch), put(state[q] + 64, 'B', gait), put(state[q] + 76, 'B', behind if q == p else 0)
            put(data[q] + 1364, 'f', facings[q]), put(data[q] + 1372, '3f', *places[q]), put(data[q] + 1396, '3f', *steps[q]), put(data[q] + 1456, 'i', gait), put(data[q] + 1488, 'i', work), put(data[q] + 1633, 'B', 0)
            players.append([*places[q], *steps[q], 0, 0, 0, facings[q], action, 0, 0, played, touch, 0, 0, work, gait, tall, 40])
        kept_ball = moved(path[0], u(0, 360), pick((0, u(0, 0.4))))
        squared, from_ball = [f32(level(at, kept_ball)) for at in places], [f32(direction_between(kept_ball, at)) for at in places]
        for t in (0, 1):
            for rank, q in enumerate(sorted(range(11 * t, 11 * t + 11), key=lambda q: squared[q])): put(lists + 149260 + 88 * t + 8 * rank, 'if', q, squared[q]), put(lists + 149438 + q, 'B', rank)
            attacks = side if t == own else -side
            put(team[t] + 592, 'fb', 90.0 if attacks > 0 else 270.0, attacks)
        put(lists + 149460, '22f', *from_ball)
        possession = own if willing or flip(0.93) else pick((2, 1 - own))
        for t in (0, 1): put(team[t] + 597, 'B', possession == t)
        first = pick((further if willing else p, further, kicks, kicks, further, 255, further, further))
        put(team[own] + 120, 'i', first)
        table = bytearray(m.read(ball + 136, 40 * 250))
        for n in range(250): struct.pack_into('<3f', table, 40 * n, *path[min(n, 119)])
        m.write(ball + 136, bytes(table)), put(ball + 10564, 'f', f32(flight % 360)), put(ball + 10568, '3f', *velocity), put(ball + 10136, 'I', get(ball + 10136, 'I')[0] & ~2)
        # Whose it is, and the last touch.
        owner = pick((255, 255, 255, 255, kicks if waits_for_kick else 255, pick(others) if flip(0.3) else 255, p if flip(0.2) else 255))
        taker, had = p if flip(0.06) else pick((255, 255, kicks)), pick((255, owner, p if flip(0.4) else 255))
        kind, by = pick((5, 5, 1, 2, 3, 16, 6, 7, 9 if flip(0.3) else 5)), pick((kicks, kicks, kicks, 255, pick(others)))
        receiver, scores = pick((p, further, further, further, 255, pick(others))), flip(0.2)
        if willing: owner, by = pick((255, 255, 255, kicks)) if waits_for_kick else 255, kicks
        phase, now = pick((1, 1, 1, 3)), get(info + 4504, 'i')[0]
        since = pick((r.randrange(4 if willing else 0, 12), r.randrange(0, 60)))
        put(info + 4460, 'i', phase), put(lists + 155676, 'i', owner), put(lists + 155660, 'i', taker)
        at = log + 1574552
        m.write(at, bytes(100)), put(at, 'i', kind), put(at + 4, 'Q', who[min(by, 22)]), put(at + 16, 'i', now - since), put(at + 44, 'B', scores)
        if kind in (1, 2, 3, 16): put(at + 56, 'Q', who[min(receiver, 22)])
        elif kind in (6, 7): put(at + 60, 'B', 3)
        put(log + 12808, '2i', 8, 3), put(log + 6408 + 800 * 3, 'i', 6), put(log + 6408 + 800 * 3 + 28, 'Q', who[min(had, 22)])
        for i in range(24): put(users + 116 * i + 32, 'i', 255)
        if steered: put(users + 32, 'i', p), put(users + 13, 'B', 0)
        a, body, kmh = objects[p], f32(r.randint(165, 200) / 180), f32(math.dist((0, 0, 0), step) * rate * 3.6)
        put(a + 8, '3f', *me), put(a + 20, '3f', *(f32(v - w) for v, w in zip(me, step))), put(a + 32, 'f', facing), put(a + SIZE, 'f', body), put(a + 9308, '2B', 0, 0)
        for his in (state[p], a + OWN): put(his + 84, 'f', kmh), put(his + 76, 'B', behind)
        real = tuple(f32(v - f32(v - w)) for v, w in zip(me, step))   # as it is worked out again from both places
        step = real
        put(data[p] + 1396, '3f', *step), players[p].__setitem__(slice(3, 6), step)
        m.write(order, bytes(6000)), put(order + 4324, 'Q', ball), put(unit + 4, 'i', p), put(unit + 40, 'Q', 0), put(unit + 56, '2Q', shared, a)
        entered.clear(), begun.clear()

        def call(at: int, *arguments: int) -> int:
            done = m.call(at, *arguments)
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            return done.rax

        does, passes = call(RULES[occasion], unit, order) & 0xFF, call(SCORES) & 0xFF
        stage = STAGES[entered[-1]] if entered else 'too far'
        out = struct.pack('<i', 0) + bytes(struct.calcsize(RESULT) - 8) + struct.pack('<i', passes)
        if does:
            chosen = call(CLASS_OF, a + 3136, 21)
            row, column, mirrored = struct.unpack('<iiB', m.read(chosen + 16, 9))
            turn = get(chosen + 8, 'f')[0] if occasion == 2 else 0.0
            work, action, dodge = *get(order + 2164, '2i'), get(order + 4244, 'i')[0]
            looks, look = get(order + 4260, 'B')[0], get(order + 4264, '3f')
            aims = get(order + 2196, '3f')
            wants = path[0] if phase == 1 else moved(me, 90 if me[0] <= 0 else 270, 20)
            odd += (work, action, dodge) != (WORKS[occasion], 21, occasion) or (occasion == 3 and math.dist(aims, wants) > 1e-4)
            call(BEGIN, chosen, a, cell)
            clip = get(a + OWN + 24, 'H')[0]
            out = struct.pack('<5if', 1, row, column, mirrored, clip, turn) + struct.pack('<i2f', looks, *((look[0], look[2]) if looks else (0, 0))) + begun['glide'] + begun.get('spin', bytes(12)) + struct.pack('<i', passes)
        board = struct.pack('<' + BOARD, owner, 255, phase, now, 0, 0, 0, *(v for q in players for v in q), *([255, 250.0] * 22))
        packed = (board + struct.pack('<44f', *squared, *from_ball) + struct.pack('<14i', occasion, p, behind, steered, keepers[own], possession, first, had, taker, kind, by, now - since, scores, receiver) +
                  struct.pack('<6f', kmh, side, body, *velocity) + b''.join(struct.pack('<3f', *at) for at in path))
        frames.append((packed, out))
        seen[occasion, 'does, row %d' % row if does else 'no: ' + stage] += 1
    print(dict(sorted(seen.items(), key=str)), 'orders with something else:', odd)
    return compare(library, 'dodge_aside', [frames], GIVEN, RESULT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]) or odd != 0


if __name__ == '__main__':
    if len(sys.argv) not in (7, 8): sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
