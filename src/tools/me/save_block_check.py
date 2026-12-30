#!/usr/bin/env python3
"""The early block of a goalkeeper against the original's functions, with made-up opponents who come at him with the ball, inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_block_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
save_block.h: whether he goes down before the ball is played, and where and when; and what he then asks his body for (save_request.h).
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM2

from command_check import MatchFrames, compare, into_a_frame
from save_check import KEEPER, MORE, SECTION, WORLD, f32, three
from save_judge_check import BOARD
from save_ways_check import GIVEN as WAYS, PLAYER, Ways, way

JUDGE, PLACE, RUNS, CANCEL, TABLES = 0x14058F600, 0x14058CF90, 0x1409D8000, 0x1406AF8E0, 0x1436F23C0
GIVEN, OUT = WAYS + '5i44fi3f', '<4i3f4i3f'
PLAYERS = struct.calcsize('<' + KEEPER[1:] + MORE + '3f' + '4i3f')
SIZE = struct.calcsize('<' + PLAYER)
SURROUNDINGS = struct.calcsize('<' + KEEPER[1:])
ACTION, CLIP, ROW, PLAYED, TOUCH, TOUCHED, WORK = 10, 11, 12, 13, 14, 15, 17   # fields of a player on the board


class Duels(Ways):
    flights = 'low', 'low', 'low', 'low', 'low', 'low', 'low', 'as made'

    def comes_low(self, s: dict) -> int | None:
        """Somebody is about to play the ball near him; or nobody has it and it rolls at him."""
        r, pick, side = self.r, self.r.choice, s['side']
        half, _ = self.half
        rate = self.bodies.rate
        place = three(-side * (half - pick((r.uniform(0.2, 13), r.uniform(0.2, 17)))), 0, r.uniform(-1, 1) * pick((4, 10, 20)))
        out = (90 if side > 0 else 270) + r.uniform(-1, 1) * pick((20, 60, 100))                       # from him to the ball
        n, far = pick((r.randrange(1, 14), r.randrange(0, 25))), pick((r.uniform(0.3, 3), r.uniform(1, 5), r.uniform(2, 8)))
        step = lambda to, kmh: (math.sin(math.radians(to)) * kmh / 3.6 / rate, math.cos(math.radians(to)) * kmh / 3.6 / rate)
        there = place[0] + math.sin(math.radians(out)) * far, pick((0.11, 0.11, 0.11, r.uniform(0.11, 2.2))), place[2] + math.cos(math.radians(out)) * far
        rolls = out + 180 + r.uniform(-1, 1) * pick((15, 60, 180))
        x, z = step(rolls, pick((r.uniform(0, 12), r.uniform(5, 30), r.uniform(20, 70))))
        flies = 60
        start, end = (there[0] - n * x, there[1], there[2] - n * z), (there[0] + (flies - n) * x, pick((there[1], 0.11)), there[2] + (flies - n) * z)
        if r.random() < 0.35:                             # he runs, mostly to where it is played
            x, z = step(out + r.uniform(-1, 1) * pick((10, 40, 180)), r.uniform(3, 30))
            s['moves'] = three(x, 0, z)
            given = bytearray(s['given'])
            struct.pack_into('<3f', given, 80 + 4 * 6, *s['moves']), self.bodies.put(self.order + 92, '3f', *s['moves'])
            s['given'] = bytes(given)
        self.stands(s, start, end, flies, place, out + r.uniform(-1, 1) * pick((8, 30, 100)))
        his = pick(s['others'])
        x, z = step(rolls + r.uniform(-30, 30), r.uniform(0, 30))
        at = three(there[0] - n * x + r.uniform(-0.8, 0.8), 0, there[2] - n * z + r.uniform(-0.8, 0.8))
        self.bodies.put(self.data(his) + 1372, '3f', *at), self.bodies.put(self.data(his) + 1396, '3f', x, 0, z)
        self.plays = his, n, way(there, place)
        return his if r.random() < 0.6 else None


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Duels(m, r), [], collections.Counter(), r.choice
    put, out, tables = k.bodies.put, k.made, m.pointer(TABLES)
    mind = m.synthetic('his own mind', 8192)
    m.define(mind, bytes(8192), 'made up', 'made up')
    square = lambda a, b: f32(f32(f32(a[2] - b[2]) ** 2) + f32(f32(a[0] - b[0]) ** 2))
    for _ in range(int(count)):
        k.plays = None
        given = bytearray(k.situation()[0])
        field = lambda p, i: PLAYERS + SIZE * p + 4 * i
        def does(p: int, action: int, row: int, played: int, touch: int, touched: int) -> None:
            state = k.table(6600, p)
            put(state + 1, 'B', action), put(state + 8, 'I', 0x200 * touched), put(state + 52, 'h', row), put(state + 26, '2h', played, touch)
            struct.pack_into('<i', given, field(p, ACTION), action), struct.pack_into('<4i', given, field(p, ROW), row, played, touch, touched)
        ways = [[f32(r.uniform(0, 360)) for _ in range(2)] for _ in range(22)]
        if k.plays:
            p, n, to_him = k.plays
            action, played = pick((4, 4, 7, 9, 9, 10, 10, 18, 8, 2)), r.randrange(0, 30)
            touch = pick((played + n, played + n, played + n, played + n, played + n, 0, played, max(0, played - 2)))
            does(p, action, pick((71, 72, 71, 90, -1)), played, touch, int(r.random() < 0.3))
            ways[p] = [f32((to_him + r.uniform(-1, 1) * pick((4, 30, 100))) % 360) for _ in range(2)]
            put(k.lists + 149564, 'i', pick((p, p, 255, 7, 0))), struct.pack_into('<i', given, PLAYERS - 24, struct.unpack('<i', m.read(k.lists + 149564, 4))[0])
            if r.random() < 0.7:                          # and is the first at the ball
                rows = [struct.unpack('<if', m.read(k.lists + 149568 + 88 + 8 * i, 8)) for i in range(11)]
                j = next((i for i, (q, _) in enumerate(rows) if q == p), 0)
                rows[0], rows[j] = (p, rows[0][1]), (rows[0][0], rows[j][1])
                for i, (q, t) in enumerate(rows):
                    put(k.lists + 149568 + 88 + 8 * i, 'if', q, t), struct.pack_into('<if', given, PLAYERS + SIZE * 22 + 88 + 8 * i, q, t)
                    if q != 255: put(k.lists + 149568 + 178 + q, 'B', i)
        first_own = struct.unpack('<i', m.read(k.lists + 149568 + 8 * r.randrange(0, 3), 4))[0]
        if r.random() < 0.2 and first_own not in (0, 255):   # one of his own side plays it
            played = r.randrange(0, 30)
            does(first_own, pick((7, 8, 9)), -1, played, pick((0, played + r.randrange(0, 20))), 0)
        for p in range(22): put(k.table(6600, p) + 292, 'f', ways[p][0]), put(k.data(p) + 1508, 'f', ways[p][1])
        ability = pick((r.randrange(40, 100), 99))
        put(k.stats[0] + 22, 'B', ability), k.able.update({22: ability})
        action, clip = struct.unpack_from('<2i', given, field(0, ACTION))
        if action in (56, 58, 61, 69): clip = pick((2004, 2006, 2007, 2008, 2010, 1366))
        m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', 1.0))[0])
        gets_up = m.call(CANCEL, tables, clip, 0, 0).rax & 0xFFFF
        put(k.table(6600, 0) + 24, 'H', clip), put(k.table(6600, 0) + 34, 'H', gets_up), struct.pack_into('<i', given, field(0, CLIP), clip)
        # The lists: how far all are from each other, and they and the ball from both goals.
        places = [struct.unpack_from('<3f', given, field(p, 0)) for p in range(22)]
        for a in range(1, 22):
            row = bytearray(m.read(k.lists + 142924 + 200 * a, 200))
            for team in (0, 1):
                for i, (far, p) in enumerate(sorted((square(places[p], places[a]), p) for p in range(11 * team, 11 * team + 11))): struct.pack_into('<if', row, 88 * team + 8 * i, p, far), struct.pack_into('B', row, 178 + p, i)
            m.write(k.lists + 142924 + 200 * a, bytes(row))
        # Whom he turns to: the one who has the ball, or the nearest of the others who is just kicking.
        owner = struct.unpack_from('<i', given, PLAYERS - 28)[0]
        kicks = [p for _, p in sorted((square(places[p], places[0]), p) for p in range(11, 22)) if struct.unpack_from('<i', given, field(p, ACTION))[0] in (8, 9, 10)]
        attacker = owner if owner != 255 else kicks[0] if kicks else None
        struct.pack_into('<i', given, SURROUNDINGS + 4 * 16, attacker is not None), struct.pack_into('<3f', given, SURROUNDINGS + 4 * 19, *(places[attacker] if attacker is not None else (0, 0, 0)))
        ball = struct.unpack('<3f', m.read(k.ball + 136, 12))
        for i, x in enumerate((-k.half[0], k.half[0])):
            goal, at = (f32(x), 0.0, 0.0), k.lists + (141548, 142036)[i]
            put(k.lists + 141532 + 8 * i, 'f', square(ball, goal))
            for team in (0, 1):
                for j, (far, p) in enumerate(sorted((square(places[p], goal), p) for p in range(11 * team, 11 * team + 11))): put(at + 88 * team + 8 * j, 'if', p, far), put(at + 178 + p, 'B', j)
        now, before = ((int(r.random() < 0.5), pick((r.randrange(0, 14), r.randrange(0, 60)))) for _ in 'ab')
        for at, (beaten, since) in ((mind, now), (k.minds[0], before)): put(at + 4905, 'B', beaten), put(at + 4908, 'i', since)
        put(mind + 4952, 'i', -1), m.write(out, bytes(64))
        done = m.call(JUDGE, k.circumstances, k.decided, mind)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        blocks = done.rax & 0xFF
        done = m.call(PLACE, out, k.circumstances, out + 8, out + 24, out + 25)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        got = struct.unpack('<i4x3f4x2B', m.read(out, 26))
        stage, kept, works, asked = r.randrange(0, 2), tuple(f32(v + r.uniform(-1, 1)) for v in places[0]), out + 64, k.decided
        m.write(works, bytes(64)), put(works + 8, 'i', stage), put(works + 16, '3f', *kept), m.write(asked, bytes(6656))
        run = m.call(RUNS, works, k.circumstances, asked)
        if not run.ok: sys.exit('the original stopped: ' + run.stop)
        asks = m.read(asked + 4070, 1)[0], m.read(asked + 4061, 1)[0], m.read(asked + 4057, 1)[0], struct.unpack('<i', m.read(works + 8, 4))[0], *struct.unpack('<3f', m.read(asked + 2224, 12))
        frames.append((bytes(given) + struct.pack('<5i44fi3f', ability, *now, *before, *(v for pair in ways for v in pair), stage, *kept), struct.pack(OUT, blocks, done.rax & 0xFF, got[0], got[4], *got[1:4], *asks)))
        seen['blocks' if blocks else 'does not'] += 1; seen['could'] += done.rax & 0xFF; seen['close'] += got[4]
        if blocks and k.plays: seen[f'against {struct.unpack_from("<i", given, field(k.plays[0], ACTION))[0]}'] += 1
    print(dict(sorted(seen.items())))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'save_block', [frames], GIVEN, OUT, store, sections)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
