#!/usr/bin/env python3
"""Standing and sliding tackles: the port against the original with made-up pairs inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: tackle_check.py choice|pressed|touch|slide|slide_touch|aim <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]

choice: tackle_choice.h against 0x140791870; pressed: whether he may begin one by himself, against 0x1407902C0; touch: tackle_touch.h against 0x14078B860; slide: slide_choice.h against 0x140788DA0;
slide_touch: slide_touch.h against 0x1407860C0; aim: slide_aim.h against 0x140973570 and 0x140A50E00
"""
from __future__ import annotations

import collections
import functools
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM1, UC_X86_REG_XMM2

from command_check import REGISTRY, MatchFrames, compare, into_a_frame, pesemu
from contact_check import ABILITY, Bodies
from match_frames import PLAYERS

SEARCH, WAY, SPEED, EXPECTED, POINT = 0x140791870, 0x140458740, 0x140477130, 0x140A6C8F0, 0x140A6CF70
TOUCH, TRIAL = 0x14078B860, 0x1407902C0
BODY, POINTS = '6i5f9f', 40
SLIDE, OPPONENT, BETWEEN, AIM = 0x140788DA0, 0x140A50E00, 0x140439E50, 0x140973570
SLIDE_TOUCH, SLIDES = 0x1407860C0, (3204, 3205, 3206, 3207, 3208, 3209, 3210, 3211, 3212, 3213, 3214, 3215, 3216, 3217, 4066, 4067, 4070, 4071, 4072, 4073)
RESULT = '10i3f15f'


def tackle(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None, pressed: bool = False) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, rate = bodies.put, r.choice, bodies.rate
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    floats = lambda at, n: struct.unpack('<%df' % n, m.read(at, 4 * n))
    request, trial, vector = (m.synthetic(name, 1024) for name in ('request', 'tackle', 'vector'))
    for at in (request, trial, vector): m.define(at, bytes(1024), 'made up', 'made up')
    out = trial + 40
    ball, match = m.pointer(bodies.registry + 64), m.pointer(bodies.registry + 624)
    points = [m.call(POINT, ball, n).rax for n in range(POINTS)]
    m.replace(0x140479470, lambda e: m.reg('rax', made['steered'])), m.replace(0x140A40BC0, lambda e: m.reg('rax', 3 if made['aggressive'] > 1 else 0)), m.replace(0x140A3B520, lambda e: m.reg('rax', 0))
    info = m.pointer(m.pointer(PLAYERS + 8) + 2008) + 2744
    m.replace(m.pointer(m.pointer(info) + 0x28), lambda e: m.reg('rax', made['pace']))
    if pressed: m.replace(0x140A539D0, lambda e: m.reg('rax', made['beside'] < struct.unpack('<f', struct.pack('<I', e.mu.reg_read(UC_X86_REG_XMM2) & 0xFFFFFFFF))[0]))
    m.mu.ctl_flush_tb()
    row = m.call(0x141E5CA20, m.pointer(0x1437F4808), 60).rax
    limits = m.read(row + 8, 148)                # section tackle.o of constant_player.bin; the file has the first 100 bytes last, their offset in front
    limits = struct.pack('<I', 64) + limits[100:].ljust(60, b'\0') + limits[:100]

    def number(function: int, *arguments: int, share: float = 0.0) -> float:
        m.mu.reg_write(UC_X86_REG_XMM1, struct.unpack('<I', struct.pack('<f', share))[0])
        done = m.call(function, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return struct.unpack('<f', struct.pack('<I', done.xmm0 & 0xFFFFFFFF))[0]

    for _ in range(int(count)):
        a = r.randrange(1, 11) + pick((0, 11))
        b = r.randrange(1, 11) + (0 if a > 10 else 11)
        pressing, facing, apart = pressed or r.random() < 0.45, r.uniform(0, 360), pick((0.6, 1.0, 1.6, 2.5))
        who = b if pressed or r.random() < 0.9 else 255
        owner = pick((b, b, b, b, 255, a)) if who == b else pick((255, a))
        put(bodies.holder, 'i', owner)
        first = tuple(map(f32, (r.uniform(-20, 20), 0, r.uniform(-20, 20))))
        way = math.radians(facing + r.uniform(-1, 1) * pick((15, 60, 180)))
        places = [first, (f32(first[0] + math.sin(way) * apart * r.uniform(0.4, 1)), 0.0, f32(first[2] + math.cos(way) * apart * r.uniform(0.4, 1)))]
        fast = pick((0, 4, 8, 13, 17, 22, 26))
        given = b''
        for p, place in zip((a, b), places):
            of = lambda table: m.pointer(bodies.registry + table + 40 * p)
            his, act, live, object_ = of(40 * 0xBF), of(6600), of(40 * 0xF3), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
            action = pick((2, 3, 4, 5, 6, 7, 18, 8, 13, r.randrange(94))) if p == b else pick((2, 3, 4))
            frame = r.randrange(0, 30)
            touch, clip, gait = pick((0, max(0, frame + r.randint(-6, 20)))), pick((r.randrange(1, 4389), r.randrange(1201, 1211))), pick((0, 2, 3, 5))
            work = pick((0, 2, 5, 17, 52, 52, 53))
            heading = f32((facing + (r.uniform(-1, 1) * pick((20, 60, 180)) if p == b else 0)) % 360)
            second, kick = (f32((heading + r.uniform(-1, 1) * pick((10, 60, 180))) % 360) for _ in 'ab')
            go, size = math.radians(heading + r.uniform(-1, 1) * pick((10, 40, 180))), max(0, fast + r.uniform(-4, 4)) / 3.6 / rate
            before = tuple(f32(v - d) for v, d in zip(place, (math.sin(go) * size, 0, math.cos(go) * size)))
            step = tuple(f32(v - w) for v, w in zip(place, before))
            shift, moved = [f32(r.uniform(-0.02, 0.02)) for _ in 'xz'], r.random() < 0.3
            put(act + 1, 'B', action), put(act + 24, 'H', clip), put(act + 26, 'H', frame), put(act + 28, 'H', touch), put(act + 64, 'B', gait), put(act + 284, 'f', kick)
            put(object_ + 8, '3f', *place), put(object_ + 20, '3f', *before), put(object_ + 32, 'f', heading)
            put(his + 1364, 'f', heading), put(his + 1368, 'f', second), put(his + 1372, '3f', *place), put(his + 1396, '3f', *step), put(his + 1456, 'i', 0), put(his + 1488, 'i', work)
            put(his + 1612, '3f', *((shift[0], 0, shift[1]) if moved else (0, 0, 0))), put(his + 1633, 'B', moved)
            if p == a:
                abilities, aggressive = [r.randint(35, 99) for _ in 'ab'], pick((0, 0, 1, 2))
                made.update(steered=r.random() < 0.5, aggressive=aggressive, pace=pick((0, 1, 2, 3, 3)))
                put(live + 0x70 + 30, '2B', *abilities), put(live + 0x70 + 72, 'I', 0x1000 if aggressive else 0)
                put(object_ + 15128, 'f', body := f32(r.uniform(0.9, 1.1)))
                object_a, live_a = object_, live
                abilities = [m.call(ABILITY, object_, n).rax & 0xFF for n in (30, 31)]
            else:
                if pressed and r.random() < 0.5: put(his + 1364, 'f', heading := f32((math.degrees(way) + 180 + r.uniform(-1, 1) * pick((60, 140))) % 360))   # he comes from the front
                put(act + 292, 'f', sends := f32((heading + r.uniform(-1, 1) * pick((10, 60, 180))) % 360))
            share = 0.69444442 / rate
            m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', share))[0])
            m.call(EXPECTED, his, vector)
            expected = floats(vector, 3)
            given += struct.pack('<' + BODY, action, frame, touch, clip, gait, work, heading, number(WAY, his, share=0.69444442 / rate), number(SPEED, his), second, kick, *place, *step, *expected)
        # the ball: at the opponent's feet or loose, on a straight way, level, rising or falling
        go, size = math.radians(facing + r.uniform(-1, 1) * pick((30, 90, 180))), pick((0, 0.02, 0.06, 0.1, 0.25))
        at = [f32(v + r.uniform(-0.6, 0.6)) for v in (places[1] if r.random() < 0.7 else places[0])]
        height, rise = pick((0.11, 0.11, 0.5)), pick((0, 0, 0.05, 0.2, -0.05))
        path = [(f32(at[0] + math.sin(go) * size * n), f32(max(0.11, height + rise * n)), f32(at[2] + math.cos(go) * size * n)) for n in range(POINTS)]
        for where, point in zip(points, path): put(where, '3f', *point)
        moves = r.random() < 0.9
        ball_way = f32(math.degrees(go) % 360)
        put(ball + 10564, 'f', ball_way), put(ball + 10568, '3f', *((f32(math.sin(go)), 0, f32(math.cos(go))) if moves else (0, 0, 0)))
        now, last = 5000, 5000 - r.randrange(0, 30)
        put(match + 4504, 'i', now)
        done = m.call(0x140A3E190, m.pointer(m.call(m.pointer(m.pointer(object_a + 2744)), object_a + 2744).rax + 224), 0)
        put(done.rax + 16, 'i', last)
        kind, charges = pick((0, 0, 2, 3, 5)), r.random() < 0.3
        put(request, '256x'), put(request + 140, '3f2i2B', *path[0], who, kind, pressing, charges)
        put(out, '128x'), put(out, '2i', 2410, 9), put(out + 16, 'f', 1.0), put(out + 56, 'i', 255), put(out + 64, '2i', 7, 7)
        work_a = struct.unpack_from('<i', given, 20)[0]
        made['beside'] = f32(pick((0.1, 0.35, 0.45, 0.8, 0.8, 0.8, 0.8, 0.8, 0.8, 0.8)))   # how far from the ball's way somebody stands who gets to it first
        if pressed: put(trial, '64x')
        done = m.call(TRIAL, trial, object_a, ball, request, trial + 512) if pressed else m.call(SEARCH, out, object_a, request, work_a)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        given += struct.pack('<5i3f', who, owner, kind, pressing, charges, *(places[owner == b] if owner <= 21 else (0, 0, 0)))
        given += struct.pack('<3f8i', body, rate, ball_way, moves, now, last, *abilities, aggressive, made['steered'], made['pace']) + b''.join(struct.pack('<3f', *p) for p in path)
        whole, half, real = (lambda n: struct.unpack('<i', m.read(out + n, 4))[0]), (lambda n: struct.unpack('<h', m.read(out + n, 2))[0]), (lambda n, k=1: floats(out + n, k))
        found, reason = done.rax & 0xFF, struct.unpack('<i', m.read(trial + 512, 4))[0] if pressed else whole(68)
        if pressed: given += struct.pack('<2f', sends, made['beside'])
        want = struct.pack('<' + RESULT, found, whole(0), whole(4), m.read(out + 100, 1)[0], half(12), half(14), whole(56), whole(60), whole(64), reason, *real(8), *real(16), *real(104),
                           *real(20, 3), *real(32, 3), *real(44, 3), *real(72, 3), *real(84, 3))
        frames.append((given, want))
        seen[('found' if found else 'not found'), whole(64), whole(0) if found else reason] += 1
    print(dict(seen.most_common(40)))
    return compare(library, 'pressed_tackle' if pressed else 'tackle', [frames], '<' + 2 * BODY + '5i3f3f8i' + '%df' % (3 * POINTS) + ('2f' if pressed else ''), '<' + RESULT, store, [limits], near=2e-5)


CLIPS = (79, 3269, 3270, 3271, 3272, 3276, 3277, 3277, 3278, 3280, 3284, 3285, 3286, 3288, 3290, 3291, 3293, 3295, 3295, 3296, 3304, 3309, 3310, 3311, 3313, 3314, 3825, 3943, 4339, 4340)


def touch(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, pick, rate = bodies.put, r.choice, bodies.rate
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    work, record, vector = (m.synthetic(name, 1024) for name in ('tackle', 'record', 'vector'))
    for at in (work, record, vector): m.define(at, bytes(1024), 'made up', 'made up')
    ball, pitch = m.pointer(bodies.registry + 64), m.read(m.pointer(bodies.registry + 10920), 72)
    points = [m.call(POINT, ball, n).rax for n in range(2)]
    LINE, WIDE = 52.56, 34.06
    for _ in range(int(count)):
        a = r.randrange(1, 11) + pick((0, 11))
        b = r.randrange(1, 11) + (0 if a > 10 else 11)
        clip, mirrored, other, side = pick(CLIPS), r.random() < 0.5, r.random() < 0.85, pick((1, -1))
        # half of the time near his own goal or a side line there
        near = pick((0, 0, 1, 2))
        place = tuple(map(f32, (r.uniform(-LINE, LINE), 0, r.uniform(-WIDE, WIDE)) if near == 0 else (-side * r.uniform(36, LINE), 0, r.uniform(-12, 12)) if near == 1 else (-side * r.uniform(5, LINE), 0, pick((-1, 1)) * r.uniform(18, WIDE))))
        facing = f32(r.uniform(0, 360))
        way, start = f32((facing + r.uniform(-1, 1) * pick((5, 40, 180))) % 360), f32((facing + r.uniform(-1, 1) * pick((5, 40))) % 360)
        around = lambda metres, height=0.0: tuple(map(f32, (place[0] + r.uniform(-metres, metres), height, place[2] + r.uniform(-metres, metres))))
        victim, body = around(pick((0.6, 1.5))), f32(r.uniform(0.86, 1.13))
        go, fast = math.radians(start + r.uniform(-30, 30)), pick((0, 3, 9, 17, 24, 31)) / 3.6 / rate
        step = tuple(map(f32, (math.sin(go) * fast, 0, math.cos(go) * fast)))
        go, fast = r.uniform(0, 2 * math.pi), pick((0, 3, 6, 12, 25)) / 3.6 / rate
        his_step = tuple(map(f32, (math.sin(go) * fast, 0, math.cos(go) * fast)))
        now = around(0.8, pick((0.11, 0.11, 0.4)))
        then = tuple(map(f32, (now[0] + r.uniform(-0.2, 0.2), now[1], now[2] + r.uniform(-0.2, 0.2))))
        feet = [tuple(map(f32, (victim[0] + r.uniform(-0.6, 0.6), r.uniform(0, 0.2), victim[2] + r.uniform(-0.6, 0.6)))) for _ in 'ab']
        of = lambda table, p: m.pointer(bodies.registry + table + 40 * p)
        object_ = m.pointer(m.pointer(PLAYERS + 8 * a) + 2008)
        put(object_ + 8, '3f', *place), put(object_ + 32, 'f', facing), put(object_ + 2784, 'H', clip), put(object_ + 3044, 'f', way), put(object_ + 9330, 'B', mirrored)
        put(object_ + 9340, 'f', start), put(object_ + 9344, '3f', *step), put(object_ + 15128, 'f', body)
        his, act = of(40 * 0xBF, b), of(6600, b)
        put(his + 1372, '3f', *victim), put(his + 1396, '3f', *his_step), put(act + 148, '3f', *feet[0]), put(act + 160, '3f', *feet[1])
        put(m.pointer(bodies.registry + 40 * (161 + (a > 10))) + 596, 'b', side)
        put(points[0], '3f', *now), put(points[1], '3f', *then)
        put(work, '128x'), put(work + 28, 'i', b if other else 255), put(record, '512x')
        m.mu.reg_write(UC_X86_REG_XMM1, struct.unpack('<I', struct.pack('<f', 0.69444442 / rate))[0])
        done = m.call(WAY, his)
        his_way = struct.unpack('<f', struct.pack('<I', done.xmm0 & 0xFFFFFFFF))[0]
        done = m.call(TOUCH, work, object_, record, ball)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        kept = clip == 3277
        given = struct.pack('<3i', clip, mirrored, other) + struct.pack('<28f', body, rate, *place, facing, way, start, *step, -side, *now, *then, *victim, his_way, *feet[0], *feet[1])
        want = struct.pack('<2i', kept, struct.unpack('<i', m.read(record + 100, 4))[0] if kept else 0) + m.read(record + (32 if kept else 156), 12)
        frames.append((given, want))
        seen[clip] += 1
    print(dict(seen.most_common(40)))
    return compare(library, 'tackle_touch', [frames], '<3i28f', '<2i3f', store, [pitch], near=1e-6)


def slide(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, rate = bodies.put, r.choice, bodies.rate
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    around = lambda at, off: f32((at + r.uniform(-1, 1) * pick(off)) % 360)
    order, out, vector, ends = (m.synthetic(name, 1024) for name in ('order', 'slide', 'vector', 'two places'))
    for at in (order, out, vector, ends): m.define(at, bytes(1024), 'made up', 'made up')
    ball, lists = m.pointer(bodies.registry + 64), m.pointer(bodies.shared + 24)
    now = m.call(POINT, ball, 0).rax
    m.replace(OPPONENT, lambda e: m.reg('rax', made['who'])), m.mu.ctl_flush_tb()
    limits = m.read(m.call(0x141E5CA20, m.pointer(0x1437F4808), 59).rax + 8, 32)   # section sliding.o of constant_player.bin

    def direction(a: tuple, b: tuple) -> float:
        put(ends, '6f', *a, *b), m.call(BETWEEN, vector, ends, ends + 12)
        return struct.unpack('<f', m.read(vector, 4))[0]

    def step_of(way: float, kmh: float) -> tuple:
        size = kmh / 3.6 / rate
        return f32(math.sin(math.radians(way)) * size), 0.0, f32(math.cos(math.radians(way)) * size)

    for _ in range(int(count)):
        a = r.randrange(1, 11) + pick((0, 11))
        b = r.randrange(1, 11) + (0 if a > 10 else 11)
        made['who'] = who = pick((b, b, b, b, 255))
        owner = pick((b, b, b, 255)) if who == b else pick((255, a))
        put(bodies.holder, 'i', owner)
        facing, fast, along = f32(r.uniform(0, 360)), pick((0, 4, 9, 12, 15, 18, 21, 24, 27, 30)), r.random() < 0.5
        place = tuple(map(f32, (r.uniform(-20, 20), 0, r.uniform(-20, 20))))
        near = lambda at, way, metres, height=0.0: (f32(at[0] + math.sin(math.radians(way)) * metres), f32(height), f32(at[2] + math.cos(math.radians(way)) * metres))
        aim = near(place, around(facing, (10, 30, 60, 180)), r.uniform(0.4, pick((2, 3, 4.5))), 0.11)
        his = near(aim, r.uniform(0, 360), r.uniform(0.2, 1.2)) if r.random() < 0.7 else near(place, r.uniform(0, 360), r.uniform(0.4, 1.6))
        given, of = b'', lambda table, p: m.pointer(bodies.registry + table + 40 * p)
        other_facing = around(facing, (15, 40, 80, 180))
        for p, at, front, kmh in ((a, place, facing, fast), (b, his, other_facing, pick((0, 8, 16, 25)))):
            data, act, object_ = of(40 * 0xBF, p), of(6600, p), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
            before = tuple(f32(v - d) for v, d in zip(at, step_of(around(front, (5, 20, 60, 180)), max(0, kmh + r.uniform(-1.5, 1.5)))))
            step = tuple(f32(v - w) for v, w in zip(at, before))
            put(object_ + 8, '3f', *at), put(object_ + 20, '3f', *before), put(object_ + 32, 'f', front)
            put(data + 1364, 'f', front), put(data + 1372, '3f', *at), put(data + 1396, '3f', *step), put(data + 1456, 'i', 0)
            m.mu.reg_write(UC_X86_REG_XMM1, struct.unpack('<I', struct.pack('<f', 0.69444442 / rate))[0])
            way = struct.unpack('<f', struct.pack('<I', m.call(WAY, data).xmm0 & 0xFFFFFFFF))[0]
            given += struct.pack('<8f', front, way, *at, *step)
        action, other_action, goal = pick((2, 2, 2, 3, 4, 11, 12)), pick((2, 4, 4, 9, 13)), around(other_facing, (10, 40, 180))
        mine, live, data = m.pointer(m.pointer(PLAYERS + 8 * a) + 2008), of(40 * 0xF3, a), of(40 * 0xBF, a)
        put(mine + 2761, 'B', action), put(of(6600, b) + 1, 'B', other_action), put(of(6600, b) + 292, 'f', goal)
        target = near(place, r.uniform(0, 360), r.uniform(1, 9))
        put(data + 4, 'B', 0), put(data + 8, '3f', *target)
        put(live + 0x70 + 30, 'B', r.randint(35, 99)), put(live + 0x70 + 52, 'B', pick((0, 1)))
        winning, left = (m.call(ABILITY, mine, n).rax & 0xFF for n in (30, 52))
        put(mine + 15128, 'f', body := f32(r.uniform(0.9, 1.1)))
        here = near(aim, r.uniform(0, 360), pick((0, 0.5, 2)), 0.11)
        ball_way, kmh = around(facing if along else other_facing, (10, 20, 50, 180)), pick((0, 6, 14, 25, 60))
        flies, flew = [tuple(f32(v * rate) for v in step_of(w, kmh)) for w in (ball_way, around(ball_way, (0, 5)))]
        put(now, '3f', *here), put(ball + 10564, 'f', ball_way), put(ball + 10568, '3f', *flies), put(ball + 10592, '3f', *flew)
        put(lists + 141524 + 5800 + 88 * a + 4 * b, 'f', direction(place, his)), put(lists + 0x247D4 + 4 * a, 'f', from_ball := around(direction(here, place), (0, 10, 40)))
        cuts = r.random() < 0.25
        put(order, '256x'), put(order + 124, '3fi', *aim, cuts)
        put(out, '128x'), put(out + 4, '2i', 3045, 18), put(out + 20, 'f', 1.0)
        done = m.call(SLIDE, out, mine, order, 1)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        given = struct.pack('<7i5f', who, owner, action, other_action, cuts, left == 1, winning, body, rate, ball_way, from_ball, goal) + given + struct.pack('<15f', *aim, *target, *here, *flies, *flew)
        w = m.read(out, 76)
        whole, real = (lambda n: struct.unpack_from('<i', w, n)[0]), (lambda n, k=1: struct.unpack_from('<%df' % k, w, n))
        want = struct.pack('<7i12f', whole(4), whole(8), struct.unpack_from('<h', w, 12)[0], w[24], whole(16), whole(0), whole(72), *real(20), *real(28), *real(32), *real(36, 3), *real(48, 3), *real(60, 3))
        frames.append((given, want))
        seen[whole(4), struct.unpack_from('<h', w, 12)[0], whole(72)] += 1
    print(dict(seen.most_common(40)))
    return compare(library, 'slide', [frames], '<7i5f16f15f', '<7i12f', store, [limits], near=2e-5)


def slide_touch(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, rate = bodies.put, bodies.rate
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    work, record = (m.synthetic(name, 1024) for name in ('slide', 'record'))
    for at in (work, record): m.define(at, bytes(1024), 'made up', 'made up')
    ball = m.pointer(bodies.registry + 64)
    points = [m.call(POINT, ball, n).rax for n in range(2)]
    for _ in range(int(count)):
        clip, mirrored, keeps = r.choice(SLIDES), r.random() < 0.5, r.random() < 0.3
        facing = f32(r.uniform(0, 360))
        goal, ball_way = (f32((facing + r.uniform(-1, 1) * r.choice((20, 60, 180))) % 360) for _ in 'ab')
        now = tuple(map(f32, (r.uniform(-50, 50), 0.11, r.uniform(-30, 30))))
        object_ = m.pointer(m.pointer(PLAYERS + 8 * r.randrange(1, 11)) + 2008)
        put(object_ + 32, 'f', facing), put(object_ + 2784, 'H', clip), put(object_ + 3052, 'f', goal), put(object_ + 9330, 'B', mirrored)
        put(points[0], '3f', *now), put(points[1], '3f', now[0] + 0.1, now[1], now[2]), put(ball + 10564, 'f', ball_way)
        put(work, '128x'), put(work + 20, 'i', keeps), put(record, '512x')
        done = m.call(SLIDE_TOUCH, work, object_, record, ball)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        whole = lambda n: struct.unpack('<i', m.read(record + n, 4))[0]
        if whole(0) != 11 or keeps and struct.unpack('<2f', m.read(record + 88, 8))[0] != 1.0 and not seen: print('record', whole(0), m.read(record, 280).hex())
        frames.append((struct.pack('<3i7f', clip, mirrored, keeps, facing, goal, ball_way, *now, rate),
                       struct.pack('<3i', keeps, whole(100) if keeps else 0, 0 if keeps else whole(268) & 0xFF) + m.read(record + (32 if keeps else 156), 12)))
        seen[clip] += 1
    print(dict(seen.most_common(40)))
    return compare(library, 'slide_touch', [frames], '<3i7f', '<3i3f', store, near=1e-6)


def aim(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, pick, rate = bodies.put, r.choice, bodies.rate
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    around = lambda at, off: f32((at + r.uniform(-1, 1) * pick(off)) % 360)
    unit, order, vector, ends = (m.synthetic(name, 4096) for name in ('unit', 'order', 'vector', 'two places'))
    for at in (unit, order, vector, ends): m.define(at, bytes(4096), 'made up', 'made up')
    ball, lists = m.pointer(bodies.registry + 64), m.pointer(bodies.shared + 24)
    points = [m.call(POINT, ball, n).rax for n in range(POINTS)]
    touch_seen = struct.unpack('<f', m.read(m.call(0x141E5CA20, m.pointer(0x1437F4808), 60).rax + 128, 4))[0]
    runs_from = struct.unpack('<f', m.read(m.call(0x141E5CA20, m.pointer(0x1437F4808), 59).rax + 16, 4))[0]
    near = lambda at, way, metres, height=0.0: (f32(at[0] + math.sin(math.radians(way)) * metres), f32(height), f32(at[2] + math.cos(math.radians(way)) * metres))
    toucher = m.call(0x140A3E880, m.pointer(bodies.shared + 224)).rax

    def step_of(way: float, kmh: float) -> tuple:
        return near((0, 0, 0), way, kmh / 3.6 / rate)

    for _ in range(int(count)):
        a = r.randrange(1, 11) + pick((0, 11))
        b = r.randrange(1, 11) + (0 if a > 10 else 11)
        present, owns, work, winning = r.random() < 0.85, r.random() < 0.6, pick((0, 5, 52)), r.randint(35, 99)
        owns = owns and present
        put(bodies.holder, 'i', b if owns else 255), [put(team + 120, 'i', b if present else 255) for team in bodies.teams], put(toucher, 'i', b // 11)
        place, facing, fast = tuple(map(f32, (r.uniform(-20, 20), 0, r.uniform(-20, 20)))), f32(r.uniform(0, 360)), pick((0, 8, 13, 20, 28))
        here = near(place, r.uniform(0, 360), r.uniform(0.3, pick((2, 5, 9))), pick((0.11, 0.11, 0.5)))
        his, his_facing = near(here, r.uniform(0, 360), pick((0.5, 1, 3, 6)) * r.random()), f32(r.uniform(0, 360))
        action, frame, touch = pick((2, 4, 4, 5, 6, 7, 8, 9, 10, 13)), r.randrange(0, 30), 0
        if r.random() < 0.85: touch = max(0, frame + r.randint(-3, 20))
        side, ball_way, kmh = pick((1, -1)), f32(r.uniform(0, 360)), pick((0, 5, 15, 40, 90))
        asked, goal = -1.0 if r.random() < 0.1 else around(ball_way, (10, 40, 180)), around(ball_way, (10, 40, 180))
        for p, at, front, speed in ((a, place, facing, fast), (b, his, his_facing, pick((0, 8, 16, 25)))):
            data, act, object_ = m.pointer(bodies.registry + 40 * 0xBF + 40 * p), m.pointer(bodies.registry + 6600 + 40 * p), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
            step = step_of(around(front, (5, 40)), max(0, speed + r.uniform(-1.5, 1.5)))
            before = tuple(f32(v - d) for v, d in zip(at, step))
            step = tuple(f32(v - w) for v, w in zip(at, before))
            put(object_ + 8, '3f', *at), put(object_ + 20, '3f', *before), put(object_ + 32, 'f', front)
            put(data + 1364, 'f', front), put(data + 1372, '3f', *at), put(data + 1396, '3f', *step), put(data + 1456, 'i', 0)
            if p == b:
                put(act + 1, 'B', action), put(act + 26, 'HH', frame, touch), put(act + 284, 'f', asked), put(act + 292, 'f', goal)
                his_step = step
            else:
                runs, moves, way_to_go = math.cos(math.radians(front)) * step[2] + math.sin(math.radians(front)) * step[0], pick((2, 2, 2, 4)), r.random() < 0.8
                runs = runs * rate * 3.6 >= runs_from
                target = near(place, r.uniform(0, 360), r.uniform(1, 9))
                put(act + 1, 'B', moves), put(data + 1488, 'i', work), put(data + 3, '2B', 0, way_to_go), put(data + 8, '3f', *((0, 0, 0) if way_to_go else target)), put(data + 24, '3f', *target)
                put(m.pointer(bodies.registry + 40 * 0xF3 + 40 * p) + 0x70 + 30, 'B', winning)
                mine = object_
        winning = m.call(ABILITY, mine, 30).rax & 0xFF
        flight = step_of(ball_way, kmh)
        path = [(f32(here[0] + flight[0] * n), here[1], f32(here[2] + flight[2] * n)) for n in range(POINTS)]
        for where, point in zip(points, path): put(where, '3f', *point)
        put(ball + 10564, 'f', ball_way), put(ball + 10568, '3f', *(v * rate for v in flight))
        put(ends, '6f', *here, *place), m.call(BETWEEN, vector, ends, ends + 12)
        put(lists + 0x247D4 + 4 * a, 'f', from_ball := around(struct.unpack('<f', m.read(vector, 4))[0], (0, 10, 40)))
        put(m.pointer(bodies.registry + 40 * (161 + (a > 10))) + 596, 'b', side)
        put(unit, '256x'), put(unit + 4, 'i', a), put(unit + 56, 'QQ', bodies.shared, mine), put(order, '4096x')
        at_ball = m.call(OPPONENT, bodies.shared, a).rax & 0xFF
        done = m.call(AIM, unit, order)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        given = struct.pack('<3i2f6f7i5f6f', action, frame, touch, asked, goal, *his, *his_step, present, owns, work, kmh != 0, moves == 2 and way_to_go, runs, winning, ball_way, from_ball, 270 if side == 1 else 90, touch_seen, rate, *place, *target)
        kind = struct.unpack('<i', m.read(order + 4 * 542, 4))[0]
        want = struct.pack('<2i', at_ball <= 21, kind == 12) + m.read(order + 4 * 556, 12)
        frames.append((given + b''.join(struct.pack('<3f', *p) for p in path), want))
        seen[action, at_ball <= 21, kind] += 1
    print(dict(seen.most_common(30)))
    return compare(library, 'slide_aim', [frames], '<3i2f6f7i5f6f%df' % (3 * POINTS), '<2i3f', store, near=3e-5)


if __name__ == '__main__':
    MODES = {'choice': tackle, 'pressed': functools.partial(tackle, pressed=True), 'touch': touch, 'slide': slide, 'slide_touch': slide_touch, 'aim': aim}
    if len(sys.argv) not in (8, 9) or sys.argv[1] not in MODES: sys.exit(__doc__)
    sys.exit(MODES[sys.argv[1]](*sys.argv[2:]))
