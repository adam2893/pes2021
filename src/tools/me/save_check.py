#!/usr/bin/env python3
"""A goalkeeper's save against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_check.py clips|step|flags|rules|search|trial|start|hands|crouch|kick|touch|letgo <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
clips: which movement of a group fits the place of the ball (save_clips.h against 0x14081FF70)
step: what he does before the dive (save_step.h against 0x14075E300)
flags: what the rules find out about the save, and where he turns to (save_choice.h against 0x14074D000 and 0x140751C70)
rules: how far, how high, to which side and in which manner, each rule by itself (save_choice.h against the methods 232, 288 and 344 of the six kinds, 0x1407515C0, 0x140752A40 and 0x140751000)
search: the whole choice, both looks (save_choice.h, find_save against 0x140769640)
trial: could he make that save, asked before he decides (save_trial.h, try_save against 0x140753FC0)
start: how the chosen movement begins (save_start.h, start_save against 0x1407601D0 and 0x140759DC0)
hands: how his hands are drawn to the ball (save_hands.h against 0x140763D40 and 0x14074E290)
crouch: how far his hips go down (save_hands.h against 0x140759C90 and 0x14074E290)
kick: where the ball goes from him (save_kick.h against 0x14074CF30 and 0x140813010, 0x140815E00, 0x1408108C0, 0x140813330)
touch: when he plays the ball, with which parts, and whether it is near enough (save_touch.h against the methods 360 and 184 of the six kinds)
letgo: which parts let the ball through after a touch, for every action (ball_parts.h against 0x1406EE3D0)
"""
from __future__ import annotations

import collections
import math
import os
import random
import struct
import sys

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_XMM1, UC_X86_REG_XMM2, UC_X86_REG_XMM3

from command_check import MatchFrames, compare, into_a_frame
from contact_check import Bodies
from duel_check import path, three
from match_frames import PLAYERS
from outdated_board import BALL_THEN, PLAYERS_THEN

PICK, LAST_TOUCH, TABLE, STEP, SKILL, WORLD = 0x14081FF70, 0x140A3E190, 0x14348DAC0, 0x14075E300, 0x140751FF0, 0x1436F3DC8
FLAGS_OF, TURN_OF, HEIGHT_OF, REACH_OF, SETTLE = 0x14074D000, 0x140751C70, 0x1407515C0, 0x140752A40, 0x140751000
PLAYED, ABILITY, ON_LIST, NUMBER, SPECIAL_SKILL = 0x1406E6960, 0x1406E6660, 0x1406B3920, 0x1406EA7B0, 0x1406EAD40
NO_MOVEMENT, MOVEMENT, BEGINS = 0x14074A5B0, 0x1407601D0, 0x140759DC0
HANDS_BEGIN, HANDS, HOLD_OF, INFO, TURN_OF_JOINT, TURNED, PALM = 0x140763D40, 0x14074E290, 0x1406B0950, 0x1406B0ED0, 0x141EB51F0, 0x140A93070, 0x1406EAEB0
LEAD, LEADS, LEAD_TO, LEAD_WEIGHT = 0x1406FA930, 0x1406FAE50, 0x1406FB0A0, 0x1406FB020
NO_LOWERING = 0x1406EB1E0, 0x1406F6C80, 0x1406F6CC0, 0x1406FB2D0
WAY, EMPTY_RECORD, SURFACE, MEAN_STEP, LIVE, LIVE_OF = 0x14074CF30, 0x14058F0F0, 0x1406E6D10, 0x141EB50B0, 0x140A489F0, 0x14124DAD0
WAY_ROWS, WAY_ROWS_END, GROUP_OF, TOUCH_PART, TOUCH_TIME = 0x1425EFF40, 0x1425F1050, 0x140820C80, 0x1406B0180, 0x1406B0720
LET_GO, KNOWN_KICK, KICK_ROWS = 0x1406EE3D0, 0x140724740, 0x14344E380
FLAGS = 3, 18, 36, 37
HEIGHTS = 0.15, 0.335, 0.56, 0.785, 1.01, 1.235, 1.46, 1.685, 1.91, 2.135, 2.36, 2.585   # of the parts of the body
SECTION = os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_player.raw')
DOWN = 1970, 1975, 1978, 1979, 1980, 1985, 1996, 2004, 2009, 2013, 390, 396, 3996
KEEPER = '<20i24f8f6f240f4f'   # next_save_situation of match_port.cpp
SCENES = 'calm', 'slant', 'run', 'penalty', 'cross'
MORE = '18i4f11f'              # next_save_surroundings of match_port.cpp
SEARCH, GOALS, PER_TEAM = 0x140769640, 0x1408C9DF0, 366160
TRIAL, NO_TRIAL = 0x140753FC0, 0x1406B3C50
HARD_TO_LEAVE = 2021, 2014, 2015, 2016, 2018, 2019, 2022, 2023, 2987, 1984, 1987, 2010, 1738, 2013
NEW_CHOICE = struct.pack('<28x2i56xi4xi12x3i16xi8xi28x', 3045, 18, 2, 4389, -1, -1, -1, 4389, 4389)
POINTS = 80
f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]


def clips(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put = bodies.put
    rows = [struct.unpack('<i4B4f', m.read(TABLE + 28 * i, 24)) for i in range(448)]
    groups = {g: [row for row in rows if row[1] == g] for g in range(1, 53)}
    place, wanted, nearest, off, ball = (m.synthetic(name, 64) for name in ('place', 'class', 'nearest', 'off', 'ball'))
    for at in (place, wanted, nearest, off, ball): m.define(at, bytes(64), 'made up', 'made up')
    last = m.call(LAST_TOUCH, m.pointer(bodies.shared + 224), 0).rax
    keeper = m.pointer(m.pointer(PLAYERS) + 2008)
    for _ in range(int(count)):
        group = r.randrange(1, 53)
        _, _, reach, height, depth, x, z, far_x, far_z = r.choice(groups[group])
        spread = r.choice((0.0, 0.1, 0.6))
        at = tuple(f32(v) for v in (r.uniform(x - spread, far_x + spread) * r.choice((1, 1, 1, -1)), HEIGHTS[height] + r.uniform(-0.25, 0.25), r.uniform(z - spread, far_z + spread)))
        step = lambda v, top: min(top, max(0, v + r.choice((0, 0, 0, 1, -1, 2, -3))))
        wants = step(reach, 5), step(height, 12), step(depth, 2)
        flags = sum(1 << f for f in FLAGS if r.random() < 0.3)
        until, penalty, ahead, body = r.randrange(0, 60), r.random() < 0.15, f32(r.uniform(-3, 9)), f32(r.uniform(0.95, 1.15))
        put(place, '3f', *at), put(wanted, '3h', *wants), put(nearest, 'i', 0), put(off, '3f', 0, 0, 0), put(ball, '3f', 1, 0, ahead)
        put(keeper + 15128, 'f', body), put(last + 28, 'i', 6 if penalty else 0)
        done = m.call(PICK, keeper, place, group, wanted, nearest, off, 0, flags, until, ball)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        clip = done.rax & 0xFFFFFFFF
        frames.append((struct.pack('<6i2I6f', group, *wants, until, penalty, flags & 0xFFFFFFFF, flags >> 32, *at, ahead, body, bodies.rate),
                       struct.pack('<2i', clip, struct.unpack('<i', m.read(nearest, 4))[0]) + struct.pack('<3i', *struct.unpack('<3h', m.read(wanted, 6))) + m.read(off, 12)))
        seen[clip] += 1
    print(len(seen), 'different movements,', seen[4389], 'times none')
    return compare(library, 'save_clip', [frames], '<6i2I6f', '<5i3f', store)


def step(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick = bodies.put, r.choice
    unit, out, order, choice = (m.synthetic(name, 512) for name in ('unit', 'step', 'order', 'choice'))
    for at in (unit, out, order, choice): m.define(at, bytes(512), 'made up', 'made up')
    m.replace(SKILL, lambda e: m.reg('rax', made['skill'])), m.mu.ctl_flush_tb()
    info, pitch = m.pointer(bodies.registry + 624), m.pointer(m.pointer(WORLD) + 0x2AA8)
    half_length = struct.unpack('<f', m.read(pitch, 4))[0]
    keeper = m.pointer(m.pointer(PLAYERS) + 2008)
    around = lambda at, off: f32((at + r.uniform(-1, 1) * pick(off)) % 360)
    now = [int(c) for c in (1845, 1894, 2233, 1366, 1978, 1370, 0, 0, 0)]
    for _ in range(int(count)):
        kind, facing = pick((56, 57, 58, 58, 58, 59, 60, 61)), f32(r.uniform(0, 360))
        way, new = around(facing, (0, 20, 90, 180)), around(facing, (5, 40, 100, 180))
        place = f32(r.uniform(-half_length - 0.5, -35)), 0.0, f32(r.uniform(-12, 12))
        going, fast = around(facing, (30, 180)), pick((0, 0, 3, 7, 10, 14, 20)) * r.random() / 3.6 / bodies.rate
        moves = f32(math.sin(math.radians(going)) * fast), 0.0, f32(math.cos(math.radians(going)) * fast)
        before = tuple(f32(a - b) for a, b in zip(place, moves))
        recent = tuple(f32(v * r.uniform(0.8, 1.1)) for v in moves)
        x, y, z = f32(r.uniform(-1, 1) * pick((0.4, 1.2, 2.5, 5))), f32(r.uniform(0.1, 2.6)), f32(r.uniform(-1.5, 1) * pick((0.5, 1.5, 3)))
        start = f32(r.uniform(-1, 1) * pick((0.4, 1.2, 2.5, 5))), y, f32(r.uniform(-1, 3))
        ball = tuple(f32(p + r.uniform(-1, 1) * pick((0.5, 3))) for p in place)
        head = tuple(f32(p + r.uniform(-0.3, 0.3)) for p in place)
        turn = f32((new - facing + 180) % 360 - 180)
        ahead, aside, body = f32(r.uniform(-8, 24)), f32(r.uniform(-1, 1) * pick((3, 9, 20))), f32(r.uniform(0.95, 1.15))
        wants = r.randrange(0, 6), r.randrange(0, 13), r.randrange(0, 3)
        flags = sum(1 << f for f in (3, 10, 15, 16, 17, 18, 18, 19, 28, 31, 33, 34) if r.random() < (0.12 if f in (17, 28, 33, 34) else 0.35))
        clip, made['skill'], until, close, other = pick(now), r.randrange(40, 100), r.randrange(0, 60), r.random() < 0.15, r.random() < 0.15
        available, manner, waits = pick((r.randrange(-3, 4), r.randrange(0, 50))), r.randrange(0, 6), r.random() < 0.02
        put(info + 4456, 'i', 9 if waits else 0)
        put(unit + 8, 'i', kind), put(out, '512x'), put(out + 72, 'i', 4389)
        put(keeper + 8, '6f', *place, *before), put(keeper + 32, '3f', facing, facing, way), put(keeper + 764, '3f', *recent)
        put(keeper + 1324, '3f', *head), put(keeper + 2784, 'H', clip), put(keeper + 15128, 'f', body)
        put(order + 68, '10f', *ball, *place, *moves, facing), put(order + 108, '2h2B', 0, until, close, other)
        put(choice, '3h', *wants), put(choice + 20, 'Q', flags), put(choice + 48, '9f', *start, x, y, z, x, y, z), put(choice + 132, '3f', new, 0, turn), put(choice + 180, '2f', ahead, aside)
        done = m.call(STEP, unit, out, keeper, order, choice, available, manner)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        got = m.read(out + 72, 32)
        found, wx, wy, wz, end, taken, least, whole, code, mirrored = struct.unpack('<i4f4hB', got[:29])
        frames.append((struct.pack('<10i2I', kind, waits, clip, made['skill'], until, close, other, *wants, flags & 0xFFFFFFFF, flags >> 32)
                       + struct.pack('<30f', *place, *moves, *ball, *head, *recent, *start, x, y, z, facing, way, ahead, aside, body, half_length, bodies.rate, turn, new) + struct.pack('<2i', available, manner),
                       struct.pack('<i4f5i', found, wx, wy, wz, end, taken, least, whole, code, mirrored)))
        seen[code if found != 4389 else 'none'] += 1
    print(len(seen), 'different steps,', seen['none'], 'times none')
    return compare(library, 'save_step', [frames], '<10i2I30f2i', '<i4f5i', store)


def pick_height(r: random.Random) -> int: return r.choice((0, 0, 1, 1, r.randrange(0, 13)))


class Keeper:
    """A goalkeeper in front of his goal, a ball that he is to meet, and up to three opponents, written over the match of a frame."""

    scenes = 0.3   # how often one of SCENES
    elsewhere = 0.3   # and how often the save begins somewhere else than where he is
    in_save, fresh = 0.1, 0.0   # how often he is in another save already, and in the first frames of his movement

    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        self.m, self.r, self.bodies = m, r, Bodies(m, r)
        shared, registry = self.bodies.shared, self.bodies.registry
        self.lists, self.ball, self.info = m.pointer(shared + 24), m.pointer(registry + 64), m.pointer(registry + 624)
        self.log = m.call(LAST_TOUCH, m.pointer(shared + 224), 0).rax
        self.half = struct.unpack('<f4xf', m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 12))   # half the length of the pitch, half the goal
        self.his = m.pointer(m.pointer(PLAYERS) + 2008)
        self.unit, self.order, self.choice, self.out = (m.synthetic(name, 512) for name in ('unit', 'order', 'choice', 'out'))
        for at in (self.unit, self.order, self.choice, self.out): m.define(at, bytes(512), 'made up', 'made up')
        self.squad = [m.pointer(registry + 40 * (161 + team)) for team in (0, 1)]
        self.able, self.listed, self.number, self.frame, self.stops, self.also = {}, False, 0, 0, False, ()
        m.replace(ABILITY, lambda e: m.reg('rax', self.able.get(m.reg('rdx') & 0xFF, 60))), m.replace(ON_LIST, lambda e: m.reg('rax', int(self.listed)))
        m.replace(SPECIAL_SKILL, lambda e: m.reg('rax', int(self.stops if m.reg('rdx') & 0xFF == 30 else 0))), m.replace(NUMBER, lambda e: m.reg('rax', self.number)), m.replace(PLAYED, lambda e: m.reg('rax', self.frame)), m.mu.ctl_flush_tb()
        self.methods = {kind: table for kind, table in ((61, 0x1425E7AB8), (56, 0x1425E7DC8), (58, 0x1425E8088), (60, 0x1425E8348), (57, 0x1425E8608), (59, 0x1425E8C98))}

    def table(self, at: int, p: int) -> int: return self.m.pointer(self.bodies.registry + at + 40 * p)

    def make(self) -> dict:
        r, put, pick, rate, his, order = self.r, self.bodies.put, self.r.choice, self.bodies.rate, self.his, self.order
        around = lambda at, off: f32((at + r.uniform(-1, 1) * pick(off)) % 360)
        way = lambda p, q: f32(math.degrees(math.atan2(q[0] - p[0], q[2] - p[2])) % 360)
        side, long, post = pick((1, -1)), *self.half
        goal, ahead = (-side * long, 0.0, 0.0), 90 if side > 0 else 270
        place = three(-side * (long + pick((0.3, -0.5, -r.uniform(0, 6), -r.uniform(0, 20)))), 0, r.uniform(-1, 1) * pick((2, 4, 16)))
        until, kind = pick((r.randrange(0, 60), r.randrange(4, 30))), pick((56, 57, 58, 58, 58, 59, 60, 61))
        facing = around(ahead, (10, 40, 90, 180))
        # He meets the ball there, seen from his front; before and after that it flies on.
        x, y, z = r.uniform(-1, 1) * pick((0.25, 0.6, 1.5, 4)), pick((0.11, r.uniform(0.11, 0.6), r.uniform(0.11, 2.7))), pick((r.uniform(0.2, 1.5), r.uniform(-1, 3)))
        # Situations that chance alone hardly makes: a slow ball with nobody near, one that comes at a slant, a fast run to the side, a penalty.
        scene = pick(SCENES) if r.random() < self.scenes else None
        if scene == 'calm': kind, until, x, y, z = 56, r.randrange(6, 40), r.uniform(-0.4, 0.4), r.uniform(0.11, 0.7), r.uniform(1.9, 3.2)
        elif scene == 'slant': kind, until, x, y, z = 56, r.randrange(4, 30), pick((1, -1)) * r.uniform(0.25, 0.75), 0.11, r.uniform(1.1, 1.7)
        elif scene == 'run': kind, until, x, z = pick((56, 58, 60)), r.randrange(8, 40), r.uniform(-2, 2), r.uniform(0.2, 1.2)
        elif scene == 'penalty': kind, until, x, y, z = 58, r.randrange(1, 30), r.uniform(-3, 3), pick((0.11, r.uniform(0.1, 2.4))), r.uniform(-0.2, 1)
        elif scene == 'cross': kind, until, x, y, z = 60, r.randrange(14, 50), r.uniform(-0.6, 0.6), r.uniform(1.8, 2.9), r.uniform(0.3, 2)
        seen_from = math.radians(facing)
        meets = three(place[0] + z * math.sin(seen_from) + x * math.cos(seen_from), y, place[2] + z * math.cos(seen_from) - x * math.sin(seen_from))
        flies, kmh = around(facing + 180, (20, 60, 180)), pick((0, r.uniform(0, 12), r.uniform(8, 45), r.uniform(30, 120), r.uniform(60, 130)))
        if scene == 'calm': kmh = r.uniform(1, 35)
        elif scene == 'cross': flies, kmh = around(facing + 180, (60, 100)), r.uniform(15, 80)
        elif scene == 'slant': flies = f32((facing + 180 + pick((1, -1)) * r.uniform(20, 70)) % 360)
        points = path(r, (0.0, y, 0.0), flies, kmh, y, rate)[:POINTS]
        if scene == 'cross':   # flies through that point
            falls = r.uniform(-0.02, 0.1)
            points = [three(p[0], max(0.11, y - falls * (n - until) - 9.81 / 2 * ((n - until) / rate) ** 2), p[2]) for n, p in enumerate(points)]
        while len(points) < 250: points.append(points[-1])
        shift = [meets[i] - points[until][i] for i in (0, 2)]
        points = [three(p[0] + shift[0], p[1], p[2] + shift[1]) for p in points]
        velocity = three(*((b - a) * rate for a, b in zip(points[0], points[1])))
        for n, p in enumerate(points): put(self.ball + 136 + 40 * n, '3f', *p)
        self.bounce = next((n for n in range(1, 250) if points[n][1] < 0.12 < points[n - 1][1]), 250)
        put(self.ball + 64, 'i', self.bounce)
        put(self.ball + 10568, '3f', *velocity)
        goes, fast = around(facing, (30, 180)), pick((0, 0, 3, 7, 10, 14, 20, 28)) * r.random() / 3.6 / rate
        if scene == 'run': goes, fast = f32((facing + pick((1, -1)) * r.uniform(40, 110)) % 360), r.uniform(12, 28) / 3.6 / rate
        moves = three(math.sin(math.radians(goes)) * fast, 0, math.cos(math.radians(goes)) * fast)
        before = three(*(a - b for a, b in zip(place, moves)))
        moves = three(*(a - b for a, b in zip(place, before)))
        heads = around(facing, (20, 60, 180))
        head = three(place[0] + r.uniform(-0.6, 0.6), pick((r.uniform(0.3, 1.1), r.uniform(1.3, 1.9))), place[2] + r.uniform(-0.6, 0.6))
        body, near_ground = f32(r.uniform(0.95, 1.15)), r.random() < 0.7
        clip, frame = pick((*DOWN, *self.also, 1845, 1894, 2233, 2013, 1931) if r.random() < 0.4 else (1845, 1894, 2233, 1366, 12)), r.randrange(0, 60)
        index = until + 1 if until + 1 < 250 else 0
        def seen(p, spread): return three(*(v + r.uniform(-spread, spread) for v in ((p[0] - place[0]) * math.cos(seen_from) - (p[2] - place[2]) * math.sin(seen_from), p[1], (p[0] - place[0]) * math.sin(seen_from) + (p[2] - place[2]) * math.cos(seen_from))))
        entry = pick((0, 0, 0, 1, 2, 8, 9)), *seen(points[index], 0.01), r.randrange(0, 13), r.random() < 0.4
        self.log_at = self.m.pointer(his + 15144)
        put(self.log_at + 4, '3f', *seen(points[0], 0.0)), put(self.log_at + 24 * index, 'i3fiB', *entry)
        close, other, penalty, low = r.random() < 0.12, r.random() < 0.12, r.random() < 0.15 or scene == 'penalty', r.random() < 0.3
        put(self.unit, 'Q', self.methods[kind]), put(self.unit + 8, 'i', kind)
        put(his + 8, '6f', *place, *before), put(his + 32, '3f', facing, facing, heads), put(his + 1456, '3f', *head), put(his + 1324, '3f', *head), put(his + 2784, 'H', clip), put(his + 15128, 'f', body)
        put(his + 2761, 'B', 2), put(his + 2768, 'B', self.m.read(his + 2768, 1)[0] & ~4 | near_ground << 2)
        if self.fresh and r.random() < self.fresh: frame = r.randrange(0, 9)
        self.frame, self.able[37], self.listed, self.number = frame, pick((60, 84, 85, 95)), r.random() < 0.1, 33185 if r.random() < 0.03 else 7
        begins, begins_facing = place, facing   # where the save would begin: one planned for later begins further on, and facing another way
        if r.random() < self.elsewhere: begins = three(*(v + r.uniform(-1, 1) * w for v, w in zip(place, (pick((0.3, 1.5)), 0, pick((0.3, 1.5))))))
        if r.random() < self.elsewhere: begins_facing = around(facing, (10, 40, 180))
        put(order, '512x'), put(order + 68, '10f', *meets, *begins, *moves, begins_facing), put(order + 108, '2h', 0, until), put(order + 112, '2B', close, other), put(order + 115, 'B', penalty), put(order + 120, 'B', low)
        flight = way(points[1], points[2]) if r.random() < 0.9 else around(0, (180,))
        put(his + 15152, 'f', flight)
        own = moves[0] * math.cos(seen_from) - moves[2] * math.sin(seen_from), moves[0] * math.sin(seen_from) + moves[2] * math.cos(seen_from)
        put(his + 15156, '3f', f32(own[0]), 0, f32(own[1]))
        beside = lambda p, by: three(p[0] + by[0], p[1], p[2] + by[1])   # where they were when it was measured
        from_ball, from_goal, other_goal = way(beside(points[0], BALL_THEN), beside(place, PLAYERS_THEN)), way(goal, beside(place, PLAYERS_THEN)), around(0, (180,))
        put(self.lists + 149460, 'f', from_ball), put(self.lists + (141948 if side > 0 else 142436), 'f', from_goal), put(self.lists + (142436 if side > 0 else 141948), 'f', other_goal)
        for team, s in zip(self.squad, (side, -side)): put(team + 596, 'b', s)
        saving = r.random() < self.in_save
        put(self.table(6600, 0) + 1, 'B', pick((56, 58, 61, 69)) if saving else pick((2, 3, 1)))
        # opponents, the nearest first
        others = sorted(([f32((q[0] - place[0]) ** 2 + (q[2] - place[2]) ** 2), p, q] for p, q in zip(r.sample(range(12, 22), 3), [three(meets[0] + r.uniform(-1, 1) * w, 0, meets[2] + r.uniform(-1, 1) * w) for w in ((40, 40, 40) if scene == 'calm' else (pick((5, 9)), 14, 14) if scene == 'cross' else (pick((1, 3)), 8, 8))])), key=lambda o: o[0])
        rival = first = None   # who stands on his feet before him; the nearest who is just kicking (actions 8 to 10)
        for n in range(11): put(self.lists + 142924 + 88 + 8 * n, 'if', 255, 0)
        for n, (far, p, q) in enumerate(others):
            runs, does = three(r.uniform(-0.12, 0.12), 0, r.uniform(-0.12, 0.12)), pick((2, 2, 2, 2, 9, 9, 10, 16))
            put(self.lists + 142924 + 88 + 8 * n, 'if', p, far), put(self.lists + 141524 + 5800 + 4 * p, 'f', way(place, q)), put(self.table(6600, p) + 1, 'B', does)
            put(self.table(40 * 0xBF, p) + 1372, '3f', *q), put(self.table(40 * 0xBF, p) + 1396, '3f', *runs)
            if first is None and does in (9, 10): first = q
            if rival is None and does != 16 and abs((way(place, q) - facing + 180) % 360 - 180) <= 45: rival = (*q, *runs)
        now, since, touch, restart, by_himself = r.randrange(1, 4000), pick((r.randrange(0, 12), r.randrange(0, 90))), pick((1, 5, 10)), pick((0, 0, 0, 6)), r.random() < 0.1
        put(self.info + 4504, 'i', now), put(self.info + 4456, 'i', 0)
        put(self.log, '4i', touch, 0 if by_himself else 1, 0 if by_himself else others[0][1] - 11, 0), put(self.log + 16, 'i', now - since), put(self.log + 28, '2i', restart, touch)
        touched_at = tuple(int(16 * (v + r.uniform(-1, 1) * w)) / 16 for v, w in zip(place, (pick((4, 25)), 0, pick((4, 25)))))
        put(self.log + 80, '3h', *(int(16 * v) for v in touched_at))
        s = dict(begins=begins, scene=scene, first=first, other_goal=other_goal, kind=kind, until=until, clip=clip, frame=frame, close=close, other=other, penalty=penalty, low=low, near_ground=near_ground, saving=saving, facing=facing, place=place, entry=entry, flight=flight, kmh=kmh, body=body,
                 moves=moves, side=side, from_goal=from_goal, touched_at=touched_at, others=[p for _, p, _ in others], near=others[0][0])
        s['given'] = struct.pack(KEEPER, kind, until, close, other, penalty, low, clip, frame, near_ground, saving, self.able[37], self.listed | (self.number == 33185) << 1, entry[0], entry[4], entry[5], now, since, touch, restart, by_himself,
                                 *meets, *place, *moves, facing, heads, head[1], body, flight, from_ball, from_goal, goal[0], long, post, self.bodies.rate, head[0], *entry[1:4],
                                 float(rival is not None), head[2], *(rival or (0.0,) * 6), *velocity, *touched_at, *(v for p in points[:POINTS] for v in p), *begins, begins_facing)
        return s

    def surround(self, s: dict) -> bytes:
        """What only the whole search asks for: times and distances, the owner, his abilities, the touch before the last one."""
        r, m, put, pick, his, lists, order, place = self.r, self.m, self.bodies.put, self.r.choice, self.his, self.lists, self.order, s['place']
        now, free, more, plain = pick((0, 0, 0, 7)), r.random() < 0.15, r.random() < 0.3, r.random() < 0.06
        put(order + 108, 'h', now), put(order + 116, 'B', free), put(order + 118, '2B', more, plain)
        able = {34: pick((r.randrange(40, 100), 40, 90, 99)), 35: pick((60, 79, 80, 95)), 36: pick((40, r.randrange(40, 100), 99)), 37: self.able[37], 44: pick((60, 84, 85, 95))}
        self.able = able
        waits, mirrored = r.random() < 0.02, r.random() < 0.5
        self.stops = r.random() < 0.3
        put(self.info + 4456, 'i', 9 if waits else 0), put(his + 9330, 'B', mirrored)
        seconds = f32(r.uniform(0, 1.5))
        put(his + 1056, 'i', 1), put(his + 852, 'i', s['clip']), put(his + 860, 'f', seconds)
        recent = tuple(f32(v * r.uniform(0.8, 1.1)) for v in s['moves'])
        put(his + 764, '3f', *recent)
        # who has the ball, how far everybody is from it, and when he can have it
        rank, first = r.randrange(0, 11), pick(s['others'])
        square, their = f32(pick((r.uniform(0, 4), r.uniform(0, 900)))), f32(pick((r.uniform(0, 4), r.uniform(0, 900))))
        put(lists + 149438, 'B', rank), put(lists + 149264 + 8 * rank, 'f', square), put(lists + 149438 + first, 'B', 3), put(lists + 149264 + 8 * 14, 'f', their)
        own_time, their_time = (f32(max(0, s['until'] + r.uniform(-30, 70))) for _ in 'ab')
        if s['scene'] == 'calm': own_time, their_time = (f32(s['until'] + r.uniform(30, 90)) for _ in 'ab')
        put(lists + 149568, 'if', r.randrange(0, 11), own_time), put(lists + 149568 + 88, 'if', first, their_time)
        near = f32(s['near'] if r.random() < 0.5 else r.uniform(0, 5))
        for n, p in enumerate(s['others']): put(lists + 142924 + 178 + p, 'B', n)
        put(lists + 142924 + 88 + 4, 'f', near)
        owner = pick((255, 255, 0, 7, s['others'][0], s['others'][1]))
        put(lists + 155676, 'i', owner)
        far, faces = f32(r.uniform(0, 500)), f32(r.uniform(0, 360))
        if owner == 7: put(lists + 142924 + 178 + 7, 'B', 6), put(lists + 142924 + 8 * 6 + 4, 'f', far)
        elif owner == 0: put(lists + 142924 + 178, 'B', 9), put(lists + 142924 + 8 * 9 + 4, 'f', 0), put(self.table(40 * 0xBF, 0) + 1364, 'f', faces)
        elif owner != 255: far = near if owner == s['others'][0] else struct.unpack('<f', m.read(lists + 142924 + 88 + 8 + 4, 4))[0]
        if owner == 0: far = 0.0
        if owner != 255: put(self.table(40 * 0xBF, owner) + 1364, 'f', faces)
        attacker, other_goal = s['first'] if owner == 255 else struct.unpack('<3f', m.read(self.table(40 * 0xBF, owner) + 1372, 12)), s['other_goal']
        to_goal = f32(r.uniform(0, 360) if r.random() < 0.5 else (s['from_goal'] + 180 + r.uniform(-50, 50)) % 360)
        put(lists + 141536, 'f', to_goal if s['side'] > 0 else 11.0), put(lists + 141544, 'f', to_goal if s['side'] < 0 else 11.0)
        self.goals = [r.randrange(0, 3), r.randrange(0, 3)]
        log = m.call(LAST_TOUCH, m.pointer(self.bodies.shared + 224), 1).rax
        before = tuple(int(16 * (v + r.uniform(-1, 1) * w)) / 16 for v, w in zip(s['touched_at'], (pick((4, 25)), 0, pick((4, 25)))))
        put(log + 80, '3h', *(int(16 * v) for v in before))
        post = struct.unpack('<f', m.read(m.pointer(m.pointer(WORLD) + 0x2AA8) + 64, 4))[0]
        root = lambda v: f32(math.sqrt(v))
        return struct.pack('<' + MORE, now, free, more, plain, able[35], able[36], able[44], able[34], waits, mirrored, self.goals[0] > self.goals[1], int(their_time), int(own_time), owner != 255, 1, self.stops, attacker is not None, self.bounce, other_goal, *(attacker or (0.0,) * 3),
                           root(square), root(their), root(near), root(far), faces, to_goal, post, seconds, *recent) + struct.pack('<3f', *before)


def search(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    return whole(library, exe, image, crt, count, seed, store)


AFTER_TURNS = 0x14075419A                     # behind the call of 0x1407550E0


def trial(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Keeper(m, r), [], collections.Counter()
    k.also, k.in_save, k.fresh, put, pick = HARD_TO_LEAVE, 0.4, 0.5, k.bodies.put, r.choice
    records = m.call(0x140A3E8A0, m.pointer(k.bodies.shared + 224)).rax
    m.replace(GOALS, lambda e: m.reg('rax', k.goals[(m.reg('rcx') - records) // PER_TEAM])), m.mu.ctl_flush_tb()
    turns = []                                     # the answers of 0x1407550E0
    m.mu.hook_add(UC_HOOK_CODE, lambda mu, *_: turns.append(m.reg('rax') & 0xFF), None, AFTER_TURNS, AFTER_TURNS)
    ability_35 = m.call(LIVE_OF, m.call(LIVE, k.bodies.registry, 0).rax).rax + 35   # one rule reads it from the record itself
    for _ in range(int(count)):
        s = k.make()
        more = k.surround(s)
        put(ability_35, 'B', k.able.get(35, 60))
        pelvis, touch, mark, dead = f32(r.uniform(0.2, 1.0)), pick((0, 0, 0, 1)), pick((0, 0, 0, 0, 0x20, 0x40)), r.random() < 0.05
        put(k.order + 110, 'h', s['until'] + 1), put(k.his + 1336 + 12 * 7, '3f', 0, pelvis, 0), put(k.his + 9312, 'I', mark), put(k.his + 9305, 'B', 2), put(k.his + 9329, 'B', touch)
        step, out, reach = pick((1, 2, 2, 2, 3)), int(r.random() < 0.1), pick((0, 1, 2, 3, 4, 5))
        now = tuple(f32(v + r.uniform(-2, 2)) for v in s['place'])
        put(k.his + 9308, 'i', step), put(k.his + 14280, 'i', reach), put(k.his + 14210, 'B', out << 6), put(k.his + 14216, '3f', *now)
        present = pick((56, 58, 61, 69)) if s['saving'] else 2
        put(k.his + 2761, 'B', present), put(k.info + 4520, 'i', dead)
        done = m.call(NO_TRIAL, k.out)
        done = m.call(TRIAL, k.unit, k.his, k.ball, k.order, k.out)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        got = m.read(k.out, 104)
        i = lambda at, kind='i': struct.unpack_from('<' + kind, got, at)[0]
        seen[i(0) if not done.rax & 0xFF else 'can'] += 1
        if turns.pop() if turns else 0: seen[f'goes elsewhere out of {present}'] += 1
        frames.append((s['given'] + more + struct.pack('<f3i', pelvis, touch, mark != 0, dead) + struct.pack('<3i3f', step, out, reach, *now),
                       struct.pack('<13i', done.rax & 0xFF, i(0), i(4), i(32), i(24, 'h'), i(26, 'h'), i(28, 'h'), i(60), i(64), i(16), got[56], i(48), got[84]) + got[36:48] + got[68:80] + got[20:24] + got[52:56]))
    print(*(f'{n}: {seen[n]}' for n in sorted(seen, key=str)))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'save_trial', [frames], KEEPER + MORE + '3f' + 'f3i3i3f', '<13i8f', store, sections)


def start(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """Of the cases with a movement: how it begins, 0x1407601D0 and 0x140759DC0."""
    return whole(library, exe, image, crt, count, seed, store, begins=True)


def whole(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None, begins: bool = False) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, reaches = Keeper(m, r), [], collections.Counter(), collections.Counter()
    records = m.call(0x140A3E8A0, m.pointer(k.bodies.shared + 224)).rax
    m.replace(GOALS, lambda e: m.reg('rax', k.goals[(m.reg('rcx') - records) // PER_TEAM])), m.mu.ctl_flush_tb()
    way = k.out + 256                              # the record of the movement, and after it the one of its beginning
    for _ in range(int(count)):
        s = k.make()
        more = k.surround(s)
        runs_out, commits = r.random() < 0.2, r.random() < 0.5
        k.bodies.put(k.choice, '512x'), m.write(k.choice, NEW_CHOICE)
        done = m.call(SEARCH, k.unit, k.choice, k.his, k.order, runs_out, 0, commits)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        got = m.read(k.choice, 188)
        i = lambda at, kind='i': struct.unpack_from('<' + kind, got, at)[0]
        seen[i(144)] += 1
        if begins:
            if i(144) == 4389: continue
            k.bodies.put(k.out, '512x')
            for wanted in ((NO_MOVEMENT, k.out), (MOVEMENT, k.unit, k.out, k.his, k.order, k.choice, 1), (BEGINS, k.unit, way, k.his, k.choice, k.out, k.order)):
                done = m.call(*wanted)
                if not done.ok: sys.exit('the original stopped: ' + done.stop)
            move, begin = m.read(k.out, 152), m.read(way, 80)
            of = lambda at, kind: struct.unpack_from('<' + kind, begin, at)[0]
            result = struct.pack('<7i', begin[64], of(0, 'H'), of(6, 'H'), of(2, 'H'), of(4, 'H'), begin[65], of(56, 'i')) + move[116:120] + begin[20:28] + begin[8:20] + begin[44:56] + begin[68:80] + begin[32:44]
            reaches[of(56, 'i') if not begin[65] else 'reached'] += 1
        else:
            result = struct.pack('<3i', *struct.unpack_from('<3h', got)) + got[8:12] + got[20:28] + got[84:96] + struct.pack('<i', i(96, 'h')) + got[100:104] + got[116:128] + struct.pack('<i', got[136]) + got[144:152] + struct.pack('<i', got[152]) + got[156:164]
            result += got[12:20] + got[36:84] + got[104:116] + got[128:136] + got[140:144] + got[164:188]
        frames.append((s['given'] + more + struct.pack('<2i', runs_out, commits), result))
    print(len(seen) - 1, 'different movements,', seen[4389], 'times none', *(f'{n}: {reaches[n]}' for n in sorted(reaches, key=str)))
    section = [open(SECTION, 'rb').read()[77664:77792]]
    return compare(library, 'save_start' if begins else 'save_search', [frames], KEEPER + MORE + '3f2i', '<7i15f' if begins else '<20i26f', store, section)


def flags(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, bits = Keeper(m, r), [], collections.Counter(), collections.Counter()
    put, u = k.bodies.put, lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
    for _ in range(int(count)):
        s = k.make()
        wanted = r.randrange(0, 6), pick_height(r), r.randrange(0, 3)
        off, kmh, aside, out = f32(abs((s['flight'] - s['facing'] + 180) % 360 - 180)), f32(s['kmh']), f32(r.uniform(-1, 1) * r.choice((3, 9, 20))), r.random() < 0.15
        place, at_ball = s['entry'][1:4], r.random() < 0.1
        put(k.choice, '512x'), put(k.choice, '3h', *wanted), put(k.out + 64, '3f', *place)
        done = m.call(FLAGS_OF, k.unit, k.out, k.his, k.choice, k.order, u(off), u(kmh), out, k.out + 64, u(aside))
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        found = m.read(k.out, 8)
        put(k.choice + 20, '8s', found), put(k.choice + 48, '3f', *place)
        done = m.call(TURN_OF, k.unit, k.his, k.order, k.choice, k.out + 32, at_ball)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        frames.append((s['given'] + struct.pack('<3i6fi', *wanted, off, kmh, aside, *place, out | at_ball << 1), found + m.read(k.out + 32, 4) + struct.pack('<I', done.xmm0 & 0xFFFFFFFF)))
        value = struct.unpack('<Q', found)[0]
        for b in range(40): bits[b] += value >> b & 1
        seen[value] += 1
    print(len(seen), 'different sets of flags; how often each:', dict((b, n) for b, n in sorted(bits.items()) if n))
    return compare(library, 'save_flags', [frames], KEEPER + '3i6fi', '<2I2f', store, [open(SECTION, 'rb').read()[77664:77792]])   # gk.o


def rules(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Keeper(m, r), [], collections.Counter()
    put, u = k.bodies.put, lambda v: struct.unpack('<I', struct.pack('<f', v))[0]

    def ask(function: int, *arguments: int, one: float = 0.0, two: float = 0.0, three_: float = 0.0) -> int:
        for register, v in ((UC_X86_REG_XMM1, one), (UC_X86_REG_XMM2, two), (UC_X86_REG_XMM3, three_)): m.mu.reg_write(register, u(v))
        done = m.call(function, k.unit, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return done.rax

    for _ in range(int(count)):
        s = k.make()
        pick, kind, body = r.choice, s['kind'], s['body']
        method = lambda at: m.pointer(k.methods[kind] + at)
        wanted = pick((0, 0, r.randrange(0, 6))), pick_height(r), r.randrange(0, 3)
        flags = sum(1 << f for f in (3, 8, 12, 15, 17, 18, 19, 22, 25, 28, 29, 33) if r.random() < (0.3 if f in (3, 25, 33) else 0.12))
        manner, clip, free, now, k.able[36] = pick((0, 1, 5, 5, 3)), pick((4389, 1630, 1603, 1938, 1500)), r.random() < 0.3, pick((0, 0, 0, 7)), pick((40, r.randrange(40, 100), 99))
        side = lambda: three(r.uniform(-1, 1) * pick((0.005, 0.5, 1.5, 4)), pick((r.uniform(0, 0.6), r.uniform(0, 3.4))), r.uniform(-1.2, 1) * pick((0.5, 2.5)))
        start, turned, ball = side(), side(), side()
        target = three(s['place'][0] + r.uniform(-3, 3), 0, s['place'][2] + r.uniform(-3, 3))
        flight, turn, kmh = f32(r.uniform(-180, 180)), f32(r.uniform(-1, 1) * pick((0, 40, 180))), f32(pick((r.uniform(0, 30), r.uniform(0, 130))))
        put(k.order + 108, 'h', now), put(k.order + 116, 'B', free)
        put(k.choice, '512x'), put(k.choice, '3h', *wanted), put(k.choice + 16, 'f', flight), put(k.choice + 20, 'Q', flags), put(k.choice + 36, '3f', *target)
        put(k.choice + 48, '6f', *start, *turned), put(k.choice + 84, 'i', manner), put(k.choice + 140, 'fi', turn, clip), put(k.out + 32, '3f', *ball), put(k.out + 48, 'Q', flags)
        at_class, at_ball, at_flags = k.out, k.out + 32, k.out + 48
        found = [ask(HEIGHT_OF, k.his, two=ball[1]) & 0xFFFF, ask(REACH_OF, 0, 0, flags >> 19 & 1, flags >> 3 & 1, one=abs(ball[0]), two=body) & 0xFFFF,
                 ask(method(288), 0, wanted[1], 0, u(body), at_flags, one=ball[2], three_=kmh) & 0xFFFF, ask(method(232), k.his, k.order, k.choice, 0, at_ball) & 0xFF,
                 ask(method(344), k.his, k.bodies.shared, kind, k.choice, u(kmh), now, at_flags, s['until']) & 0xFFFFFFFF]
        put(at_class, '3h', *wanted)
        ask(SETTLE, at_class, k.his, k.order, at_flags, at_ball)
        frames.append((s['given'] + struct.pack('<5i2I2i15f', *wanted, manner, clip, flags & 0xFFFFFFFF, flags >> 32, free | now << 1, k.able[36], flight, turn, *target, *start, *turned, *ball, kmh),
                       struct.pack('<8i', *found, *struct.unpack('<3h', m.read(at_class, 6))) + m.read(at_flags, 8)))
        seen[kind, found[4]] += 1
    print('manners by kind:', dict(sorted(seen.items())))
    return compare(library, 'save_rules', [frames], KEEPER + '5i2I2i15f', '<8i2I', store, [open(SECTION, 'rb').read()[77664:77792]])


def hands(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, lead = Keeper(m, r), [], collections.Counter(), {}
    put, his = k.bodies.put, k.his
    xmm = lambda register: struct.unpack('<f', struct.pack('<I', m.mu.reg_read(register) & 0xFFFFFFFF))[0]
    kind_of = lambda: m.reg('rdx') & 0xFF
    # What he asks of his arms is kept instead of done; the lowering of his body stays out.
    m.replace(LEAD, lambda e: lead.update({('on', m.reg('r8') & 0xFF): m.reg('rdx') & 0xFF, 'fade': xmm(UC_X86_REG_XMM3)}) or m.reg('rax', 0))
    m.replace(LEADS, lambda e: m.reg('rax', 1))
    m.replace(LEAD_TO, lambda e: lead.update({('to', kind_of()): m.read(m.reg('r8'), 12)}) or m.reg('rax', 0))
    m.replace(LEAD_WEIGHT, lambda e: lead.update({('weight', kind_of()): xmm(UC_X86_REG_XMM2)}) or m.reg('rax', 0))
    for at in NO_LOWERING: m.replace(at, lambda e: m.reg('rax', 0))
    m.mu.ctl_flush_tb()
    rows = [struct.unpack('<h', m.read(TABLE + 28 * n, 2))[0] for n in range(m.call(0x140845BD0).rax & 0xFFFF)]
    info = m.call(INFO).rax

    def ask(function: int, *arguments: int) -> int:
        done = m.call(function, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return done.rax

    for _ in range(int(count)):
        s = k.make()
        pick, flip = r.choice, lambda p: r.random() < p
        near = lambda p, w: three(*(v + r.uniform(-w, w) for v in p))
        meets, place, now = struct.unpack('<3f', m.read(k.order + 68, 12)), s['place'], struct.unpack('<i', m.read(k.info + 4504, 4))[0]
        clip, mirrored, step, arms = pick(rows), flip(0.5), pick((2, 2, 3, 4)), pick((0, 0, 1, 2, 3))
        wanted = r.randrange(0, 6), pick_height(r), r.randrange(0, 4)
        planned, manner = r.randrange(5, 60), pick((0, 1, 3, 5))
        since, until = planned - r.randrange(-3, 14), planned + r.randrange(-6, 7)
        begun, inside, held = flip(0.7), flip(0.2), flip(0.1)
        share = change = most = 0.0
        if begun: most = pick((0.0, 0.5, 0.7, 0.8, 1.0)); share, change = pick((0.0, r.uniform(0, 1), r.uniform(0, 1))), r.uniform(0.05, 0.3) if most else pick((-0.15, -0.2, -0.3, -0.51))   # it goes back only once `most` is 0
        share, change, most, misjudged, seconds = map(f32, (share, change, most, pick((0, r.uniform(-0.1, 0.1))), r.uniform(0, 1.2)))
        then = near(meets, pick((0.05, 0.4)))
        left, right = near(then, pick((0.02, 0.4))), near(then, pick((0.02, 0.4)))
        if flip(0.4): right = near(left, 0.12)
        chest = near((place[0], 1.0, place[2]), 0.4) if flip(0.5) else near(left, 0.4)
        own, fresh, anew = flip(0.5), flip(0.25), flip(0.2)
        put(k.log, '4i', pick((8, 10, 1)), 0, 0 if own else 5, 0), put(k.log + 16, 'i', now if fresh else now - r.randrange(1, 50))
        put(his + 14208, '512x'), put(his + 14208, 'I', 8 * s['penalty']), put(his + 14216, '3f', *meets), put(his + 14232, 'f', misjudged), put(his + 14375, 'B', anew), put(his + 14272, 'i', now - since)
        put(his + 14280, 'i', wanted[0]), put(his + 14284, 'i', wanted[2]), put(his + 14360, 'i', 0), put(his + 14364, 'i', until), put(his + 14512, 'i', manner)
        put(his + 14416, '4B', arms, 0, inside, held), put(his + 14424, 'B', begun), put(his + 14428, '3f', share, change, most)
        put(his + 14864, 'i', planned), put(his + 14908, '3f', *then), put(his + 14136, 'i', 0)
        put(his + 2784, 'H', clip), put(his + 2761, 'B', s['kind']), put(his + 9308, 'i', step), put(his + 9329, '2B', 0, mirrored), put(his + 9336, '2B', 0, mirrored)
        put(his + 1056, 'i', 1), put(his + 852, 'i', clip), put(his + 860, 'f', seconds)
        for joint, at in ((14, left), (18, right), (8, chest)):
            q = [r.gauss(0, 1) for _ in range(4)]
            size = math.sqrt(sum(v * v for v in q))
            put(his + 1336 + 12 * joint, '3f', *at), put(his + 1792 + 16 * joint, '4f', *(v / size for v in q))
        # Of the hand at the ball: how the movement holds it, and where its palm is.
        ask(HOLD_OF, info, k.out, clip, 0)
        hold = [v * 0.01 * s['body'] for v in struct.unpack('<3f', m.read(k.out, 12))]
        holds, palm = {}, {}
        for joint, at in ((14, left), (18, right)):
            ask(TURN_OF_JOINT, his, k.out + 64, joint, 0), put(k.out + 96, '3f', hold[0], hold[1], -hold[2] if mirrored else hold[2])
            holds[joint] = m.read(ask(TURNED, k.out + 64, k.out + 128, k.out + 96), 12)
            ask(PALM, his, k.out + 160, 9, joint == 14)
            palm[joint] = f32(struct.unpack('<f', m.read(k.out + 164, 4))[0] - at[1])
        lead.clear()
        ask(HANDS_BEGIN, his), ask(HANDS, k.unit, his)
        after, on = m.read(his + 14416, 24), lead['on', 3]
        frames.append((s['given'] + struct.pack('<16i21f', clip, mirrored, *wanted, manner, step, since, until, planned, own and fresh, arms, anew, begun, inside, held, share, change, most, misjudged, seconds,
                                                *then, *left, *right, *chest, palm[14], palm[18], 0, 0) + holds[14] + holds[18],
                       struct.pack('<4if', on, after[8], after[2], after[3], lead['fade']) + after[12:24]
                       + (lead['to', 3] + lead['to', 2] + struct.pack('<2f', *(min(max(lead['weight', n], 0.0), 1.0) for n in (3, 2))) if on else bytes(32))))
        seen['led' if on else 'not led', 'begins' if after[8] and not begun else '', 'as in the clip' if after[2] and not inside else '', 'chest' if after[3] and not held else ''] += 1
    print(dict(seen))
    return compare(library, 'save_hands', [frames], KEEPER + '16i27f', '<4i12f', store, near=2e-5)


def crouch(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """How far his hips go down against the movement: the rule that starts it and one frame of it (0x140759C90, the first part of 0x14074E290), with the layer of the wide stance in any state."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Keeper(m, r), [], collections.Counter()
    put, his = k.bodies.put, k.his
    get = lambda at, form: struct.unpack('<' + form, m.read(at, struct.calcsize('<' + form)))
    for at in (LEAD, LEAD_TO, LEAD_WEIGHT): m.replace(at, lambda e: m.reg('rax', 0))
    m.replace(LEADS, lambda e: m.reg('rax', 1))
    m.mu.ctl_flush_tb()
    layer = m.pointer(m.pointer(m.pointer(his + 2568) + 280) + 176)
    for _ in range(int(count)):
        pick, flip = r.choice, lambda p: r.random() < p
        k.make()
        now = get(k.info + 4504, 'i')[0]
        starts, state, by, clip = flip(0.4), pick((0, 0, 1, 2, 3)), pick((1, 4, 4)), pick((1375, 1390, 1546, 1705))
        wanted, touch, whole, since = (r.randrange(0, 6), pick_height(r), r.randrange(0, 4)), r.randrange(0, 60), r.randrange(0, 90), r.randrange(0, 20)
        change = f32(pick((0.0, r.uniform(0.02, 0.5), -r.uniform(0.02, 0.5))))
        share = f32(pick((0.0, r.uniform(0, 1), r.uniform(0, 1))) if change else 0.0)
        to, height, hips = f32(pick((0.0, -0.1, -0.15))), f32(-r.uniform(0, 0.15)), f32(-r.uniform(0, 0.15))
        put(his + 14208, '512x'), put(his + 14272, 'i', now - since), put(his + 14280, '3i', wanted[0], wanted[2], wanted[1])
        put(his + 14448, '8f', share, change, 0.0, height, 0.0, 0.0, to, 0.0), put(his + 14864, '4H', touch, 0, 0, whole)
        put(his + 2784, 'H', clip), put(his + 2761, 'B', 57), put(his + 9308, 'i', 2), put(his + 1056, 'i', 1), put(his + 852, 'i', clip), put(his + 860, 'f', 0.2)
        put(his + 14136, 'i', by if state else 0), put(layer + 148, 'i', state), put(layer + 336, '3f', 0.0, hips if state else 0.0, 0.0), put(layer + 240, '3f', 0.0, 0.0, 0.0), put(layer + 256, '3f', 0.0, 0.0, 0.0)
        for call in ((0x140759C90, k.unit, his, his + 14864),) * starts + ((HANDS, k.unit, his),):
            done = m.call(*call)
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
        after = get(his + 14448, '8f')
        shown = get(layer + 148, 'i')[0]
        frames.append((struct.pack('<9i5f', starts, *wanted, clip, touch, whole, since, state, share, change, to, height, hips if state else 0.0) + struct.pack('<i', state != 0 and by == 4),
                       struct.pack('<2i5f', shown, shown != 0 and get(his + 14136, 'i')[0] == 4, after[0], after[1], after[6], after[3], get(layer + 340, 'f')[0])))
        seen['starts' if starts else '', state, shown] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'save_crouch', [frames], '<9i5fi', '<2i5f', store)


def kick(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, surface, own_step = Keeper(m, r), [], collections.Counter(), [], []
    put, his, rate = k.bodies.put, k.his, k.bodies.rate
    record, live = m.synthetic('record', 512), k.table(40 * 0xBF, 0)
    m.define(record, bytes(512), 'made up', 'made up')
    # How the hand lies and moves, and his mean step, are made up.
    m.replace(SURFACE, lambda e: (m.write(m.reg('rdx'), struct.pack('<3f', *surface[:3])), m.write(m.reg('r8'), struct.pack('<3f', *surface[3:])), m.reg('rax', 0)) and None)
    m.replace(MEAN_STEP, lambda e: (m.write(m.reg('rdx'), struct.pack('<3f', *own_step)), m.reg('rax', m.reg('rdx'))) and None)
    m.mu.ctl_flush_tb()
    rows = [struct.unpack('<i', m.read(at, 4))[0] for at in range(WAY_ROWS, WAY_ROWS_END, 16)]
    hard = [struct.unpack('<i', m.read(at, 4))[0] for at in range(WAY_ROWS_END, 0x1425F10F0, 16)]
    over, low = [1501, 1569, 1570, 1571, 1572, 1602, 1607, 1614, 1616, 1650, 1668, 1449, 1451, 1455, 1459, 1473, 1645, 2025, 2030, 2034, 2036], [1604, 1605, 1606, 1621, 1625, 1657, 1658, 1659, 1660, 1678, 1679, 1680, 1681, 1689, 1600, 1601]
    no_row = [c for c in (struct.unpack('<i', m.read(TABLE + 28 * n, 4))[0] for n in range(448)) if c not in rows]   # movements without a row
    info, registry = m.call(INFO).rax, k.bodies.registry
    abilities = m.call(LIVE_OF, m.call(LIVE, registry, 0).rax).rax

    def ask(function: int, *arguments: int) -> int:
        done = m.call(function, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return done.rax

    for _ in range(int(count)):
        s = k.make()
        pick, flip = r.choice, lambda p: r.random() < p
        near = lambda p, w: three(*(v + r.uniform(-w, w) for v in p))
        kind, side, place = pick((56, 57, 58, 58, 58, 58, 59, 60, 61)), s['side'], s['place']
        clip = pick(low) if kind == 59 else pick(pick((rows, rows, over, hard, [1936, 1937, 1941, 1942, 1943] if kind == 57 else rows)))
        if kind != 59 and flip(0.04): clip = pick(no_row)
        mirrored, wanted = flip(0.5), (r.randrange(0, 6), pick((0, 1, 4, 8, 9, r.randrange(0, 13))), r.randrange(0, 4))
        # The ball comes at him, mostly from the front and hard; it may go past him over the line.
        ahead = 90 if side > 0 else 270
        flies, kmh = f32((ahead + 180 + r.uniform(-1, 1) * pick((15, 60, 180))) % 360), pick((r.uniform(5, 60), r.uniform(30, 120), r.uniform(60, 130)))
        ball = near((place[0], 0, place[2]), pick((0.6, 1.5)))
        points = path(r, ball, flies, kmh, pick((0.11, r.uniform(0.11, 0.7), r.uniform(0.11, 2.6), 2.4)), rate)[:POINTS]
        while len(points) < 250: points.append(points[-1])
        velocity = three(*((b - a) * rate * pick((1.0, 1.0, 1.02)) for a, b in zip(points[0], points[1])))
        for n, p in enumerate(points): put(k.ball + 136 + 40 * n, '3f', *p)
        put(k.ball + 10568, '3f', *velocity)
        lands = near((-side * (k.half[0] + r.uniform(-3, 6)), 0.11, place[2]), 3) if flip(0.6) else (0.0, -1.0, 0.0)
        lands = three(lands[0], abs(lands[1]) if lands[1] > -0.9 else -1, lands[2])
        put(k.ball + 28, '3f', *lands)
        # His body: the hands somewhere at the ball, turned any way.
        spread, joints = pick((0.05, 0.15, 0.5)), {}
        for joint in (14, 18):
            joints[joint] = near(points[1], pick((spread, 0.4)))
            q = [r.gauss(0, 1) for _ in range(4)]
            size = math.sqrt(sum(v * v for v in q))
            put(his + 1336 + 12 * joint, '3f', *joints[joint]), put(his + 1792 + 16 * joint, '4f', *(v / size for v in q))
        palms = b''
        for left in (1, 0): ask(PALM, his, k.out + 160, 9, left); palms += m.read(k.out + 160, 12)
        seconds, drawn = f32(r.uniform(0, 1.0)), flip(0.5)
        own_step[:] = near((0, 0, 0), pick((0.02, 0.2)))
        surface[:] = [*three(*(lambda v: (x / math.sqrt(sum(y * y for y in v)) for x in v))([r.gauss(0, 1) for _ in range(3)])), *near((0, 0, 0), 0.15)]
        if flip(0.05): surface[:] = [0.0] * 6
        ability = pick((40, 99, r.randrange(40, 100))), pick((40, 60, 99, r.randrange(40, 100)))
        height = r.randrange(165, 206)
        body = f32(f32(height * f32(0.01)) / f32(1.8)) if kind != 57 else f32(height / 180)
        put(abilities + 34, '2B', *ability), put(abilities + 49, 'B', height), put(his + 15128, 'f', body), put(his + 12384, 'f', body)
        gait, seen_facing, looks = pick((1, 3, 5, 5)), f32((s['facing'] + r.uniform(-5, 5)) % 360), near(ball, pick((0.1, 5)))
        seen_place, seen_step = near((place[0], 0, place[2]), 0.05), near((0, 0, 0), pick((0.005, 0.1, 0.3)))
        seen_place, seen_step = three(seen_place[0], 0, seen_place[2]), three(seen_step[0], 0, seen_step[2])
        put(live + 1364, 'f', seen_facing), put(live + 1372, '3f', *seen_place), put(live + 1396, '3f', *seen_step), put(live + 1456, 'i', gait), put(live + 1516, '3f', *looks)
        others = b''
        for p in range(12, 22):
            plays, at = kind == 57 or flip(0.8), near((points[1][0], 0, points[1][2]), pick((4, 12, 30)))
            put(k.info + 5960 + p, 'B', plays), put(k.table(40 * 0xBF, p) + 1372, '3f', *at)
            others += struct.pack('<4f', plays, *at)
        squared = f32(r.uniform(0, 250))
        put(k.lists + 149260 + 88 + 4, 'f', squared), put(k.lists + 149260 + 4, 'f', 7.0)
        put(his + 2784, 'H', clip), put(his + 2761, 'B', kind), put(his + 9329, '2B', 0, mirrored), put(his + 9305, 'B', kind), put(his + 9312, 'I', 0)
        put(his + 1056, 'i', 1), put(his + 852, 'i', clip), put(his + 860, 'f', seconds)
        put(his + 14208, 'I', 0), put(his + 14280, 'i', wanted[0]), put(his + 14284, 'i', wanted[2]), put(his + 14288, 'i', wanted[1])
        part = ask(TOUCH_PART, info, clip, mirrored, 0, 0)
        put(k.table(6600, 0) + 5, 'B', part), put(k.table(6600, 0) + 24, 'h', clip)
        put(k.unit, 'Q', k.methods[kind]), put(k.unit + 8, 'i', kind)
        m.write(record, bytes(512)), ask(EMPTY_RECORD, record), put(record + 269, 'B', 2 * drawn)
        way = (0.0, 0.0, 0.0)
        if kind != 59:
            ask(WAY, k.unit, his, record)
            power, side_, lift = struct.unpack('<3f', m.read(record + 156, 12))
            way = side_, lift, power
        put(his + 11208, '3f', *way)
        if kind == 56: ask(0x140813010, his, his + 11208, record)
        elif kind == 57: ask(0x140815E00, his, his + 11208, record)
        elif kind == 59: ask(0x140813330, his, his + 11208, record)
        else: ask(0x1408108C0, his, his + 11208, record, kind == 60 or (kind != 60 and ask(GROUP_OF, clip) & 0xFF == 24))
        after = m.read(record, 272)
        whole, real = (lambda at: struct.unpack_from('<i', after, at)[0]), (lambda at, n=1: struct.unpack_from('<%df' % n, after, at))
        method = whole(88)
        given = real(156, 3) if method == 4 else (0.0, 0.0, 0.0)
        frames.append((struct.pack('<12i', kind, clip, mirrored, part, *wanted, drawn, *ability, gait, 0)
                       + struct.pack('<9f', body, seconds, *place, *own_step, s['facing']) + palms
                       + struct.pack('<13f', *seen_place, *seen_step, seen_facing, *looks, f32((s['from_goal'] + 180) % 360), f32((s['other_goal'] + 180) % 360), squared)
                       + struct.pack('<6f', *surface) + struct.pack('<4f', *struct.unpack('<f4x2f', m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 16)), rate) + struct.pack('<6f', *velocity, *lands) + others + b''.join(struct.pack('<3f', *p) for p in points[:POINTS]),
                       struct.pack('<8i', whole(0), method, whole(216), whole(224), after[268], whole(116) if method == 1 else 0, struct.unpack_from('<b', after, 120)[0] if method == 1 else 0, whole(208) if method == 8 else 0)
                       + struct.pack('<16f', *way, *(real(32, 3) if method != 4 else (0.0,) * 3), *given, *real(220), *real(228), *real(236), *real(264), *(real(196, 3) if method == 7 else (0.0,) * 3))))
        seen[kind, method] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'save_kick', [frames], '<12i324f', '<8i16f', store, near=2e-5)


def states(m: MatchFrames, his: int) -> bytes:
    """What the ball flies through and what plays it, a bit for each part."""
    parts = struct.unpack('<19i', m.read(his + 9988, 76))
    return struct.pack('<2I', *(sum(1 << n for n, state in enumerate(parts) if state == wanted) for wanted in (12, 2)))


def touch(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Keeper(m, r), [], collections.Counter()
    put, his, rate = k.bodies.put, k.his, k.bodies.rate
    info = m.call(INFO).rax
    table = [struct.unpack('<i', m.read(TABLE + 28 * n, 4))[0] for n in range(448)]
    own_rules = [1633, 3670, 1629, 1569, 1596, 1597, 1598, 1601, 1687, 1691, 1692, 1693, 1635, 1627, 1632, 1646, 1649]
    for _ in range(int(count)):
        pick, flip = r.choice, lambda p: r.random() < p
        s = k.make()
        kind, clip, mirrored, penalty = pick((56, 57, 58, 58, 59, 60, 61)), pick(own_rules) if flip(0.3) else pick(table), flip(0.5), flip(0.25)
        put(k.unit, 'Q', k.methods[kind]), put(k.unit + 8, 'i', kind)
        for at, form, value in ((2784, 'H', clip), (2761, 'B', kind), (9329, 'B', 0), (9330, 'B', mirrored), (1056, 'i', 1), (852, 'i', clip), (1052, 'f', 1 / rate), (14208, 'I', 8 * penalty), (9312, 'I', 0)): put(his + at, form, value)
        put(his + 14264, '2H', clip, clip)
        done = m.call(TOUCH_TIME, info, clip, 0, 0)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        step = f32(pick((1.0, r.uniform(0.5, 1.7))) / rate)
        seconds = f32(max(0.0, struct.unpack('<f', struct.pack('<I', done.xmm0 & 0xFFFFFFFF))[0] + step * pick((r.uniform(-4, 4), r.uniform(-7, 7), r.randrange(-3, 4), r.uniform(-1, 1) * 0.06))))
        put(his + 864, 'f', step), put(his + 860, 'f', seconds)
        now = r.randrange(200, 4000)
        began, touched = now - r.randrange(1, 60), now - r.randrange(30, 120)
        last, until = pick((now, now - 1, now - r.randrange(0, 8), touched, began, began + 1)), pick((now - began, r.randrange(0, 60)))
        by_him, touch_kind = flip(0.5), pick((1, 5, *range(0, 17)))
        put(his + 14272, '2i', began, touched), put(his + 14364, 'i', until), put(k.info + 4504, 'i', now)
        put(k.log, '4i', touch_kind, 0, 0 if by_him else 7, 0), put(k.log + 16, 'i', last)
        for part in range(19): put(his + 9988 + 4 * part, 'i', pick((17, 17, 12, 2)))
        before = states(m, his)
        done = m.call(m.pointer(k.methods[kind] + 360), k.unit, his)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        after = states(m, his)
        # The ball about the part that the clip means.
        part = m.call(TOUCH_PART, info, clip, mirrored, 0, 0).rax
        at, q = three(*(r.uniform(-1, 1) for _ in range(3))), [r.gauss(0, 1) for _ in range(4)]
        size = math.sqrt(sum(v * v for v in q))
        q = [f32(v / size) for v in q]
        ball = three(*(v + r.gauss(0, pick((0.04, 0.08, 0.15))) for v in at))
        if part < 19: put(his + 1336 + 12 * part, '3f', *at), put(his + 1792 + 16 * part, '4f', *q)
        put(k.ball + 136 + 40, '3f', *ball)
        done = m.call(m.pointer(k.methods[kind] + 184), k.unit, his, k.ball)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        near = done.rax & 0xFF
        frames.append((struct.pack('<11i', kind, clip, mirrored, penalty, now, began, until, touched, by_him, last, touch_kind) + before + struct.pack('<13f', seconds, step, rate, *at, *q, *ball), after + struct.pack('<2i', part, near)))
        seen[kind, 'changed' if after != before else 'as before', 'near' if near else 'far'] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'save_touch', [frames], '<11i2I13f', '<2I2i', store)


def letgo(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    his, put = m.pointer(m.pointer(PLAYERS) + 2008), bodies.put
    m.replace(KNOWN_KICK, lambda e: m.reg('rax', int(m.read(his + 2761, 1)[0] in (8, 9, 10)))), m.mu.ctl_flush_tb()   # every kick of a match stands in the list of movements
    for n in range(int(count)):
        action, step, kick = n % 94, r.choice((14, 15, r.randrange(17))), r.randrange(0, 0x98)
        put(his + 2761, 'B', action), put(his + 9308, 'B', step), put(his + 10066, 'h', kick), put(his + 9312, 'I', 4)
        for part in range(19): put(his + 9988 + 4 * part, 'i', r.choice((17, 17, 12, 2)))
        was, use = states(m, his), m.read(KICK_ROWS + 16 * (kick if 1 <= kick <= 0x96 else 0x2A) + 12, 1)[0]
        done = m.call(LET_GO, his)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        after = states(m, his)
        frames.append((struct.pack('<4i', action, step, use - 256 * (use > 127), 0) + was, after))
        seen['reset' if after == bytes(8) else 'as before' if after == was else 'changed'] += 1
    print(dict(seen))
    return compare(library, 'let_go', [frames], '<4i2I', '<2I', store)


if __name__ == '__main__':
    sys.exit({'clips': clips, 'step': step, 'flags': flags, 'rules': rules, 'search': search, 'trial': trial, 'start': start, 'hands': hands, 'crouch': crouch, 'kick': kick, 'touch': touch, 'letgo': letgo}[sys.argv[1]](*sys.argv[2:]))
