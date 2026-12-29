#!/usr/bin/env python3
"""A goalkeeper's look along the ball's flight against the original's function, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_judge_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
Where he could catch, parry or punch the ball, and whether somebody else gets there first (save_judge.h, judge_saves against 0x140582E10).
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0 as XMM0

from command_check import MatchFrames, compare, into_a_frame
from save_check import GOALS, KEEPER, LIVE, LIVE_OF, MORE, PER_TEAM, SECTION, WORLD, Keeper, f32

JUDGE, SEES, MAY_SAVE, DIRECTION = 0x140582E10, 0x1406F9350, 0x1407556C0, 0x14046F230
VIEW = '22i5f12f' + 12 * '7i11f' + 11 * '3f3f1f1i'   # next_judge_view of match_port.cpp


class Judge(Keeper):
    """And everything that the look along the flight asks for: when everybody is at the ball, what all do, and what he has decided before."""

    scenes = 0.6

    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        registry = self.bodies.registry
        self.records = m.call(0x140A3E8A0, m.pointer(self.bodies.shared + 224)).rax
        self.may = 1
        m.replace(GOALS, lambda e: m.reg('rax', self.goals[(m.reg('rcx') - self.records) // PER_TEAM]))
        m.replace(MAY_SAVE, lambda e: m.reg('rax', self.may)), m.mu.ctl_flush_tb()
        self.minds = [m.call(LIVE, registry, p).rax for p in range(22)]
        self.stats = [m.call(LIVE_OF, mind).rax for mind in self.minds]
        self.circumstances, self.decided, self.last, self.flag, self.vector = (m.synthetic(name, size) for name, size in (('circumstances', 128), ('decided', 6656), ('last', 64), ('flag', 64), ('vector', 64)))
        for at, size in ((self.circumstances, 128), (self.decided, 6656), (self.last, 64), (self.flag, 64), (self.vector, 64)): m.define(at, bytes(size), 'made up', 'made up')
        put = self.bodies.put
        put(self.circumstances + 4, 'i', 0), put(self.circumstances + 56, 'Q', self.bodies.shared), put(self.circumstances + 64, 'Q', self.his)
        self.users = m.pointer(registry + 384)

    def data(self, p: int) -> int: return self.table(40 * 0xBF, p)

    def view(self, s: dict) -> tuple[bytes, float]:
        r, m, put, pick, his, lists = self.r, self.m, self.bodies.put, self.r.choice, self.his, self.lists
        flip = lambda p: r.random() < p
        place, side, until = s['place'], s['side'], s['until']
        ball = lambda n: struct.unpack('<3f', m.read(self.ball + 136 + 40 * min(n, 249), 12))
        velocity = struct.unpack('<3f', m.read(self.ball + 10568, 12))
        put(self.vector, '3f', *velocity), m.call(DIRECTION, self.vector, self.vector + 16)
        m.write(self.ball + 10564, m.read(self.vector + 16, 4))
        last, thorough = pick((0, r.randrange(0, 70), until, until + 1)), flip(0.7)
        # everybody: he is 0, his side to 10; the opponents that he sees are near
        near, tall = s['others'], r.randrange(170, 206)
        racers, opponents, sent = {}, [], pick((0.05, 0.3))
        for p in range(22):
            if p == 0: at, step = place, s['moves']
            elif p in near: at, step = (struct.unpack('<3f', m.read(self.data(p) + k, 12)) for k in (1372, 1396))
            else:
                about, wide = ball(r.randrange(0, 60)), 40 if s['scene'] == 'cross' else pick((1, 3, 10, 40))
                at = tuple(f32(v) for v in (about[0] + r.uniform(-wide, wide), 0, about[2] + r.uniform(-wide, wide)))
                step = tuple(f32(v) for v in (r.uniform(-0.14, 0.14), 0, r.uniform(-0.14, 0.14)))
            data, state, mind, stat = self.data(p), self.table(6600, p), self.minds[p], self.stats[p]
            action = m.read(state + 1, 1)[0] if p == 0 or p in near else pick((2, 2, 2, 5, 7, 7, 8, 9, 10, 21, 16))
            played, touch, touched, lies = r.randrange(0, 40), pick((0, r.randrange(1, 60))), flip(0.3), flip(0.5)
            goes, gait = (5 if flip(sent) else pick((1, 2, 52))), r.randrange(0, 6)
            aim = tuple(f32(v) for v in (at[0] + r.uniform(-4, 4), 0, at[2] + r.uniform(-4, 4)))
            height, jump = (tall if p == 0 else r.randrange(160, 200)), (self.able[44] if p == 0 else r.randrange(40, 100))
            put(state + 1, 'B', action), put(state + 8, 'I', 0x200 * touched), put(state + 26, '2h', played, touch), put(state + 57, 'B', 1 if lies else 2)
            put(data + 4, 'B', points := r.randrange(0, 4)), put(data + (12 * points + 12 if points else 8), '3f', *aim), put(data + 1372, '3f', *at), put(data + 1396, '3f', *step), put(data + 1456, 'i', gait)
            put(mind + 4775, 'B', height), put(stat + 49, 'B', height), put(stat + 44, 'B', jump)
            if p: put(data + 1488, 'i', goes)
            facing = f32(r.uniform(0, 360)) if p else s['facing']
            put(data + 1364, 'f', facing)
            racers[p] = [p, goes == 5, action, played, touch, touched, action == 21 and lies], (height, jump), at, step, aim, gait, facing
            if p > 10: opponents.append((*at, *step, facing, gait))
        # who is at the ball first
        rows = {}
        for team in (0, 1):
            order = list(range(11 * team, 11 * team + 11))
            r.shuffle(order)
            fast = pick((10, 40, 100, 250))
            frames = sorted(f32(r.uniform(0, fast)) for _ in order)
            rows[team] = list(zip(order, frames))
            if flip(0.03): rows[team] = rows[team][:3] + [(255, 250.0)] * 8
            for i, (p, t) in enumerate(rows[team]):
                put(lists + 149568 + 88 * team + 8 * i, 'if', p, t)
                if p != 255: put(lists + 149568 + 178 + p, 'B', i)
        if 0 not in dict(rows[0]): rows[0][0] = (0, rows[0][0][1]); put(lists + 149568, 'i', 0), put(lists + 149568 + 178, 'B', 0)
        own = dict(rows[0])[0]
        squared = f32(pick((r.uniform(0, 4), r.uniform(0, 900))))
        nearest = rows[1][0][0]
        put(lists + 149438 + nearest, 'B', 5), put(lists + 149264 + 8 * 16, 'f', squared)
        # his decisions, and what his side is told
        reaction, side_stays, work = pick((0, 0, 0, 0, r.randrange(1, 20))), flip(0.1), pick((63, 63, 62, 67))
        steered, gait, kmh = flip(0.05), None, pick((0.0, r.uniform(0.1, 7), r.uniform(9, 13), r.uniform(14, 21), r.uniform(23, 30)))
        gait = 0 if kmh == 0 else 1 + sum(kmh > v for v in (8, 13.5, 22))
        data, state, mind = self.data(0), self.table(6600, 0), self.minds[0]
        put(self.squad[0] + 1700, 'i', reaction), put(self.squad[0] + 1767, 'B', side_stays), put(self.squad[1] + 1767, 'B', flip(0.1)), put(data + 1488, 'i', work)
        put(data + 264, 'B', 0), put(data + 1012, 'B', 1), put(data + 1020, 'f', kmh)
        put(self.circumstances + 40, 'Q', self.vector if steered or flip(0.05) else 0), put(self.users + 32, 'i', 0 if steered else 9)
        for i in range(1, 24): put(self.users + 116 * i + 32, 'i', 255)
        looks = tuple(f32(p + r.uniform(-1, 1) * 9) for p in place)
        put(data + 1516, '3f', *looks)
        met = tuple(f32(v + r.uniform(-0.05, 0.05)) for v in ball(r.randrange(0, 60)))
        lets_come, low, high, wait, holds = flip(0.4), flip(0.3), flip(0.3), pick((0, 0, 5)), flip(0.1)
        put(self.decided + 6536, '3f', *met), put(self.decided + 6572, 'B', lets_come)
        put(mind + 5009, '2B', low, high), put(mind + 5012, 'i', wait), put(mind + 5016, 'B', holds)
        play = f32(-side * (self.half[0] - r.uniform(0, 14 if flip(0.8) else 40))), 0.0, f32(r.uniform(-1, 1) * pick((15, 30)))
        put(lists + 149548, '3f', *play), put(lists + 141524, '2f', 270, 90)
        pelvis, number, mark, dead = f32(r.uniform(0.2, 1.0)), pick((0, 0, 0, 1)), pick((0, 0, 0, 0, 0x20, 0x40)), flip(0.05)
        saving = s['saving']
        put(his + 1336 + 12 * 7, '3f', 0, pelvis, 0), put(his + 9312, 'I', mark), put(his + 9305, 'B', 2), put(his + 9329, 'B', number), put(his + 9308, 'i', 1)
        put(his + 2761, 'B', racers[0][0][2] if saving else 2), put(self.info + 4520, 'i', dead)
        behind = pick((0, 0, 0, 0, 1, 2))
        put(his + 2836, 'B', behind)
        self.may = int(flip(0.9))
        put(his + 15128, 'f', f32(tall / 180))
        # The list of where the ball is for him; the direction of the flight and his own step stay made up.
        kept = m.read(his + 15152, 20)
        done = m.call(SEES, his)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        m.write(his + 15152, kept)
        own_state = racers[0][0]
        way = struct.unpack('<f', m.read(lists + 141524 + 5800 + 4 * near[0], 4))[0]
        touch_side = struct.unpack('<i', m.read(self.log + 4, 4))[0]
        put(self.last, 'i', last), put(self.flag, 'B', thorough)
        view = struct.pack('<22i5f12f', last, thorough, reaction, touch_side == 0, side_stays, work == 62, work == 67 or own_state[2] == 56, steered, gait, own_state[3], own_state[4], lets_come, low and wait > 0,
                           high and wait > 0, holds, self.may, behind, number, mark != 0, dead, racers[0][5], 0, side, tall, own, way, pelvis, *play, *s['moves'], *looks, *met)
        nobody = [255, 0, 0, 0, 0, 0, 0], (180, 40), (0,) * 3, (0,) * 3, (0,) * 3, 0, 0
        for team in (0, 1):
            for p, t in rows[team][:6]:
                who, (height, jump), at, step, aim, *_ = racers.get(p, nobody)
                view += struct.pack('<7i11f', *who, t, self.reach(height, jump), *at, *step, *aim)
        for o in opponents: view += struct.pack('<7fi', *o)
        self.first_times, self.first_metres = (rows[1][0][1], rows[0][0][1]), f32(math.sqrt(squared))
        return view, f32(tall / 180)

    def reach(self, height: int, jump: int) -> float:
        """0x140A4EB80 for part 7, asked of the goalkeeper's own record."""
        mind, stat, m = self.minds[21], self.stats[21], self.m
        kept = m.read(mind + 4775, 1), m.read(stat + 49, 1), m.read(stat + 44, 1)
        m.write(mind + 4775, bytes([height])), m.write(stat + 49, bytes([height])), m.write(stat + 44, bytes([jump]))
        self.bodies.put(self.vector + 32, 'i', 7)
        m.call(0x140A4EB80, mind, self.vector + 32)
        value = struct.unpack('<f', struct.pack('<I', m.mu.reg_read(XMM0) & 0xFFFFFFFF))[0]
        m.write(mind + 4775, kept[0]), m.write(stat + 49, kept[1]), m.write(stat + 44, kept[2])
        return value


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Judge(m, r), [], collections.Counter()
    abilities = k.stats[0] + 35
    for _ in range(int(count)):
        s = k.make()
        more = bytearray(k.surround(s))
        k.bodies.put(abilities, 'B', k.able.get(35, 60))
        view, body = k.view(s)
        # What the view has changed after the situation was packed: his height, and who is first at the ball.
        given = bytearray(s['given'])
        struct.pack_into('<f', given, 80 + 4 * 12, body), struct.pack_into('<2i', more, 4 * 11, *(int(t) for t in k.first_times)), struct.pack_into('<f', more, 4 * (18 + 4 + 1), k.first_metres)
        done = m.call(JUDGE, k.last, k.flag, k.circumstances, k.decided, k.minds[0])
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        got = m.read(k.minds[0] + 4868, 48)
        i = lambda at, kind='i': struct.unpack_from('<' + kind, got, at - 4868)[0]
        out = i(4872), i(4876), got[12], got[13], got[14], i(4884, 'h'), i(4886, 'h'), i(4888, 'h'), i(4892), got[28], got[29], got[30], i(4900), got[36], got[37], i(4908)
        seen['catch' if out[0] >= 0 and out[3] else 'may catch' if out[0] >= 0 else 'no catch'] += 1
        seen['parry' if out[8] >= 0 and out[10] else 'may parry' if out[8] >= 0 else 'no parry'] += 1
        seen['punch' if out[12] >= 0 and out[13] else 'may punch' if out[12] >= 0 else 'no punch'] += 1
        seen['beaten'] += out[14]
        frames.append((bytes(given) + bytes(more) + view, struct.pack('<16i', *out)))
    print(dict(seen))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'save_judge', [frames], KEEPER + MORE + '3f' + VIEW, '<16i', store, sections)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
