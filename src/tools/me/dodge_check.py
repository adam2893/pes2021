#!/usr/bin/env python3
"""How a player gets out of the way of another one (dodge_choice.h) against the original's rule 0x140735E10, with two made-up players and a ball inside a frame of a match. Research tool.

usage: dodge_check.py <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]
"""
from __future__ import annotations

import collections
import math
import os
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2

from command_check import MatchFrames, compare, into_a_frame, pesemu
from contact_check import ABILITY, Bodies
from duel_check import CLIP, EXPECTED_STEP, SIZE, around, f32, heading, path, three
from match_frames import PLAYERS
from move_check import GENERATOR

CHOOSE, LOSES_BALL, KEEPER, OWN_GOAL, EVENT, WAY, SPEED = 0x140735E10, 0x14073B490, 0x140A638C0, 0x140587E20, 0x1406E2C30, 0x140458740, 0x140477130
CONSTANTS = os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_%s.raw')
NONE, PLAYER = 3045, '9i5i5f27f'
GIVEN = '<' + 2 * PLAYER + '4i7f4i2fi3f2iI3f' + '750f'
near = lambda r, v, by: v + r.uniform(-by, by)


def scene_of(r: random.Random) -> dict:
    """Two players in one of the moments the rule knows, with everything a little off: actions, places seen from the first one, ways and speeds."""
    pick, kind = r.choice, r.choice(('pushed', 'pushed', 'slide', 'slide', 'lies', 'tackle', 'tackle', 'tackle', 'runner', 'runner', 'waits', 'mate', 'any'))
    s = dict(kind=kind, own=pick((2, 3, 4)), other=pick((2, 3, 4, 7, 8, 13, 16, 20)), turn=r.uniform(-60, 60), apart=r.uniform(0.3, 1.5), fast=r.uniform(0, 28), his_turn=r.uniform(-180, 180), his_fast=r.uniform(0, 28),
             low=r.random() < 0.1, falls=r.random() < 0.1, pushed=r.random() < 0.2, owner=pick('abn'), ball='abn'[r.randrange(3)], gait=r.randrange(6), frame=r.randrange(40), touch=r.randrange(40), way_off=r.uniform(-20, 20))
    if kind == 'pushed':
        s.update(pushed=True, apart=r.uniform(0.2, 0.9), other=pick((3, 4, 4, 5, 6, 7, 8, 9, 13, 16, 17, 18, 20, 80)), low=r.random() < 0.4, falls=r.random() < 0.4, turn=r.uniform(-70, 70), his_turn=pick((r.uniform(-30, 30), r.uniform(-180, 180))), gait=pick((2, 3, 3, 4)))
    if kind in ('slide', 'lies'):
        s.update(own=pick((2, 3, 4, 4, 5, 7)), other=pick((11, 12)) if kind == 'slide' else pick((16, 16, 17, 20, 55, 11)), low=kind == 'lies' or r.random() < 0.3, falls=kind == 'lies' and r.random() < 0.7, fast=r.uniform(7, 28), apart=r.uniform(0.6, 4), turn=r.uniform(-50, 50), owner=pick('aabn'), ball=pick('aaab'))
        s.update(touch=s['frame'] + r.randrange(-6, 18), his_turn=pick((180 + r.uniform(-50, 50), 90 + r.uniform(-50, 50), -90 + r.uniform(-50, 50))))
    if kind == 'tackle':
        s.update(own=pick((4, 4, 5, 6, 7)), other=13, owner=pick('aaan'), ball='a', turn=r.uniform(-120, 120), apart=r.uniform(0.5, 1.9), fast=r.uniform(0, 28), his_fast=r.uniform(2, 24), his_turn=180 + s['turn'] + r.uniform(-60, 60), touch=max(0, s['frame'] + r.randrange(-6, 5)), low=False, falls=False)
    if kind == 'runner':
        s.update(own=pick((2, 3, 3, 2)), other=pick((4, 4, 4, 5, 7, 18)), owner=pick('bbbn'), ball='b', turn=r.uniform(-40, 40), apart=r.uniform(0.3, 1.2), fast=r.uniform(9, 30), his_turn=r.uniform(-45, 45), his_fast=r.uniform(8, 24), gait=pick((2, 3, 3, 3, 4, 4)), pushed=r.random() < 0.5, low=False, falls=False, way_off=r.uniform(-5, 5))
    if kind == 'waits':
        s.update(own=pick((2, 3)), other=pick((4, 4, 5, 7, 18)), owner='b', ball='b', turn=r.uniform(-32, 32), apart=r.uniform(0.95, 1.5), fast=r.uniform(0, 14), his_turn=180 + r.uniform(-50, 50), his_fast=r.uniform(4, 14), pushed=False, low=False, falls=False)
    if kind == 'mate': s.update(pushed=True, owner='b', ball='b', fast=r.uniform(0, 18), other=pick((3, 4, 4, 5)))
    return s


def check(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, rate, registry = bodies.put, r.choice, bodies.rate, bodies.registry
    lists, ball, info = m.pointer(bodies.shared + 24), m.pointer(registry + 64), m.pointer(registry + 624)
    out, order, vector, there = (m.synthetic(name, 128) for name in ('dodge', 'request', 'vector', 'place'))
    for at in (out, order, vector, there): m.define(at, bytes(128), 'made up', 'made up')
    bits = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
    m.replace(LOSES_BALL, lambda e: m.reg('rax', made['loses'])), m.replace(KEEPER, lambda e: m.reg('rax', int(m.reg('rdx') & 0xFFFFFFFF in made['keepers']))), m.replace(EVENT, lambda e: None)
    m.replace(OWN_GOAL, lambda e: m.mu.reg_write(UC_X86_REG_XMM0, bits(made['own goal'])))
    m.mu.ctl_flush_tb()

    def call(function: int, *arguments: int, xmm1: float = 0.0, xmm2: float = 0.0):
        m.mu.reg_write(UC_X86_REG_XMM1, bits(xmm1)), m.mu.reg_write(UC_X86_REG_XMM2, bits(xmm2))
        done = m.call(function, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return done

    number = lambda done: struct.unpack('<f', struct.pack('<I', done.xmm0 & 0xFFFFFFFF))[0]

    def way_to(p, q) -> float:
        put(vector, '3f', *p), put(there, '3f', *q), call(0x140474C40, vector, vector + 16, there)
        return struct.unpack('<f', m.read(vector + 16, 4))[0]

    for _ in range(int(count)):
        s = scene_of(r)
        a = r.randrange(1, 11) + pick((0, 11))
        same = s['kind'] == 'mate' or r.random() < 0.04
        b = pick([p for p in range(22) if p % 11 and p != a and ((p > 10) == (a > 10)) == same])
        facing, first = r.uniform(0, 360), three(r.uniform(-45, 45), 0, r.uniform(-28, 28))
        if s['kind'] in ('runner', 'pushed') and r.random() < 0.8: facing = (90 if a < 11 else 270) + r.uniform(-60, 60)   # away from his own goal
        apart = around(first, facing + s['turn'], s['apart'])
        his_facing = facing + s['his_turn']
        if s['other'] in (8, 9, 10) and r.random() < 0.5: apart = (apart[0], f32(0.2), apart[2])
        beside = {'a': first, 'b': apart, 'n': around(first, r.uniform(0, 360), 6)}[s['ball']]
        rolls, kmh = pick((facing, his_facing, r.uniform(0, 360))) + r.uniform(-60, 60), pick((0, r.uniform(0, 14), r.uniform(8, 40)))
        begins = around(beside, (facing if s['ball'] == 'a' else his_facing) + r.uniform(-60, 60), r.uniform(0.2, 1.2))
        points = path(r, begins, rolls % 360, kmh, 0.11, rate)
        velocity = three(*((q - p) * rate for p, q in zip(points[0], points[1])))
        for n, p in enumerate(points): put(ball + 136 + 40 * n, '3f', *p)
        put(ball + 10568, '3f', *velocity)
        owner = {'a': a, 'b': b, 'n': 255}[s['owner']]
        put(bodies.holder, 'i', owner)
        at_ball = [255, 255]
        for p in (a, b):
            if r.random() < 0.6: at_ball[p > 10] = p
        for team, player in zip(bodies.teams, at_ball): put(team + 120, 'i', player)
        made['keepers'] = [p for p in (a, b) if r.random() < 0.5]
        given, now = b'', r.randrange(1, 9000)
        put(info + 4504, 'i', now)
        for p, place, front, fast in ((a, first, facing, s['fast']), (b, apart, his_facing, s['his_fast'])):
            of = lambda table: m.pointer(registry + table + 40 * p)
            his, act, live, object_ = of(40 * 0xBF), of(6600), of(40 * 0xF3), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
            own = p == a
            action, faces = s['own' if own else 'other'], f32(front % 360)
            if r.random() < 0.01: action = r.randrange(94)
            goes, speed = front + (s['way_off'] if r.random() < 0.8 else r.uniform(-180, 180)), fast / 3.6 / rate
            before = tuple(f32(v - d) for v, d in zip(place, three(math.sin(math.radians(goes)) * speed, 0, math.cos(math.radians(goes)) * speed)))
            step = tuple(f32(v - w) for v, w in zip(place, before))
            frame, touch = (s['frame'], max(0, s['touch'])) if not own else (r.randrange(40), pick((0, 0, r.randrange(40))))
            leave, gait, use, limb = max(0, frame + r.randrange(-5, 70)), s['gait'], pick((0, 0, 13)), pick((1, 3, 4, 6, 6, 3, 19, 7))
            low, falls, reaches = (s['low'], s['falls'], r.random() < 0.5) if not own else (False, False, False)
            work = 17 if own and s['kind'] == 'waits' and r.random() < 0.9 else pick((0, 2, 5, 17))
            asks = f32((faces + r.uniform(-1, 1) * pick((10, 60, 90))) % 360)
            wanted = around(place, front + r.uniform(-1, 1) * pick((20, 60, 180)), r.uniform(0.3, 8))
            lies = front + pick((0, 180, 90, r.uniform(0, 360)))
            belly = three(near(r, place[0], 0.15), 0.3 if low else 0.95, near(r, place[2], 0.15))
            head = around(belly, lies, r.uniform(0.3, 0.7)) if low or action in (11, 12) else around(belly, r.uniform(0, 360), 0.1)
            feet = [around(belly, lies + 180 + r.uniform(-30, 30), r.uniform(0.3, 1.1)) if low or action in (11, 12, 13) else around(place, front + pick((90, 270)) + r.uniform(-30, 30), r.uniform(0.05, 0.3)) for _ in 'rl']
            aim = around(points[min(249, max(0, touch - frame))], r.uniform(0, 360), pick((0.02, 0.5, 1.0)))
            put(his + 4, 'i', 0), put(his + 8, '3f', *wanted), put(his + 1364, 'f', faces), put(his + 1372, '3f', *place), put(his + 1396, '3f', *step), put(his + 1456, 'i', 0), put(his + 1488, 'i', work), put(his + 1612, '3f', 0, 0, 0)
            put(act + 1, 'B', action), put(act + 5, 'B', limb), put(act + 8, 'Q', low << 2 | falls << 13 | reaches << 15), put(act + 26, '2H', frame, touch), put(act + 34, 'H', leave), put(act + 60, 'B', use), put(act + 64, 'B', gait)
            put(act + 100, '3f', *aim), put(act + 112, '3f', *belly), put(act + 148, '3f', *feet[1]), put(act + 160, '3f', *feet[0]), put(act + 196, '3f', *head), put(act + 284, 'f', asks)
            put(object_ + 2564, 'B', 1), put(object_ + 1336 + 12 * 3, '3f', *feet[1]), put(object_ + 1336 + 12 * 6, '3f', *feet[0])
            put(object_ + 8, '3f', *place), put(object_ + 20, '3f', *before), put(object_ + 32, 'f', faces), put(object_ + 2761, 'B', action), put(object_ + 2786, '2H', frame, touch)
            real = number(call(0x1406EA110, object_ + 2752, 1))
            put(act + 84, 'f', real), put(object_ + 2844, 'f', real)
            far, rank = f32(r.uniform(0, 14)), r.randrange(1, 5) + 5 * own
            put(lists + 149438 + p, 'B', rank), put(lists + 149264 + 8 * (11 * (p > 10) + rank), 'f', far)
            call(EXPECTED_STEP, his, vector, xmm2=f32(0.6944444) / rate)
            expected = struct.unpack('<3f', m.read(vector, 12))
            given += struct.pack('<9i', p, action, work, frame, touch, leave, gait, use, limb) + struct.pack('<5i', low, falls or action in (15, 16, 17), reaches, p in made['keepers'], at_ball[p > 10] == p)
            given += struct.pack('<5f', faces, asks, number(call(WAY, his, xmm1=0.69444442 / rate)), number(call(SPEED, his)), far) + b''.join(struct.pack('<3f', *v) for v in (place, step, expected, wanted, belly, head, *feet, aim))
            if own: object_a, his_a, live_a, action_a, faces_a = object_, his, live, action, faces
        for p, q, one, other in ((a, b, first, apart), (b, a, apart, first)): put(lists + 141524 + 88 * p + 4 * q + 5800, 'f', way_to(one, other))
        put(lists + 142924 + 200 * a + 178 + b, 'B', 3), put(lists + 142924 + 200 * a + 8 * (11 * (b > 10) + 3) + 4, 'f', d := f32((first[0] - apart[0]) ** 2 + (first[2] - apart[2]) ** 2))
        # his last contact with somebody
        touched, pushed = b if r.random() < 0.93 else pick((255, 1 if b != 1 else 2)), int(s['pushed'])
        parts = [7 if r.random() < 0.6 else pick((1, 4, 7, 0, 3)) for _ in 'ab']
        meets, depth, off = around(first, facing + s['turn'] + r.uniform(-30, 30), r.uniform(0.1, 0.4)), f32(r.uniform(0, 0.3)), three(math.sin(w := math.radians(facing + s['turn'] + 180 + r.uniform(-40, 40))), 0, math.cos(w))
        meets = (meets[0], f32(r.uniform(0.1, 1.6)), meets[2])
        put(his_a + 1552, 'i3f', touched, *meets), put(his_a + 1572, 'i', parts[0]), put(his_a + 1596, '4f', depth, *off), put(his_a + 1628, 'i', parts[1]), put(his_a + 1633, 'B', pushed)
        # what else he knows
        was, began, goes_now = pick((2, 3, 4, 7, 13)), f32((faces_a + r.uniform(-90, 90)) % 360), f32((faces_a + r.uniform(-1, 1) * pick((15, 100))) % 360)
        put(object_a + 2763, 'B', was), put(object_a + 9340, 'f', began), put(object_a + 3052, 'f', goes_now)
        turn = lambda p, q: abs((q - p + 180) % 360 - 180)
        sharp = action_a in (4, 5, 7, 18) and turn(began, goes_now) > 60 and turn(faces_a, goes_now) > 60
        goes = goes_now if (was if action_a == 21 else action_a) in (2, 4, 7) else faces_a
        put(live_a + 0x70 + 41, 'B', pick((r.randint(40, 99), 90, 95)))
        size, balance, hurry, follows = f32(r.uniform(0.9, 1.1)), call(ABILITY, object_a, 41).rax & 0xFF, pick((0, 2, 4, 4)), pick((0, 0, 3, 8))
        put(object_a + SIZE, 'f', size)
        made['loses'], side, seed_now, reaction = int(r.random() < 0.05), 1 if a < 11 else -1, r.randrange(2**31), pick((0, r.randrange(1, 30)))
        put(bodies.teams[a > 10] + 1700 + 4 * (a % 11), 'i', reaction)
        made['own goal'] = f32((way_to(first, (-52.5 * side, 0, 0)) + r.uniform(-8, 8)) % 360)   # the match does not measure it in every frame
        put(object_a + GENERATOR, 'I', seed_now), put(order, '4i', 0, b, hurry, follows), put(out, '4i', 0, 0, 0, 0)
        at = call(CHOOSE, out, object_a, out, order).rax
        row, column, mirrored, style = struct.unpack('<iiB3xi', m.read(at, 16))
        after = m.read(object_a + GENERATOR, 4)
        if row == NONE: mirrored = style = 0
        given += struct.pack('<4i7f', touched, pushed, *parts, depth, *meets, *off) + struct.pack('<4i2fi3f2iI', owner, sharp, made['loses'], hurry == 4 and follows not in (8, 9, 10), goes, made['own goal'], balance, size, rate, 0.0, now, reaction, seed_now)
        given += struct.pack('<3f', *velocity) + b''.join(struct.pack('<3f', *p) for p in points)
        frames.append((given, struct.pack('<3i', row, mirrored, style) + after))
        seen[s['kind'], row] += 1
    print(dict(sorted(seen.items(), key=str)))
    constants = [open(CONSTANTS % 'player', 'rb').read()[81120:81296], open(CONSTANTS % 'match', 'rb').read()[15136:15264]]
    return compare(library, 'dodge', [frames], GIVEN, '<3iI', store, constants)


if __name__ == '__main__':
    arguments = [x for x in sys.argv[1:] if '=' not in x]
    sys.exit(check(*arguments, *(x.split('=', 1)[1] for x in sys.argv[1:] if x.startswith('store='))))
