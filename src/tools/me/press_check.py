#!/usr/bin/env python3
"""How a player goes for the ball of the other side while a user holds the button (press.h) against the original's request 0x142634948, with a made-up opponent, ball and pair of places inside a frame of a
match. Research tool.

usage: press_check.py <library> <exe> <image+state> <ucrtbase.img> <player with the button> <cases> <seed> [store=<file>]
"""
from __future__ import annotations

import collections
import math
import os
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM1, UC_X86_REG_XMM2

from command_check import MatchFrames, compare, into_a_frame, pesemu
from contact_check import Bodies
from contact_follow import ENTRY, PLAYERS, REGISTRY
from duel_check import EXPECTED_STEP, around, f32, heading, path, three
from dodge_check import WAY
from outdated_board import back

TARGET, ALONG, PACE, STYLE, TOUCH = 0x140962440, 0x140962AF0, 0x1409636D0, 0x140962250, 0x180698
POINTS = 32
BODY = '6i13f'
GIVEN = '<' + 2 * BODY + '2fif3fi3fi3f2f4ififi6f' + str(3 * POINTS) + 'f'
SECTION = os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_match.raw')
ACTIONS = (2, 2, 3, 3, 3, 4, 4, 4, 4, 5, 6, 7, 7, 8, 10, 16, 18, 13)


def check(library: str, exe: str, image: str, crt: str, one: str, count: str, seed: str, store: str | None = None) -> int:
    m, r, a = MatchFrames(exe, image, crt), random.Random(int(seed)), int(one)
    def second_user(e) -> None:                  # as contact_follow gives the other side a controller
        first = m.pointer(m.pointer(REGISTRY) + 384)
        if m.read(first + ENTRY, 1)[0]: m.write(first + ENTRY, b'\0\1\1' + m.read(first + 3, 13) + b'\1' + m.read(first + 17, 15) + struct.pack('<I', a) + m.read(first + 36, ENTRY - 36))
    m.on(0x1404294C0, second_user), m.mu.ctl_flush_tb()
    for _ in range(12):
        m.messages[1] = struct.pack('<4BI8x', 4, 0, 0, 0, 90 | 100 << 9)
        try: into_a_frame(m, TARGET, lambda: struct.unpack('<i', m.read(m.reg('r8') + 4, 4))[0] == a)
        except RuntimeError: continue
        break
    else: sys.exit('the player never pressed')
    this, given_by = m.reg('rcx'), m.reg('r8')
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, pick, rate, registry = bodies.put, r.choice, bodies.rate, bodies.registry
    lists, ball, message = m.pointer(bodies.shared + 24), m.pointer(registry + 64), m.pointer(given_by + 40)
    pitch, rival = m.read(m.pointer(registry + 10920), 72), m.read(this, 144)
    out, record, pace, action_out, vector = (m.synthetic(name, size) for name, size in (('target', 64), ('candidate', 4096), ('pace', 64), ('action', 64), ('vector', 64)))
    for at, size in ((out, 64), (record, 4096), (pace, 64), (action_out, 64), (vector, 64)): m.define(at, bytes(size), 'made up', 'made up')
    bits = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]

    def call(function: int, *arguments: int, xmm1: float = 0.0, xmm2: float = 0.0):
        m.mu.reg_write(UC_X86_REG_XMM1, bits(xmm1)), m.mu.reg_write(UC_X86_REG_XMM2, bits(xmm2))
        done = m.call(function, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return done

    number = lambda done: struct.unpack('<f', struct.pack('<I', done.xmm0 & 0xFFFFFFFF))[0]
    team = int(a > 10)
    put(bodies.teams[team] + 1767, 'B', 0), put(bodies.teams[team] + 47312, 'i', 255), put(bodies.teams[team] + 34768 + 8 * (a % 11), 'Q', 0)
    for _ in range(int(count)):
        b, side, owned, loose_kind = r.randrange(1, 11) + 11 * (1 - team), pick((1, -1)), r.random() < 0.65, r.random()
        his = three(r.uniform(-51, 51), 0, r.uniform(-33, 33)) if r.random() < 0.7 else three(-side * r.uniform(25, 52), 0, r.uniform(-24, 24))
        first = around(his, r.uniform(0, 360), pick((r.uniform(0.3, 2), r.uniform(1, 6), r.uniform(3, 14), r.uniform(10, 40))))
        to_him, his_way = heading(first, his), r.uniform(0, 360) if r.random() < 0.6 else (90 if side < 0 else 270) + r.uniform(-60, 60)
        if r.random() < 0.15: his_way = to_him + r.uniform(-40, 40)
        his_facing = his_way + pick((r.uniform(-8, 8), r.uniform(-60, 60), r.uniform(-180, 180)))
        facing = to_him + pick((r.uniform(-15, 15), r.uniform(-60, 60), r.uniform(-180, 180)))
        near = r.random() < 0.15                 # he is close to the ball himself
        begins = around(first, r.uniform(0, 360), r.uniform(0.2, 2)) if near else around(his, his_facing + r.uniform(-60, 60), r.uniform(0.2, 2)) if owned or loose_kind < 0.4 else around(first, r.uniform(0, 360), r.uniform(0.5, 20))
        rolls, kmh = (his_way if owned else r.uniform(0, 360)) + r.uniform(-30, 30), pick((0, r.uniform(0, 14), r.uniform(8, 40), r.uniform(20, 90)))
        points = path(r, begins, rolls % 360, kmh, 0.11 if r.random() < 0.8 else r.uniform(0.3, 2.5), rate)
        velocity = three(*((q - p) * rate for p, q in zip(points[0], points[1])))
        for n, p in enumerate(points): put(ball + 136 + 40 * n, '3f', *p)
        ball_way = heading((0, 0, 0), velocity) if kmh else r.uniform(0, 360)
        put(ball + 10564, 'f', ball_way), put(ball + 10568, '3f', *velocity)
        put(bodies.holder, 'i', b if owned else 255), put(bodies.teams[1 - team] + 120, 'i', b), put(bodies.teams[team] + 120, 'i', pick((a, 255)))
        put(bodies.teams[team] + 592, 'f', 90.0 if side > 0 else 270.0), put(bodies.teams[team] + 596, 'b', side)
        soon = points[min(10, POINTS - 1)]
        if not owned and r.random() < 0.3:        # the opponent between him and the ball
            shift = around(his, to_him + r.uniform(-25, 25), r.uniform(1, 6)); points = [three(p[0] - points[0][0] + shift[0], p[1], p[2] - points[0][2] + shift[2]) for p in points]
            for n, p in enumerate(points): put(ball + 136 + 40 * n, '3f', *p)
            soon = points[min(10, POINTS - 1)]
        play = soon if r.random() < 0.5 else around(soon, r.uniform(0, 360), pick((r.uniform(0, 2), r.uniform(0, 12))))
        plays = pick((a, b, 255, 255, b, b))
        meets = around(points[r.randrange(POINTS)], r.uniform(0, 360), r.uniform(0, 1.5))
        looks = pick((points[1], points[1], his, around(first, r.uniform(0, 360), r.uniform(1, 10))))
        put(lists + 149548, '3f', *play), put(lists + 149560, 'i', plays)
        packed, places = b'', {a: first, b: his}
        for p, place, front, goes in ((a, first, facing, facing + pick((0, r.uniform(-20, 20), r.uniform(-180, 180)))), (b, his, his_facing, his_way)):
            of = lambda table: m.pointer(registry + table + 40 * p)
            data, act, live = of(40 * 0xBF), of(6600), of(40 * 0xF3)
            faces, fast = f32(front % 360), pick((0, r.uniform(0, 8), r.uniform(6, 16), r.uniform(14, 30))) / 3.6 / rate
            step = three(math.sin(math.radians(goes)) * fast, 0, math.cos(math.radians(goes)) * fast)
            action, frame, touch, gait = pick(ACTIONS), r.randrange(40), pick((0, r.randrange(1, 40), r.randrange(1, 40))), pick((1, 1, 2, 3, 3, 4, 5, 0))
            work, action_way = pick((52, 52, 52, 7, 2) if p == a else (0, 2, 5, 17)), f32((faces + pick((0, r.uniform(-15, 15), r.uniform(-180, 180)))) % 360)
            put(data, 'B', 1), put(data + 4, 'B', 0), put(data + 8, '3f', *(looks if p == a else place)), put(data + 1364, 'f', faces), put(data + 1372, '3f', *place), put(data + 1396, '3f', *step), put(data + 1456, 'i', gait)
            put(data + 1488, 'i', work), put(data + 1612, '3f', 0, 0, 0)
            put(act + 1, 'B', action), put(act + 26, '2H', frame, touch), put(act + 64, 'B', gait), put(act + 292, 'f', action_way)
            put(data + 0x3f4, 'B', 1), put(data + 0x108, 'B', 0), put(data + 0x3fc, 'f', (0, 5, 11, 16, 28)[planned := r.randrange(5)])
            call(EXPECTED_STEP, data, vector, xmm2=f32(0.6944444) / rate)
            expected = struct.unpack('<3f', m.read(vector, 12))
            packed += struct.pack('<' + BODY, action, frame, touch, gait, work, planned, faces, number(call(WAY, data, xmm1=0.69444442 / rate)), 0.0, action_way, *place, *step, *expected)
            if p == a: mine, live_a = data, live
        aggression, sprints = r.choice((r.randint(40, 99), r.randint(60, 95), 99, 40)), r.random() < 0.5
        put(live_a + 0x70 + 31, 'B', aggression)
        put(mine + 0, 'B', 1)
        own_point = m.pointer(registry + 40 * 0xF3 + 40 * a)
        put(own_point + 5124, 'B', with_opponent := r.random() < 0.3), put(own_point + 5140, '3f', *meets), put(own_point + 5152, '3f', *meets)
        put(message + 4, 'I', r.randrange(360) | 100 << 9 | sprints << 16)
        for p, q in ((a, b), (b, a)):
            put(lists + 141524 + 88 * p + 4 * q + 5800, 'f', heading(places[p], places[q]))
            put(lists + 142924 + 200 * p + 178 + q, 'B', 3), put(lists + 142924 + 200 * p + 8 * (11 * (q > 10) + 3) + 4, 'f', f32((first[0] - his[0]) ** 2 + (first[2] - his[2]) ** 2))
        bodies.board.fill()
        on, kept, closes = r.random() < 0.8, pick((0, 0, 1, -1)), r.random() < 0.6
        m.write(this, rival), put(this + 72, 'i', b), put(this + 88, 'i', 7 * on), put(this + 92, 'B', 0), put(this + 104, '3f', *play), put(this + 120, 'f', kept * on), put(this + 124, 'f', 0), put(this + 128, 'f', -1), put(this + 132, 'B', closes and on)
        touched, kept_target = r.random() < 0.15, around(first, r.uniform(0, 360), r.uniform(0.5, 12))
        put(m.pointer(bodies.shared + 224) + TOUCH + 16, 'i', struct.unpack('<i', m.read(m.pointer(registry + 624) + 4504, 4))[0] - (0 if touched else r.randrange(1, 60))), put(this + 104, '3f', *kept_target)
        call(TARGET, this, out, given_by)
        target = struct.unpack('<3f', m.read(out, 12))
        call(ALONG, this, given_by, record, out), put(pace, 'i', 0), put(action_out, 'i', 0), call(PACE, this, given_by, record, out, pace, action_out)
        style = call(STYLE, this, given_by, out).rax & 0xFF
        chosen, kind = (struct.unpack('<i', m.read(at, 4))[0] for at in (pace, action_out))
        side_of_him, = struct.unpack('<f', m.read(this + 120, 4))
        to_goal, = struct.unpack('<f', m.read(lists + (141528 if side > 0 else 141524), 4))
        given = packed + struct.pack('<2fif3fi3fi3f2f4ififi3f', math.sqrt(bodies.board.squared(a)), back(bodies.board.from_ball(b)), owned, ball_way, *play, plays == a, *meets, touched, *looks, to_goal, back(bodies.board.from_ball(a)), with_opponent, side, sprints, aggression, rate, on, kept * on, closes and on, *kept_target)
        frames.append((given + struct.pack('<3f', *velocity) + b''.join(struct.pack('<3f', *p) for p in points[:POINTS]), struct.pack('<3f3ifi3f', *target, kind, chosen, style, side_of_him, m.read(this + 132, 1)[0], *struct.unpack('<3f', m.read(this + 104, 12)))))
        seen[('has it' if owned else 'loose', kind, chosen, 'beside' if side_of_him else 'straight')] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'press', [frames], GIVEN, '<3f3ifi3f', store, [open(SECTION, 'rb').read()[15136:15264], pitch], near=2e-5)


if __name__ == '__main__':
    arguments = [x for x in sys.argv[1:] if '=' not in x]
    sys.exit(check(*arguments, *(x.split('=', 1)[1] for x in sys.argv[1:] if x.startswith('store='))))
