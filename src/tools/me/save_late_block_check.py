#!/usr/bin/env python3
"""The late block of a goalkeeper against the original's function, with made-up shots from near inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_late_block_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
save_late_block.h: whether he throws himself in the way, when and where.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import KEEPER, MORE, SECTION, WORLD, f32, three
from save_judge_check import BOARD
from save_ways_check import GIVEN, PLAYER, Ways, way

LATE = 0x140588CA0
HEAD = 80 + 4 * 11                                       # in GIVEN: how high his head is
REACTION = struct.calcsize('<' + KEEPER[1:] + MORE + '3f' + BOARD) + 4 * 3
PLAYERS = struct.calcsize('<' + KEEPER[1:] + MORE + '3f' + '4i3f')


class Shots(Ways):
    flights = 'out', 'out', 'out', 'out', 'out', 'as made'

    def goes_out(self, s: dict) -> None:
        """A shot that is at him within half a second, at his goal, past it, or into him; he is on his line, comes out or runs back. One of them ends beside a post that he is near."""
        r, pick, side = self.r, self.r.choice, s['side']
        half, post = self.half
        scene = pick(('line', 'line', 'line', 'out', 'out', 'back', 'post'))
        deep = r.uniform(0, 2.5) if scene in ('line', 'post') else r.uniform(0, 11)
        place = three(-side * (half - deep), 0, r.uniform(-4, 4) if r.random() < 0.8 else r.uniform(-14, 14))
        kmh, aside = pick((r.uniform(60, 130), r.uniform(20, 70))), r.uniform(-70, 70)
        far = max(1, kmh / 3.6 * r.randrange(4, 24) / self.bodies.rate)   # until it is at him
        out = math.radians((90 if side > 0 else 270) + aside)
        start = place[0] + far * math.sin(out), pick((0.11, 0.11, r.uniform(0.11, 1.5))), place[2] + far * math.cos(out)
        end = -side * half, pick((0.11, r.uniform(0.11, 2.5), r.uniform(2.3, 4))), pick((r.uniform(-post, post), r.uniform(-post, post), place[2] + r.uniform(-2.5, 2.5), pick((-1, 1)) * (post + r.uniform(-0.3, 4))))
        flies = max(1, round(math.dist(start, end) / (kmh / 3.6) * self.bodies.rate))
        front = pick((way(place, start), way(place, start), way(place, start) + r.uniform(-60, 60), 90 if side > 0 else 270, 270 if side > 0 else 90, r.uniform(0, 360)))
        if scene == 'post':
            at, flies = pick((-1, 1)), r.randrange(20, 27)
            place, end = three(-side * (half - r.uniform(0, 1.2)), 0, at * (post - r.uniform(0.3, 3))), (end[0], pick((0.11, r.uniform(0.11, 1.5))), at * (post + r.uniform(0, 0.8)))
            start = end[0] + side * r.uniform(4, 16), start[1], at * r.uniform(-4, 10)
            front = way(place, start)
        elif scene == 'back':                             # towards his goal
            fast, goes = r.uniform(5, 28) / 3.6 / self.bodies.rate, math.radians(270 if side > 0 else 90)
            goes = math.atan2(-side * half - place[0], r.uniform(-post, post) - place[2]) if deep > 1 else goes
            s['moves'] = three(math.sin(goes) * fast, 0, math.cos(goes) * fast)
            given = bytearray(s['given'])
            struct.pack_into('<3f', given, 80 + 4 * 6, *s['moves']), self.bodies.put(self.order + 92, '3f', *s['moves'])
            s['given'], front = bytes(given), math.degrees(goes) + r.uniform(-30, 30)
        self.stands(s, start, end, flies, place, front + r.uniform(-12, 12))


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Shots(m, r), [], collections.Counter(), r.choice
    put, out = k.bodies.put, k.made
    size = struct.calcsize('<' + PLAYER)
    for _ in range(int(count)):
        given = bytearray(k.situation()[0])
        if r.random() < 0.4:
            reaction = pick((0, r.randrange(1, 12)))
            put(k.squad[0] + 1700, 'i', reaction), struct.pack_into('<i', given, REACTION, reaction)
        put(k.table(6600, 0) + 200, 'f', struct.unpack_from('<f', given, HEAD)[0])
        put(k.stats[0] + 36, 'B', k.able[36])
        # The lists of the distances to both goals, of the ball and of everybody.
        places = [struct.unpack_from('<3f', given, PLAYERS + size * p) for p in range(22)]
        ball = struct.unpack('<3f', m.read(k.ball + 136, 12))
        square = lambda a, b: f32(f32(f32(a[2] - b[2]) ** 2) + f32(f32(a[0] - b[0]) ** 2))
        for i, x in enumerate((-k.half[0], k.half[0])):
            goal, at = (f32(x), 0.0, 0.0), k.lists + (141548, 142036)[i]
            put(k.lists + 141532 + 8 * i, 'f', square(ball, goal))
            for team in (0, 1):
                for j, (far, p) in enumerate(sorted((square(places[p], goal), p) for p in range(11 * team, 11 * team + 11))): put(at + 88 * team + 8 * j, 'if', p, far), put(at + 178 + p, 'B', j)
        nearest = struct.unpack('<i', m.read(k.lists + 149260 + 88, 4))[0]
        if r.random() < 0.15:                             # he is just about to kick
            action, played = pick((8, 9, 10)), r.randrange(0, 20)
            touch = played + r.randrange(0, 30)
            put(k.table(6600, nearest) + 1, 'B', action), put(k.table(6600, nearest) + 26, '2h', played, touch)
            at = PLAYERS + size * nearest + 4 * 10
            struct.pack_into('<i', given, at, action), struct.pack_into('<2i', given, at + 12, played, touch)
        m.write(out, bytes(64))
        done = m.call(LATE, out, k.circumstances, out + 8, out + 24, out + 25, out + 26)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        can = done.rax & 0xFF
        got = struct.unpack('<i4x3f4x3B', m.read(out, 27))
        frames.append((bytes(given), struct.pack('<5i3f', 1, got[0], got[4], got[5], got[6], *got[1:4]) if can else bytes(32)))
        seen['blocks' if can else 'does not'] += 1
        if can: seen['at the line'] += got[4]; seen['close'] += got[5]; seen['other close'] += got[6]
    print(dict(sorted(seen.items())))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'save_late_block', [frames], GIVEN, '<5i3f', store, sections)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
