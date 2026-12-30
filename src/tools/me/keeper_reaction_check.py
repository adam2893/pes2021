#!/usr/bin/env python3
"""How long a goalkeeper needs to answer to what has happened to the ball, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_reaction_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
keeper_reaction.h, next_reaction against 0x140502190 with 0x1404FDD20, 0x140502A3D and 0x140503430. What is made up goes beyond what play produces.
"""
from __future__ import annotations

import collections
import os
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import SECTION, WORLD, f32
from keeper_mind_check import GIVEN as MIND_GIVEN, Minds, direction

STEP, TOUCH, HELPED, WAY = 0x140502190, 0x140A3E190, 0x140A55D40, 0x140474C40
HEAD = '<27i17f'
HE, ONE = struct.calcsize(MIND_GIVEN[:MIND_GIVEN.index('3f3ff5i')]), struct.calcsize('<3f3ff5i')   # in GIVEN: the first player, and the size of each
MORE = '24i21i12f'
GIVEN = MIND_GIVEN + MORE


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Minds(m, r), [], collections.Counter()
    put, pick, lists = k.bodies.put, r.choice, k.lists
    shared = m.pointer(m.pointer(0x1436F3FC0) + 2016)
    records = m.pointer(shared + 224)
    processor = m.synthetic('processor', 28672)
    m.define(processor, bytes(28672), 'made up', 'made up')
    put(processor + 8, 'i', 0), put(processor + 27976, '2Q', shared, k.squad[0])
    put(records + 6400, '2i', 8, 0)
    ring = [m.call(TOUCH, records, i).rax for i in range(8)]
    squad, data, state = k.squad[0], k.data(0), k.table(6600, 0)
    data_of, state_of = [k.data(p) for p in range(22)], [k.table(6600, p) for p in range(22)]
    square = lambda a, b: f32(f32(f32(a[2] - b[2]) ** 2) + f32(f32(a[0] - b[0]) ** 2))
    for _ in range(int(count)):
        flip = lambda p: int(r.random() < p)
        given = bytearray(k.situation())
        head = list(struct.unpack_from(HEAD, given))
        now, side = head[5], head[27 + 7]
        players = [list(struct.unpack_from('<3f3ff5i', given, HE + ONE * p)) for p in range(22)]
        place = players[0][:3]
        ball = struct.unpack('<3f', m.read(k.ball + 136, 12))

        # The touches, newest first.
        other = pick(range(11, 22))
        toucher = pick((other, other, other, other, 0, 5, 7, 255))
        kind = pick((1, 2, 3, 4, 5, 5, 5, 6, 6, 6, 6, 6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 17))
        touches = [(kind, toucher, now - pick((0, 0, 0, 0, 0, 0, 1, 7)))]
        for i in range(1, 8): touches.append((pick((1, 2, 3, 5, 6, 7, 7, 9, 10, 11, 12, 13, 13, 14)), pick((0, 0, 4, 11, 11, other, 13, 255)), touches[-1][2] - r.randrange(0, 60)))
        for at, (what, who, when) in zip(ring, touches): put(at, '3i', what, *((who // 11, who % 11) if who < 22 else (2, 11))), put(at + 16, 'i', when)
        put(records + 1574656, '2i', *((toucher // 11, toucher % 11) if toucher < 22 else (2, 11)))
        phase, restart = pick((1,) * 14 + (2, 3)), pick((0,) * 14 + (1, 3))
        cross, low, lifted, marks = r.randrange(0, 7), flip(0.4), flip(0.4), pick((0, 0, 1 << 12, 1 << 13, 1 << 14, 1 << 15, 1 << 17, 1 << 16))
        put(k.log + 28, 'i', restart), put(k.log + 64, 'i', cross), put(k.log + 69, '2B', lifted, low)
        put(k.log + 56, '2i', *((marks, 0) if kind == 5 else (2, 11)))
        flies = int(lifted if kind == 2 else kind == 3 and cross not in (3, 4))
        half = m.read(k.log + 80, 6)
        touched = tuple(v / 16 for v in struct.unpack('<3h', half))

        # The path, who has the ball and who plays it next.
        lands, bounced, off = pick((0, 0, r.randrange(1, 90))), flip(0.3), f32(r.uniform(0, 0.2))
        if flies and flip(0.6):
            for n in range(120): put(k.ball + 140 + 40 * n, 'f', f32(max(0.11, 0.4 * n * (lands - n) / max(lands, 1)))), struct.pack_into('<f', given, HE + 22 * ONE + 12 * n + 4, f32(max(0.11, 0.4 * n * (lands - n) / max(lands, 1))))
            for n in range(120, 250): put(k.ball + 140 + 40 * n, 'f', struct.unpack('<f', m.read(k.ball + 140 + 40 * 119, 4))[0])
        bounce = head[26]
        before = tuple(f32(v) for v in (r.uniform(-9, 9), 0, r.uniform(-9, 9)))
        velocity = head[-3:] if flip(0.3) else [f32(b + r.uniform(-1, 1) * pick((2, 9))) for b in before]
        put(k.ball + 64, 'i', lands), put(k.ball + 128, 'B', bounced), put(k.ball + 10560, 'f', off), put(k.ball + 10592, '3f', *before), put(k.ball + 10568, '3f', *velocity), put(k.ball + 10524, 'i', 3 if (placed := flip(0.03)) else 1)
        owner = pick((255, 255, 0, 3, other, other, other)) if kind != 6 else pick((255, other, other, other, other, other, 3))
        plays = pick((other, 14, 2)) if owner == 255 else 255
        dribbler = owner if owner != 255 else plays
        following, side_has = pick((255, other, 6)), flip(0.3)
        put(lists + 155676, 'i', owner), put(lists + 149560, '2i', plays, following), put(squad + 597, 'B', side_has), put(k.squad[1] + 597, 'B', 1 - side_has), put(k.squad[1] + 120, 'i', dribbler if 11 <= dribbler < 22 else 255)
        for p in range(1, 11): players[p][11] = pick((1, 1, 1, 51, 52, 53)); put(data_of[p] + 1488, 'i', players[p][11])

        # Where everybody stands. He is often near.
        if flip(0.5): place = [f32(ball[0] + r.uniform(-1, 1) * pick((3, 9))), 0.0, f32(ball[2] + r.uniform(-1, 1) * pick((3, 9)))]
        facing = f32(direction(place, ball) + r.uniform(-180, 180) * pick((0.3, 1)))
        facing = f32(facing % 360)
        action, work = pick((2, 2, 2, 3, 3, 14, 72, 56, 58, 69)), pick((17, 17, 52, 52, 53, 62, 62, 63, 63, 67, 77))
        players[0][:3], players[0][6], players[0][7], players[0][11] = place, facing, action, work
        put(data + 1372, '3f', *place), put(data + 1364, 'f', facing), put(data + 1488, 'i', work), put(state + 1, 'B', action)
        gait, step = r.randrange(0, 6), tuple(f32(r.uniform(-1, 1) * pick((0.02, 0.12))) if i != 1 else 0.0 for i in range(3))
        put(data + 1456, 'i', gait), put(data + 1396, '3f', *step)
        if dribbler < 22:
            o = players[dribbler]
            if dribbler: o[7] = pick((4, 5, 7, 7, 7, 18, 18, 18, 2))
            o[8] = r.randrange(0, 30)
            o[9] = pick((0, o[8], o[8] + 5, 3))
            put(state_of[dribbler] + 1, 'B', o[7]), put(state_of[dribbler] + 26, '2h', *o[8:10])
            if dribbler: o[6] = f32((direction(o[:3], place) + r.uniform(-1, 1) * 180) % 360); put(data_of[dribbler] + 1364, 'f', o[6])
        trap, gait_of, turned, touches_now = pick((1, 2, 3, 3, 4, 4, 5)), pick((1, 3, 3, 3, 5)), flip(0.4), flip(0.6)
        turns, leaves = f32(pick((r.uniform(-180, 180), r.uniform(-180, 180), 999))), f32(r.uniform(-180, 360))
        row, last_action = r.randrange(12, 19), None
        rows = [0] * 22
        for p in {q for q in (toucher, touches[1][1], dribbler) if q < 22}: rows[p] = row; put(state_of[p] + 52, 'h', row), put(state_of[p] + 64, 'B', gait_of)
        if dribbler < 22: put(state_of[dribbler] + 56, 'B', trap), put(state_of[dribbler] + 8, 'I', 0x800 * turned + 0x80000 * touches_now), put(state_of[dribbler] + 96, 'f', turns), put(state_of[dribbler] + 284, 'f', leaves)
        put(state + 64, 'B', gait_of)
        gait_dribbler = m.read(state_of[dribbler] + 64, 1)[0] if dribbler < 22 else 0
        for p in range(22): put(k.info + 5960 + p, 'B', 1)
        far = square(place, ball)
        put(lists + 149260, 'if', 0, far), put(lists + 149438, 'B', 0), m.call(WAY, k.ball + 136, lists + 149460, data + 1372)
        if toucher < 22: put(lists + 142924 + 200 * toucher, 'if', 0, square(place, players[toucher][:3])), put(lists + 142924 + 200 * toucher + 178, 'B', 0)
        if following < 22: put(lists + 142932 + 88 * (following // 11), 'if', following, square(place, players[following][:3])), put(lists + 142924 + 178 + following, 'B', 1)
        if dribbler < 22: put(lists + 141524 + 5800 + 88 * dribbler, 'f', f32(direction(players[dribbler][:3], place)))
        put(lists + 141524, '2f', 270, 90)
        expects = flip(0.3), flip(0.3)
        put(lists + 154872, '4i', 11 * expects[0], 12 * expects[1], 3, 0), put(lists + 154936, '4i', 255, 255, 4, 255)

        # His abilities, the computer that plays, the time that is left.
        ability_21, ability_22, waited = pick((r.randrange(40, 100), 99)), pick((r.randrange(40, 100), 90, 91)), r.randrange(0, 30)
        level, person, reaction, help_ = pick((0, 100, 200, 250, 300, 370, 400, 500, 530, 600)), flip(0.15), pick((0, 0, 1, 3, 9, 14, 25)), pick((1, 3))
        put(k.stats[0] + 21, '2B', ability_21, ability_22), put(data + 1720, 'i', waited), put(squad + 41620, 'i', level), put(squad + 41628, 'B', person), put(squad + 1700, 'i', reaction), put(squad + 1368, 'i', 255)
        user = head[0]
        put(k.users + 6, 'B', 0), put(k.users + 13, 'B', 0), put(k.users + 4328, 'i', help_)
        for i in range(1, 24): put(k.users + 116 * i + 32, 'i', 255)
        user = int(struct.unpack('<i', m.read(k.users + 32, 4))[0] == 0)
        put(k.info + 4460, 'i', phase), put(k.info + 6005, 'B', 0)
        helped = m.call(HELPED, k.users, 0, 2).rax & 0xFF
        out_to = tuple(f32(v) for v in (r.uniform(-50, 50), 0, r.uniform(-30, 30)))
        put(k.minds[0] + 5140, '3f', *out_to)

        head[2], head[4], head[6], head[7], head[8], head[9], head[10], head[11], head[13], head[14], head[22] = reaction, phase, owner, following, kind, min(toucher // 11, 2), touches[0][2], restart, marks if kind == 5 else 0, toucher == 0, ability_22
        head[27 + 3:27 + 6], head[27 + 8], head[-3:] = touched, far, velocity
        struct.pack_into(HEAD, given, 0, *head)
        for p, values in enumerate(players): struct.pack_into('<3f3ff5i', given, HE + ONE * p, *values)
        done = m.call(STEP, processor, max_insns=3_000_000)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        left, = struct.unpack('<i', m.read(squad + 1700, 4))
        what = 'dribbled' if kind == 6 else 'kicked' if kind in (1, 2, 3, 4, 5, 7, 9, 16) else 'deflected' if 10 <= kind <= 14 else 'else'
        fresh = phase == 1 and restart == 0 and touches[0][2] == now
        seen[what if fresh else 'no touch'] += 1
        if fresh and left != reaction: seen[what + ', anew'] += 1
        frames.append((bytes(given) + struct.pack('<' + MORE, *(v for t in touches for v in t), 0 if side_has else 1, ability_21, 0 if person else level, gait_of, waited, flies, kind == 3 and cross in (3, 4), helped, user, dribbler, gait_dribbler, trap, turned, touches_now, placed, *expects, row, lands, bounced, gait,
                                                                *before, *out_to, turns, leaves, off, *step), struct.pack('<i', left)))
    print(dict(sorted(seen.items())))
    return compare(library, 'keeper_reaction', [frames], GIVEN, '<i', store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88), open(SECTION, 'rb').read()[77664:77792]])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
