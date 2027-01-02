#!/usr/bin/env python3
"""How long the players of a side need to answer to what has happened to the ball, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: reaction_time_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
reaction_time.h, next_reaction of a goalkeeper and ten others against 0x140502190 with 0x1404FDD20, 0x140502A3D and 0x140503430. What is made up goes beyond what play produces.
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

STEP, TOUCH, HELPED = 0x140502190, 0x140A3E190, 0x140A55D40
HEAD = '<27i17f'
HE, ONE = struct.calcsize(MIND_GIVEN[:MIND_GIVEN.index('3f3ff5i')]), struct.calcsize('<3f3ff5i')   # in GIVEN: the first player, and the size of each
MORE = '24i12if3f2i' + 22 * '5i8f' + 'i' + 11 * '8i'
OUT = '<11i'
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
        by = next((who for _, who, _ in touches if who < 22), 255)   # the original keeps the last touch of a player apart
        put(records + 1574656, '2i', *((by // 11, by % 11) if by < 22 else (2, 11)))
        phase, restart = pick((1,) * 14 + (2, 3)), pick((0,) * 14 + (1, 3))
        cross, low, lifted, marks = r.randrange(0, 7), flip(0.4), flip(0.4), pick((0, 0, 1 << 12, 1 << 13, 1 << 14, 1 << 15, 1 << 17, 1 << 16))
        put(k.log + 28, 'i', restart), put(k.log + 64, 'i', cross), put(k.log + 69, '2B', lifted, low)
        receiver = pick((other, other, 13, 17, 3, 255)) if kind in (1, 2, 3, 16) else 255
        put(k.log + 56, '2i', *((marks, 0) if kind == 5 else (receiver // 11, receiver % 11) if receiver < 22 else (2, 11)))
        crosses = kind == 3 and cross in (3, 4)
        flies = int(lifted if kind == 2 else kind == 3 and not (crosses and low))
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
        following, side_has, first = pick((255, other, 6)), flip(0.3), pick((other, other, 11, 14, 255))
        dribbler = owner if owner != 255 else plays
        put(lists + 155676, 'i', owner), put(lists + 149560, '2i', plays, following), put(squad + 597, 'B', side_has), put(k.squad[1] + 597, 'B', 1 - side_has), put(k.squad[1] + 120, 'i', first)

        # Where everybody stands, and what he does. He is often near.
        near = lambda: [f32(ball[0] + r.uniform(-1, 1) * pick((3, 9, 25))), 0.0, f32(ball[2] + r.uniform(-1, 1) * pick((3, 9, 25)))]
        about = []
        row = r.randrange(12, 19)
        for p, he in enumerate(players):
            if p < 11 and flip(0.7): he[:3] = near()
            goes = dribbler if p < 11 or p == dribbler else 0
            if p < 11 or p in (toucher, dribbler, first, touches[1][1]): he[6] = f32((direction(he[:3], ball if p < 11 else players[0][:3]) + r.uniform(-180, 180) * pick((0.3, 1))) % 360)
            if p == 0: he[7], he[11] = pick((2, 2, 2, 3, 3, 14, 72, 56, 58, 69)), pick((17, 17, 51, 51, 52, 53, 54, 62, 62, 63, 67, 77))
            elif p < 11: he[7], he[11] = pick((2, 2, 2, 3, 4, 7, 7, 14, 18, 72)), pick((1, 1, 2, 5, 14, 17, 17, 51, 51, 52, 52, 53, 53))
            elif p in (toucher, dribbler, first, touches[1][1]): he[7] = pick((4, 5, 7, 7, 7, 18, 18, 18, 2))
            he[8] = r.randrange(0, 30)
            he[9] = pick((0, he[8], he[8] + 5, 3))
            gait, trap, turned, touches_now = r.randrange(0, 6), pick((1, 2, 3, 3, 4, 4, 5)), flip(0.4), flip(0.6)
            turns, leaves = f32(pick((r.uniform(-180, 180), r.uniform(-180, 180), 999))), f32(r.uniform(-180, 360))
            step = tuple(f32(r.uniform(-1, 1) * pick((0.02, 0.12))) if i != 1 else 0.0 for i in range(3))
            out_to = tuple(f32(v) for v in (r.uniform(-50, 50), 0, r.uniform(-30, 30)))
            of, at = data_of[p], state_of[p]
            put(of + 1372, '3f', *he[:3]), put(of + 1364, 'f', he[6]), put(of + 1488, 'i', he[11]), put(of + 1456, 'i', gait), put(of + 1396, '3f', *step), put(k.minds[p] + 5140, '3f', *out_to)
            put(at + 1, 'B', he[7]), put(at + 26, '2h', *he[8:10]), put(at + 52, 'h', row), put(at + 64, 'B', gait), put(at + 56, 'B', trap), put(at + 8, 'I', 0x800 * turned + 0x80000 * touches_now), put(at + 96, 'f', turns), put(at + 284, 'f', leaves)
            put(k.info + 5960 + p, 'B', 1)
            about += [gait, row, turned, trap, touches_now, turns, leaves, *step, *out_to]
        k.bodies.board.fill()
        def kept(a: int, b: int) -> None: put(lists + 142924 + 200 * a + 88 * (b // 11) + 8 * (b % 11), 'if', b, square(players[a][:3], players[b][:3])), put(lists + 142924 + 200 * a + 178 + b, 'B', b % 11)
        for p in range(11):
            for q in {by, toucher, following} - {255}: kept(p, q), kept(q, p)
            for q in {dribbler, first} - {255}: put(lists + 141524 + 5800 + 88 * q + 4 * p, 'f', f32(direction(players[q][:3], players[p][:3])))
        put(lists + 141524, '2f', 270, 90)
        expects = flip(0.3), flip(0.3)
        put(lists + 154872, '4i', 11 * expects[0], 12 * expects[1], 3, 0), put(lists + 154936, '4i', 255, 255, 4, 255)

        # Their abilities, the computer that plays, the time that is left.
        level, person, help_ = pick((0, 100, 200, 250, 300, 370, 400, 500, 530, 600)), flip(0.15), pick((1, 3))
        set_on, men = pick((255, 255, other, min(receiver, 21))), []
        for p in range(11):
            abilities, waited, left = [pick((r.randrange(40, 100), 99)), pick((r.randrange(40, 100), 99)), pick((r.randrange(40, 100), 90, 91))], r.randrange(0, 30), pick((0, 0, 1, 3, 9, 14, 25))
            put(k.stats[p] + 20, '3B', *abilities), put(data_of[p] + 1720, 'i', waited), put(squad + 1700 + 4 * p, 'i', left)
            follows, intercepts = pick((255, 255, other, other, min(receiver, 21), 13)), flip(0.4)
            put(squad + 1368 + 4 * p, 'i', follows if follows > 10 else 255), put(squad + 1568 + 4 * p, 'i', shuts_out := pick((255, set_on, other, min(receiver, 21)))), put(k.stats[p] + 64, 'Q', intercepts << 36)
            men += [left, *abilities, waited, follows if follows > 10 else 255, intercepts, shuts_out]
        put(squad + 41620, 'i', level), put(squad + 41628, 'B', person), put(squad + 47312, 'i', set_on)
        put(k.users + 6, 'B', 0), put(k.users + 13, 'B', 0), put(k.users + 4328, 'i', help_)
        for i in range(1, 24): put(k.users + 116 * i + 32, 'i', 255)
        user, = struct.unpack('<i', m.read(k.users + 32, 4))
        put(k.info + 4460, 'i', phase), put(k.info + 6005, 'B', 0)
        helped = m.call(HELPED, k.users, 0, 2).rax & 0xFF

        head[2], head[4], head[6], head[7], head[8], head[9], head[10], head[11], head[13], head[14], head[22] = men[0], phase, owner, following, kind, min(toucher // 11, 2), touches[0][2], restart, marks if kind == 5 else 0, toucher == 0, men[3]
        head[27 + 3:27 + 6], head[27 + 8], head[-3:] = touched, square(players[0][:3], ball), velocity
        struct.pack_into(HEAD, given, 0, *head)
        for p, values in enumerate(players): struct.pack_into('<3f3ff5i', given, HE + ONE * p, *values)
        done = m.call(STEP, processor, max_insns=9_000_000)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        after = struct.unpack(OUT, m.read(squad + 1700, 44))
        what = 'dribbled' if kind == 6 else 'kicked' if kind in (1, 2, 3, 4, 5, 7, 9, 16) else 'deflected' if 10 <= kind <= 14 else 'else'
        fresh = phase == 1 and restart == 0 and touches[0][2] == now
        seen[what if fresh else 'no touch'] += 1
        if fresh: seen[what + ', anew for the goalkeeper'] += after[0] != men[0]; seen[what + ', anew for others'] += sum(a != b for a, b in zip(after[1:], men[7::7]))
        frames.append((bytes(given) + struct.pack('<' + MORE, *(v for t in touches for v in t), 0 if side_has else 1, 0 if person else level, first, plays, flies, crosses, placed, helped, *expects, lands, bounced, off, *before, user, receiver, *about, set_on, *men), struct.pack(OUT, *after)))
    print(dict(sorted(seen.items())))
    return compare(library, 'reaction_time', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88), open(SECTION, 'rb').read()[77664:77792]])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
