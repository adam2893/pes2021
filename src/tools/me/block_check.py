#!/usr/bin/env python3
"""How a player throws himself into the way of a kick (block_choice.h) against the original's rules 0x140A08EA0 (whether and where) and 0x14072B020 (the movement), with made-up kicks inside a frame of a match.
Research tool.

usage: block_check.py <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]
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
from contact_check import Bodies
from duel_check import EXPECTED_STEP, SIZE, around, f32, path, three
from match_frames import PLAYERS
from move_check import GENERATOR

DECIDE, FLIGHT, VIEW, CLIP, RUN_FRAMES, HELPED, KEEPER, WAY, STEP, LAST_TOUCH = 0x140A08EA0, 0x1407292C0, 0x14072BAE0, 0x14072B020, 0x140A51320, 0x140A55D40, 0x140A638C0, 0x140474C40, 0x141EB50B0, 0x140A3E190
SECTION = os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_player.raw')
PLAYER = '7i8f'
GIVEN = '<' + 22 * PLAYER + '8i6fi3f4iff3i4ifI3f750f'
RESULT = '<i3fi' + '7if' + 'I'
KINDS = ('shot', 'shot', 'shot', 'long', 'long', 'pass', 'pass', 'pass', 'feint', 'loose', 'loose', 'loose', 'any')


def scene_of(r: random.Random) -> dict:
    """A kick by an opponent, as the player sees it who may get into its way: places seen from him, ways seen from his front."""
    pick, kind = r.choice, r.choice(KINDS)
    s = dict(kind=kind, apart=r.uniform(0.5, 2.5), turn=r.uniform(-50, 50), fast=pick((0, r.uniform(0, 8), r.uniform(4, 26))), goes=pick((r.uniform(-25, 25), r.uniform(-180, 180))), work=pick((0, 0, 0, 2, 5, 17, 51, 52, 60)), action=pick((8, 9, 10)),
             steered=r.random() < 0.2, off=r.uniform(-35, 35), left=r.randrange(0, 9), touch=r.randrange(8, 24), ball_high=pick((0.11, 0.11, 0.11, r.uniform(0.11, 2.2))), touched=pick((1, 2, 3, 5, 5)), since=r.randrange(0, 12), kmh=r.uniform(35, 120), near_goal=r.random() < 0.5)
    if kind == 'shot': s.update(action=10, apart=pick((r.uniform(0.6, 3), r.uniform(2, 7.5))), work=pick((0, 0, 2, 5, 5, 51, 52, 60)), near_goal=r.random() < 0.7)
    if kind == 'long': s.update(action=8, apart=pick((r.uniform(0.6, 2.5), r.uniform(1, 7))), work=pick((0, 0, 5, 51, 52)))
    if kind == 'pass': s.update(action=9, apart=r.uniform(0.4, 3.2), work=pick((0, 0, 5, 52, 52)), left=r.randrange(0, 4))
    if kind == 'feint': s.update(action=pick((18, 18, 4)), apart=r.uniform(0.5, 3.4), work=pick((0, 52, 52)), turn=r.uniform(-30, 30), touch=r.randrange(14, 40), left=r.randrange(4, 20))
    if kind == 'loose': s.update(apart=r.uniform(0.8, 7), turn=r.uniform(-70, 70), off=r.uniform(-25, 25), since=r.randrange(0, 20))
    return s


def check(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    units = {}
    m.on(DECIDE, lambda e: units.setdefault(struct.unpack('<i', m.read(m.reg('rcx') + 4, 4))[0], m.reg('rcx')))
    m.mu.ctl_flush_tb()
    m.checkpoint(), m.frame(), m.rewind()
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, rate, registry = bodies.put, r.choice, bodies.rate, bodies.registry
    lists, ball, info, users = m.pointer(bodies.shared + 24), m.pointer(registry + 64), m.pointer(registry + 624), m.pointer(registry + 384)
    order, vector, there, flight, view, clip, aim = (m.synthetic(name, size) for name, size in (('order', 8192), ('vector', 64), ('place', 64), ('flight', 64), ('view', 128), ('clip', 128), ('aim', 64)))
    for at, size in ((order, 8192), (vector, 64), (there, 64), (flight, 64), (view, 128), (clip, 128), (aim, 64)): m.define(at, bytes(size), 'made up', 'made up')
    bits = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
    m.replace(RUN_FRAMES, lambda e: m.reg('rax', made['run'])), m.replace(HELPED, lambda e: m.reg('rax', made['helped'])), m.replace(KEEPER, lambda e: m.reg('rax', int(m.reg('rdx') & 0xFFFFFFFF == made['keeper'])))
    m.mu.ctl_flush_tb()

    def call(function: int, *arguments: int, xmm2: float = 0.0):
        m.mu.reg_write(UC_X86_REG_XMM2, bits(xmm2))
        done = m.call(function, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return done

    def way_to(p, q) -> float:
        put(vector, '3f', *p), put(there, '3f', *q), call(WAY, vector, vector + 16, there)
        return struct.unpack('<f', m.read(vector + 16, 4))[0]

    log = call(LAST_TOUCH, m.pointer(bodies.shared + 224), 0).rax
    objects = [m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) for p in range(22)]
    table = lambda at, p: m.pointer(registry + at + 40 * p)
    his, act, live = ([table(at, p) for p in range(22)] for at in (40 * 0xBF, 6600, 40 * 0xF3))
    for n in range(24): put(users + 116 * n + 32, 'i', 255)
    for _ in range(int(count)):
        s = scene_of(r)
        a = pick([p for p in units if p % 11])
        side, team = 1 if a < 11 else -1, a // 11
        b, mate, second = r.sample([p for p in range(22) if p // 11 != team and p % 11], 3)
        # where he stands, seen from the goal behind him
        if s['near_goal']: first = three(-side * r.uniform(30, 52), 0, r.uniform(-20, 20) * pick((0.3, 1)))
        else: first = three(r.uniform(-50, 50), 0, r.uniform(-32, 32))
        facing = f32(((90 if side > 0 else 270) + r.uniform(-60, 60) * pick((0.3, 1, 3))) % 360)
        spot = {b: around(first, facing + s['turn'], s['apart'])}
        ball_at = around(spot[b], r.uniform(0, 360), r.uniform(0.1, 0.9)) if s['kind'] != 'loose' or r.random() < 0.3 else around(first, facing + s['turn'], s['apart'])
        kicks_to = f32((facing + s['turn'] + 180 + s['off']) % 360)
        if s['kind'] == 'loose': points = path(r, ball_at, kicks_to, s['kmh'], s['ball_high'], rate)
        else:
            points = path(r, ball_at, r.uniform(0, 360), pick((0, r.uniform(0, 14))), s['ball_high'], rate)
        velocity = three(*((q - p) * rate for p, q in zip(points[0], points[1])))
        for n, p in enumerate(points): put(ball + 136 + 40 * n, '3f', *p)
        put(ball + 10564, 'f3f', math.degrees(math.atan2(velocity[0], velocity[2])) % 360, *velocity)
        owner = b if s['kind'] != 'loose' and r.random() < 0.6 else 255
        put(lists + 155676, 'i', owner)
        now = r.randrange(60, 9000)
        touched_by, touch_kind = pick((1 - team, 1 - team, 1 - team, team)) if s['kind'] != 'loose' or r.random() < 0.1 else 1 - team, s['touched'] if s['kind'] == 'loose' or r.random() < 0.3 else pick((6, 7, 9, 10, 0))
        put(log, '2i', touch_kind, touched_by), put(log + 16, 'i', now - s['since'])
        made['run'] = s['since'] if r.random() < 0.8 else r.randrange(0, 60)
        made['helped'], phase = int(r.random() < 0.3), 2 if r.random() < 0.01 else 1
        put(info + 4504, 'i', now), put(info + 4460, 'i', phase)
        awaited = 255 if r.random() < 0.96 else pick((a, b))
        put(lists + 155668 + 4 * team, 'i', awaited)
        own_ball = r.random() < 0.02
        put(table(40 * 161, team) + 597, 'B', own_ball)
        put(table(40 * 161, team) + 596, 'B', 1 if side > 0 else 0xFF), put(table(40 * 161, 1 - team) + 596, 'B', 0xFF if side > 0 else 1)
        keeper = a if r.random() < 0.04 else 11 * team
        made['keeper'] = keeper
        nearest = r.sample((b, mate, second), 3) if s['kind'] == 'any' else (b, mate, second)
        for n, p in enumerate(nearest): put(lists + 149260 + 8 * (11 * (1 - team) + n), 'i', p)
        put(lists + 149438 + a, 'B', 0), put(lists + 149260 + 88 * team, 'if', a, (points[0][0] - first[0]) ** 2 + (points[0][2] - first[2]) ** 2)
        put(lists + 149460 + 4 * a, 'f', way_to(points[0], first))
        put(users + 32, 'i', a if s['steered'] else 255), put(users + 13, 'B', 0)
        # everybody
        for p in range(22):
            if p == a: spot[p] = first
            elif p not in spot:
                if p == keeper and r.random() < 0.7: spot[p] = three(-side * r.uniform(47, 52.5), 0, r.uniform(-3, 3))
                elif p in (mate, second) or r.random() < 0.06: spot[p] = around(first, r.uniform(0, 360), r.uniform(1, 9))
                else: spot[p] = around(first, r.uniform(0, 360), r.uniform(12, 40))
        given = b''
        for p in range(22):
            place, object_, own = spot[p], objects[p], p == a
            near = own or p in (b, mate, second, keeper)
            faces = facing if own else f32((kicks_to + r.uniform(-60, 60)) % 360) if p == b else f32(r.uniform(0, 360))
            fast, goes = (s['fast'], faces + s['goes']) if own else (pick((0, r.uniform(0, 20))) if near else 0, r.uniform(0, 360))
            action, frame, touch, feints = 2, r.randrange(40), 0, False
            if p == b and s['kind'] != 'loose' or p in (mate, second) and r.random() < 0.05:
                action, touch, feints = s['action'], s['touch'], s['kind'] == 'feint' and r.random() < 0.9
                frame = max(0, touch - s['left'])
                if r.random() < 0.06: touch = 0
                elif r.random() < 0.06: frame = r.randrange(40)
            elif near and not own and r.random() < 0.3: action, touch = pick((3, 4, 5, 7, 9, 10, 18, 20, 31, 65)), r.randrange(30)
            if r.random() < 0.01: action = r.randrange(94)
            if own: action = pick((2, 2, 2, 3))
            use, let_go, way = pick((5, 4, 9, 13)) if r.random() < 0.95 else pick((0, 1, 8, 11)), r.random() < 0.03, kicks_to if p == b else f32(r.uniform(0, 360))
            began = now - (frame if r.random() < 0.7 else r.randrange(20))
            kept = 0xC0000 if feints else pick((0, 0x10000, 0x50000))
            put(act[p] + 1, 'B', action), put(act[p] + 8, 'Q', 0x200 * let_go), put(act[p] + 20, 'i', began), put(act[p] + 26, '2H', frame, touch), put(act[p] + 52, 'I', kept), put(act[p] + 60, 'B', use), put(act[p] + 284, 'f', way)
            steps = [three(math.sin(w := math.radians(goes + r.uniform(-8, 8))) * (v := fast * r.uniform(0.9, 1.1) / 3.6 / rate), 0, math.cos(w) * v) for _ in range(10)] if near else [(0.0, 0.0, 0.0)] * 10
            put(his[p] + 1364, 'f', faces), put(his[p] + 1372, '3f', *place), put(his[p] + 1396, '3f', *steps[0]), put(his[p] + 1456, 'i', 0), put(his[p] + 1612, '3f', 0, 0, 0)
            put(object_ + 8, '3f', *place), put(object_ + 20, '3f', *(v - w for v, w in zip(place, steps[0]))), put(object_ + 32, 'f', faces), put(object_ + 2761, 'B', action)
            if near:
                call(EXPECTED_STEP, his[p], vector)
                expected = struct.unpack('<3f', m.read(vector, 12))
            else: expected = (0.0, 0.0, 0.0)
            given += struct.pack('<7i8f', action, frame, touch, began, use, feints and action == 18, let_go, faces, way, *place, *expected)
            put(lists + (0x22a7c if side > 0 else 0x22c64) + 4 * p, 'f', f32(way_to((-side * 52.56, 0, 0), place)) if near else 0.0)
            d = f32((place[0] - first[0]) ** 2 + (place[2] - first[2]) ** 2)
            put(lists + 0x22e4c + 200 * a + 0xb2 + p, 'B', p % 11), put(lists + 0x22e4c + 200 * a + 8 * (11 * (p // 11) + p % 11) + 4, 'f', d)
            if own:
                for n, step in enumerate(steps): put(object_ + 44 + 12 * n, '3f', *step)
        me = objects[a]
        means = []
        for n in (1, 10): call(STEP, me, vector, n), means.append(struct.unpack('<3f', m.read(vector, 12)))
        wanted, has = around(first, facing + pick((r.uniform(-40, 40), r.uniform(-180, 180))), r.uniform(0.5, 9)), r.random() < 0.6
        gait, reaction, height = r.randrange(5), r.randint(40, 99), r.randint(165, 200)
        put(his[a] + 3, '2B', 1, has), put(his[a] + 36, '3f', *wanted), put(his[a] + 1488, 'i', s['work']), put(act[a] + 64, 'B', gait), put(me + 2824, 'i', gait)
        put(live[a] + 0x70 + 21, 'B', reaction), put(live[a] + 4775, 'B', height), put(me + SIZE, 'f', height / 180)
        seed_now = r.randrange(2**31)
        put(me + GENERATOR, 'I', seed_now)
        given += struct.pack('<8i', a, *nearest, owner, keeper, touch_kind, touched_by) + struct.pack('<6f', *means[0], *means[1]) + struct.pack('<i3f', has, *wanted) + struct.pack('<4if', gait, s['work'], s['steered'], reaction, height)
        given += struct.pack('<f3i', side, own_ball, made['helped'], awaited <= 21) + struct.pack('<4if', phase, now, now - s['since'], made['run'], rate)
        given += struct.pack('<I3f', seed_now, *velocity) + b''.join(struct.pack('<3f', *p) for p in points)
        put(order + 2224, '3f', 0, 0, 0), put(order + 4048, 'i', 0)
        blocks = call(DECIDE, units[a], order).rax & 0xFF
        at, loose = struct.unpack('<3f', m.read(order + 2224, 12)), struct.unpack('<i', m.read(order + 4048, 4))[0]
        if blocks:      # as he begins with it: 0x14072C200
            put(aim, '3f', *at), put(view, '16i', *[0] * 16), put(view + 36, 'i', 5), put(view + 60, 'f', 1), put(clip, '8i', 3045, 18, 4389, 0, 0, 0, 0, 0)
            call(FLIGHT, flight, me, loose, 0), call(VIEW, view, me, loose, aim, flight), call(CLIP, clip, me, view, aim, 0)
            raw = m.read(clip, 32)
            move = struct.unpack('<2iHB', raw[:11]) + struct.unpack('<2i', raw[16:24]) + struct.unpack('<i', m.read(view + 4, 4)) + struct.unpack('<f', raw[12:16])
        else: at, loose, move = (0.0, 0.0, 0.0), 0, (0,) * 7 + (0.0,)
        frames.append((given, struct.pack(RESULT[:-1], blocks, *at, loose, *move) + m.read(me + GENERATOR, 4)))
        seen[s['kind'], blocks] += 1
        seen['row', move[0]] += blocks
    print(dict(sorted(seen.items(), key=str)))
    pitch = m.read(m.pointer(registry + 10920), 72)
    return compare(library, 'block', [frames], GIVEN, RESULT, store, [open(SECTION, 'rb').read()[76864:76944], pitch], near=1e-5)


if __name__ == '__main__':
    arguments = [x for x in sys.argv[1:] if '=' not in x]
    sys.exit(check(*arguments, *(x.split('=', 1)[1] for x in sys.argv[1:] if x.startswith('store='))))
