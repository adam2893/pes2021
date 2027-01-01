#!/usr/bin/env python3
"""A goalkeeper who clears the ball with his foot, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_clear_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
save_clear.h: whether he clears it, whether he only pokes it away, and the kick he asks a movement for. The answers to that question are made up.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import KEEPER, MORE, SECTION, WORLD, f32, three
from save_ways_check import GIVEN as WAYS, PLAYER, Ways, way

CLEARS, MAKESHIFT, TRIAL, MEANT_FOR, NUMBER = 0x140585020, 0x1405863D0, 0x1406B4580, 0x140A62EA0, 0x140A62D90
GIVEN, OUT = WAYS + '7i4i', '<3iifif'
PLAYERS = struct.calcsize('<' + KEEPER[1:] + MORE + '3f' + '4i3f')
SIZE = struct.calcsize('<' + PLAYER)
AIM, ACTION, ROW, PLAYED, TOUCH, WORK = 6, 10, 12, 13, 14, 17   # fields of a player on the board
SINCE, KIND = 4 * 16, 4 * 17                                    # of the last touch, in GIVEN


class Kicks(Ways):
    flights = 'low',

    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.meant, self.special, self.answers, self.asked = 255, False, {}, {}
        m.replace(MEANT_FOR, lambda e: m.reg('rax', self.meant)), m.replace(NUMBER, lambda e: m.reg('rax', 33185 if self.special else 7)), m.replace(TRIAL, self.tries)

    def tries(self, _) -> None:
        """Whether there is a movement for the kick."""
        m, kind, request = self.m, self.m.reg('rdx') & 0xFF, self.m.reg('r9')
        order = struct.unpack('<i', m.read(request + 184, 4))[0], m.read(request + 117, 1)[0], struct.unpack('<i', m.read(request + 212, 4))[0]
        command = m.pointer(request + 192)
        power, receiver = struct.unpack('<f', m.read(command + 8, 4))[0], struct.unpack('<i', m.read(command + 20, 4))[0]
        if order != (kind, kind == 9, 21) or power != 1.0 or receiver != 255: sys.exit(f'another kick than expected: {order} {power} {receiver}')
        self.asked[kind] = struct.unpack('<f', m.read(command, 4))[0]
        can, frames = self.answers[kind]
        self.bodies.put(m.pointer(m.reg('rsp') + 0x28) + 4, 'i', frames), m.reg('rax', can)

    def comes_low(self, s: dict) -> int | None:
        """The ball comes to a place outside his penalty area, inside it, or at his goal line; he is near."""
        r, pick, side, rate = self.r, self.r.choice, s['side'], self.bodies.rate
        half, _ = self.half
        self.zone = zone = pick(('out', 'out', 'area', 'area', 'line', 'line', 'line'))
        deep, wide = {'out': (pick((r.uniform(12, 32), r.uniform(12, 32), r.uniform(30, 52))), pick((8, 20, 34))), 'area': (r.uniform(5, 17), pick((8, 20))), 'line': (r.uniform(-1, 5.6), pick((3, 5, 12)))}[zone]
        self.soon = n = pick((r.randrange(0, 25), r.randrange(0, 50), r.randrange(0, 84)))
        there = three(-side * (half - deep), pick((0.11, 0.11, 0.11, r.uniform(0.11, 2.5))), r.uniform(-wide, wide))
        to_goal = way(there, (-side * half, 0, r.uniform(-6, 6)))
        rolls, kmh = pick((to_goal, to_goal + r.uniform(-60, 60), r.uniform(0, 360))), pick((0.0, r.uniform(0, 6), r.uniform(3, 25), r.uniform(20, 60)))
        x, z, flies = (f(math.radians(rolls)) * kmh / 3.6 / rate for f in (math.sin, math.cos)), None, 79
        x, z = x
        start, end = (there[0] - n * x, pick((there[1], 0.11, r.uniform(0.11, 1.5))), there[2] - n * z), (there[0] + (flies - n) * x, pick((there[1], 0.11, r.uniform(0.11, 4))), there[2] + (flies - n) * z)
        out, far = r.uniform(0, 360), pick((r.uniform(0, 2), r.uniform(0, 4.3), r.uniform(0, 9)))
        place = three(there[0] - n * s['moves'][0] + math.sin(math.radians(out)) * far, 0, there[2] - n * s['moves'][2] + math.cos(math.radians(out)) * far)
        if zone == 'line' and r.random() < 0.5: place = three(-side * (half - r.uniform(0, 1.6)), 0, place[2])
        self.stands(s, start, end, flies, place, pick((way(place, start), 90 if side > 0 else 270, r.uniform(0, 360))) + r.uniform(-30, 30))
        his = pick(s['others'])
        far, out = pick((r.uniform(0, 2), r.uniform(0, 6), r.uniform(0, 20))), r.uniform(0, 2 * math.pi)
        x, z = (r.uniform(-0.12, 0.12) for _ in 'xz')
        self.bodies.put(self.data(his) + 1372, '3f', there[0] - n * x + far * math.sin(out), 0, there[2] - n * z + far * math.cos(out)), self.bodies.put(self.data(his) + 1396, '3f', x, 0, z)
        self.plays = his
        return his if r.random() < 0.3 else None


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Kicks(m, r), [], collections.Counter(), r.choice
    m.mu.ctl_flush_tb()
    put, out, lists = k.bodies.put, k.made, k.lists
    mind = m.synthetic('his own mind', 8192)
    m.define(mind, bytes(8192), 'made up', 'made up')
    field = lambda p, i: PLAYERS + SIZE * p + 4 * i

    def ask(at: int, *args: int) -> int:
        done = m.call(at, *args)
        if not done.ok: sys.exit(f'the original stopped in {at:#x}: ' + done.stop)
        return done.rax & 0xFF

    for _ in range(int(count)):
        k.asked = {}
        given = bytearray(k.situation()[0])

        def does(p: int, action: int, row: int, played: int, touch: int) -> None:
            state = k.table(6600, p)
            put(state + 1, 'B', action), put(state + 52, 'h', row), put(state + 26, '2h', played, touch)
            struct.pack_into('<i', given, field(p, ACTION), action), struct.pack_into('<3i', given, field(p, ROW), row, played, touch)

        # The opponent who is there first: mostly the one near the ball, mostly in the time that lets him be beaten to it.
        for team, p, times in ((1, k.plays if r.random() < 0.7 else 0, (r.uniform(0, 30), r.uniform(15, 40), r.uniform(30, 120), r.uniform(20, 250), 250.0)), (0, 0, (r.uniform(0, 30), r.uniform(0, 120)))):
            at, board_at = lists + 149568 + 88 * team, PLAYERS + SIZE * 22 + 88 * team
            rows = [list(struct.unpack('<if', m.read(at + 8 * i, 8))) for i in range(11)]
            j = next((i for i, (q, _) in enumerate(rows) if q == p), 0)
            rows[j][1] = rows[0][1] if team else f32(pick(times))
            if team: rows[0], rows[j] = [rows[j][0], f32(pick(times))], [rows[0][0], rows[j][1]]
            for i, (q, t) in enumerate(rows):
                put(at + 8 * i, 'if', q, t), struct.pack_into('<if', given, board_at + 8 * i, q, t)
                if q != 255: put(lists + 149568 + 178 + q, 'B', i)
        first = struct.unpack('<i', m.read(lists + 149568 + 88, 4))[0]
        rest = pick((0, 0, r.randrange(1, 14), r.randrange(14, 32), r.randrange(17, 29), r.randrange(17, 29)))
        played = r.randrange(0, 30)
        if first != 255: does(first, pick((2, 2, 4, 7, 9, 10, 11, 18, 21)), -1, played, pick((0, played + rest, played + rest, played + rest)))
        owner = struct.unpack_from('<i', given, PLAYERS - 28)[0]
        if owner != 255 and owner not in [struct.unpack('<i', m.read(lists + 149568 + 88 * (owner > 10) + 8 * i, 4))[0] for i in range(11)]: continue   # the original's lists have everybody
        if owner != 255 and owner != first: does(owner, pick((2, 4, 8, 18, 18)), pick((26, 90, 91, 92, 93, 127, 128)), played, pick((0, played + rest)))
        elif owner != 255 and r.random() < 0.3: does(owner, 18, pick((26, 90, 91, 92, 93, 127, 128)), played, pick((0, played + rest)))
        if r.random() < 0.5:
            follows = pick((255, 0, 7, 7, first)) if owner == 255 else 255
            put(lists + 149564, 'i', follows), struct.pack_into('<i', given, PLAYERS - 24, follows)
        does(0, pick((2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 7, 8, 11, 61, 69)), -1, r.randrange(0, 30), r.randrange(0, 30))
        work = pick((62, 62, 63, 21, 5, 2))
        put(k.data(0) + 1488, 'i', work), struct.pack_into('<i', given, field(0, WORK), work)
        # The last touch, and what he has worked out so far.
        kind, since, now = pick((13, 13, 5, 5, 1, 2, 3, 16, 4, 7)), pick((r.randrange(0, 13), r.randrange(0, 90))), struct.unpack('<i', m.read(k.info + 4504, 4))[0]
        put(k.log, 'i', kind), put(k.log + 16, 'i', now - since), struct.pack_into('<2i', given, SINCE, since, kind)
        beaten, kept, last = (int(r.random() < 0.4), pick((r.randrange(0, 30), r.randrange(10, 80)))), pick((0, 0, 63, 21)), pick((r.randrange(0, 60), 59, r.randrange(0, 110), 249, 250))
        k.meant, k.special, k.answers = pick((255, 255, 0, 7)), r.random() < 0.1, {kick: (int(r.random() < 0.85), pick((r.randrange(1, 14), r.randrange(1, 30)))) for kick in (8, 9)}
        put(mind + 4905, 'B', beaten[0]), put(mind + 4908, 'i', beaten[1])
        put(k.minds[0] + 32, 'i', kept), put(k.minds[0] + 5164, 'i', k.soon), put(k.minds[0] + 4905, 'B', r.randrange(0, 2)), put(out + 4, 'i', last), m.write(out + 8, bytes(8))
        put(k.ball + 116, '3i', 0, 0, 0)
        clears = ask(CLEARS, k.circumstances, mind, out + 4, out + 8)
        ahead, kick = m.read(out + 8, 1)[0], ask(MAKESHIFT, k.circumstances)
        got = clears, ahead if clears else 0, kick, *(v for kind in (8, 9) for v in ((kind, k.asked[kind]) if kind in k.asked else (0, 0.0)))
        frames.append((bytes(given) + struct.pack('<7i4i', *beaten, kept, k.meant, k.soon, k.special, last, *k.answers[8], *k.answers[9]), struct.pack(OUT, *got)))
        seen['clears ' + k.zone] += clears; seen['ahead'] += got[1]; seen['makeshift'] += kick; seen['asks 8'] += 8 in k.asked; seen['asks 9'] += 9 in k.asked
    print(dict(sorted(seen.items())))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'save_clear', [frames], GIVEN, OUT, store, sections)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
