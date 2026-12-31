#!/usr/bin/env python3
"""What a goalkeeper can do about the ball, question by question, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_ways_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
save_ways.h, KeeperWays: a later catch, going to meet somebody who comes with the ball, a loose ball, fast balls, whether he holds it, which save suits its speed, snapping under it, seeing it off, whether he has it on a side of his at a penalty.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM2, UC_X86_REG_XMM3

from command_check import MatchFrames, compare, into_a_frame
from save_check import KEEPER, MORE, SECTION, WORLD, f32, three
from save_judge_check import BOARD, VIEW, Judge

LATER, TACKLES, LOOSE, FAST, KEEPS, TIMING, SNAPS, SEES_OFF, THERE = 0x14058BD90, 0x140587F40, 0x140587A60, 0x14058F220, 0x14058F430, 0x140586A10, 0x14058EC10, 0x140506BA0, 0x140590C90
EXPECTED, IN_FRONT, NEAR_ANGLE = 0x140A6C8F0, 0x1406EA340, 23
PLAYER = '10f11i'
GIVEN, OUT = '<' + KEEPER[1:] + MORE + '3f' + BOARD + VIEW + '7i', '<16i'
GAIT = struct.calcsize('<' + KEEPER[1:] + MORE + '3f' + BOARD) + 4 * 7   # in GIVEN: how fast he is sent


way = lambda p, q: f32(math.degrees(math.atan2(q[0] - p[0], q[2] - p[2])) % 360)


class Ways(Judge):
    """And true lists of who is how far from whom, for the questions that go through them."""

    flights = 'out', 'low', 'low', 'as made', 'in'

    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.made = m.synthetic('made', 256)
        m.define(self.made, bytes(256), 'made up', 'made up')
        self.near_angle = struct.unpack_from('<I', open(SECTION, 'rb').read(), 77664 + 4 * NEAR_ANGLE)[0]

    def situation(self) -> tuple[bytes, tuple]:
        r, m, put, pick, lists = self.r, self.m, self.bodies.put, self.r.choice, self.lists
        flip = lambda p: int(r.random() < p)
        s = self.make()
        scene, has = pick(self.flights), None
        if scene == 'out': self.goes_out(s)
        if scene == 'in': self.goes_in(s)
        self.alone = r.random() < (0.85 if scene == 'low' else 0.6)
        if self.alone:
            for p in s['others'][flip(0.5):]: put(self.data(p) + 1372, '3f', *self.away(s['place']))
        if scene == 'low': has = self.comes_low(s)
        more = bytearray(self.surround(s))
        put(self.stats[0] + 35, 'B', self.able.get(35, 60)), put(self.stats[0] + 34, 'B', self.able[34])
        view, body = self.view(s)
        given, board, view = bytearray(s['given']), bytearray(view[:struct.calcsize('<' + BOARD)]), view[struct.calcsize('<' + BOARD):]
        head, size = struct.calcsize('<4i3f'), struct.calcsize('<' + PLAYER)
        field = lambda p, i: head + size * p + 4 * i
        # Some more of what they do, and who has the ball.
        owner, following = pick((255, 255, 255, 0, 7, *s['others'])), pick((255, 0, 7, *s['others']))
        if has: owner = has
        put(lists + 155676, 'i', owner), put(lists + 149564, 'i', following), struct.pack_into('<2i', board, 0, owner, following), struct.pack_into('<i', board, 12, struct.unpack('<i', m.read(self.info + 4504, 4))[0])
        first = struct.unpack('<i', m.read(lists + 149568 + 88, 4))[0]
        if first != 255:
            action, row, touch, played = pick((2, 4, 4, 8, 9, 18, 18, 25)), pick((26, 90, 91, 92, 93, 127, 128, -1)), pick((0, 0, r.randrange(1, 60))), r.randrange(0, 40)
            state = self.table(6600, first)
            put(state + 1, 'B', action), put(state + 52, 'h', row), put(state + 26, '2h', played, touch)
            struct.pack_into('<5i', board, field(first, 10), action, 0, row, played, touch), struct.pack_into('<i', board, field(first, 16), 0)
        clip = pick((1845, 1894, 2233, 1366, r.randrange(1, 4390)))
        put(self.table(6600, 0) + 24, 'H', clip), struct.pack_into('<i', board, field(0, 11), clip)
        # The lists: everybody by his distance to the ball, and to him.
        places = [struct.unpack_from('<3f', board, field(p, 0)) for p in range(22)]
        square = lambda a, b: f32(f32(f32(a[2] - b[2]) ** 2) + f32(f32(a[0] - b[0]) ** 2))
        rows, board_of, side = {}, self.bodies.board, s['side']
        for team in (0, 1):
            order = sorted((square(places[p], places[0]), p) for p in range(11 * team, 11 * team + 11))
            for i, (far, p) in enumerate(order): put(lists + 142924 + 88 * team + 8 * i, 'if', p, far), put(lists + 142924 + 178 + p, 'B', i)
            rows[team] = order
        board_of.fill()
        struct.pack_into('<2f', given, 80 + 4 * 14, board_of.from_ball(0), board_of.from_goal(0, -side))
        other_goal, to_goal = struct.unpack_from('<f', more, 4 * 18)[0], struct.unpack_from('<f', more, 4 * (18 + 9))[0]   # these stay made up
        put(lists + (142436 if side > 0 else 141948), 'f', other_goal), put(lists + (141536 if side > 0 else 141544), 'f', to_goal)
        for p in range(1, 22): put(lists + 141524 + 5800 + 4 * p, 'f', way(places[0], places[p]))
        root = lambda v: f32(math.sqrt(v))
        far = {p: square for order in rows.values() for square, p in order}
        nearest = rows[1][0]
        at_ball = first if first != 255 else None
        struct.pack_into('<f', given, 80 + 4 * 12, body), struct.pack_into('<2i', more, 4 * 11, *(int(t) for t in self.first_times))
        struct.pack_into('<4f', more, 4 * (18 + 4), root(board_of.squared(0)), root(board_of.squared(at_ball)) if at_ball is not None else 0.0, root(nearest[0]), root(far[owner]) if owner != 255 else 0.0)
        struct.pack_into('<i', more, 4 * 13, owner != 255)
        struct.pack_into('<f', more, 4 * (18 + 8), struct.unpack_from('<f', board, field(owner, 9))[0] if owner != 255 else 0.0)
        m.mu.reg_write(UC_X86_REG_XMM2, 0), m.mu.reg_write(UC_X86_REG_XMM3, self.near_angle ^ 0x80000000)   # at any distance; from this angle on
        rival = m.call(IN_FRONT, self.his, 0, 0, 0, self.near_angle).rax & 0xFF
        struct.pack_into('<f', given, 80 + 4 * 24, rival != 255)
        if rival != 255: struct.pack_into('<6f', given, 80 + 4 * 26, *struct.unpack_from('<6f', board, field(rival, 0)))
        near_way = struct.unpack('<f', m.read(lists + 141524 + 5800 + 4 * nearest[1], 4))[0]
        view = bytearray(view)
        struct.pack_into('<f', view, 4 * 18 + 4, near_way)
        may, may_pick = flip(0.9), flip(0.9)
        put(lists + 152058, '4B', may, 0, may_pick, 0)
        asked = pick((0, r.randrange(0, 20))), pick((r.randrange(0, 82), 81)), pick((r.randrange(0, 60), r.randrange(0, 20))), flip(0.4), flip(0.3)
        return bytes(given) + bytes(more) + bytes(board) + bytes(view) + struct.pack('<7i', may, may_pick, *asked), asked

    def goes_out(self, s: dict) -> None:
        """The ball flies past his goal, or into it."""
        r, pick, side = self.r, self.r.choice, s['side']
        half, post = self.half
        flies, start = r.randrange(6, 40), (-side * (half - r.uniform(1, 16)), r.uniform(0.11, 1.5), r.uniform(-9, 9))
        end = -side * half, pick((r.uniform(0.11, 4), 0.11, r.uniform(2.3, 3.7))), pick((-1, 1)) * (post + pick((r.uniform(-1.3, 0.4), r.uniform(0.5, 9))))
        # He stands between the ball and the goal, or before the line and looks at the ball, along the line or into his goal.
        place = three(-side * (half - r.uniform(0, 5)), 0, r.uniform(-9, 9))
        self.stands(s, start, end, flies, place, pick((way(place, start), 90 if side > 0 else 270, 270 if side > 0 else 90)) + r.uniform(-12, 12))

    def goes_in(self, s: dict) -> None:
        """A shot into the goal that is slow enough for a penalty's question, and he stands on the line."""
        r, pick, side = self.r, self.r.choice, s['side']
        half, post = self.half
        place = three(-side * (half - pick((r.uniform(0, 0.6), r.uniform(0, 3)))), 0, r.uniform(-1, 1) * pick((0.5, 0.5, post)))
        start, kmh = (-side * (half - pick((11, r.uniform(2, 11)))), 0.11, r.uniform(-1, 1) * pick((0.2, 4))), r.uniform(30, 75)
        end = -side * half, r.uniform(0.11, 2.4), r.uniform(-1, 1) * (post + 0.3)
        self.stands(s, start, end, max(2, round(math.dist(start, end) / (kmh / 3.6) * self.bodies.rate)), place, (90 if side < 0 else 270) + r.uniform(-1, 1) * pick((5, 30)))

    def comes_low(self, s: dict) -> int | None:
        """A low ball rolls to him or past him; an opponent may have it, who is returned."""
        r, pick, side = self.r, self.r.choice, s['side']
        half, _ = self.half
        place, off = three(-side * (half - r.uniform(0.3, 14)), 0, r.uniform(-14, 14)), r.uniform(0, 360)
        out = lambda far, to: tuple(v + far * w for v, w in zip(place, (math.sin(math.radians(to)), 0, math.cos(math.radians(to)))))
        straight = r.random() < 0.6   # at him, and he looks at it
        start, kmh = out(r.uniform(0.9, 4), off) if straight else out(r.uniform(0.6, 7), off), r.uniform(3, 45) if straight else r.uniform(1, 80)
        end = out(r.uniform(0, 0.4), off) if straight else out(r.uniform(0, 1.6), off + r.uniform(-120, 120))
        height = pick((0.11, 0.11, r.uniform(0.11, 1.3)))
        flies = max(1, round(math.dist(start, end) / (kmh / 3.6) * self.bodies.rate))
        self.stands(s, (start[0], height, start[2]), (end[0], pick((height, 0.11)), end[2]), flies, place, off + r.uniform(-1, 1) * (10 if straight else pick((15, 60))))
        if r.random() < 0.4: return None
        owner, at = pick(s['others']), out(math.dist(start, place) + r.uniform(0.2, 1.2), off + r.uniform(-8, 8))
        runs = r.uniform(0, 0.12) / math.dist(at, place)
        self.bodies.put(self.data(owner) + 1372, '3f', *at), self.bodies.put(self.data(owner) + 1396, '3f', *((a - b) * runs for a, b in zip(place, at)))
        return owner

    def stands(self, s: dict, start: tuple, end: tuple, flies: int, place: tuple, facing: float) -> None:
        """The ball flies from there to there and on; where he stands and faces."""
        put, side, rate, facing = self.bodies.put, s['side'], self.bodies.rate, f32(facing % 360)
        points = [three(*(a + (b - a) * n / flies for a, b in zip(start, end))) for n in range(80)]
        points = [three(x, max(0.11, y), z) for x, y, z in points]
        velocity = three(*((b - a) * rate for a, b in zip(points[0], points[1])))
        for n in range(250): put(self.ball + 136 + 40 * n, '3f', *points[min(n, 79)])
        put(self.ball + 10568, '3f', *velocity)
        goal = (-side * self.half[0], 0, 0)
        given = bytearray(s['given'])
        for at, values in ((3, place), (9, (facing,)), (32, velocity), (38, [v for p in points for v in p] + [*place, facing])): struct.pack_into(f'<{len(values)}f', given, 80 + 4 * at, *values)
        put(self.his + 8, '3f', *place), put(self.his + 20, '3f', *(a - b for a, b in zip(place, s['moves']))), put(self.his + 32, '2f', facing, facing)
        ahead = math.radians(facing)
        x, z = s['moves'][0], s['moves'][2]
        put(self.his + 15156, '3f', f32(x * math.cos(ahead) - z * math.sin(ahead)), 0, f32(x * math.sin(ahead) + z * math.cos(ahead)))
        s.update(given=bytes(given), place=place, begins=place, facing=facing, from_goal=way(goal, place))


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Ways(m, r), [], collections.Counter()
    put, out, data = k.bodies.put, k.made, k.data(0)
    whole = lambda at, kind='i': struct.unpack('<' + kind, m.read(at, struct.calcsize(kind)))[0]

    def ask(at: int, *args: int) -> int:
        done = m.call(at, *args)
        if not done.ok: sys.exit(f'the original stopped in {at:#x}: ' + done.stop)
        return done.rax & 0xFF

    for _ in range(int(count)):
        given, (waits, last, frame, passes, late) = k.situation()
        place, step = (struct.unpack('<3f', m.read(data + at, 12)) for at in (1372, 1396))
        ask(EXPECTED, data, out + 64)
        put(out + 80, '3f', *(f32(f32(waits * b) + a) for a, b in zip(place, step))), put(out + 96, 'i', waits), put(out + 100, 'i', struct.unpack_from('<i', given, GAIT)[0])
        put(out + 104, 'i', last), put(out + 108, 'B', 0), put(out + 112, 'i', 0), put(out + 109, 'B', passes)
        got = [ask(LATER, out, out + 4, out + 96, out + 80, out + 64, whole(data + 1364, 'I'), out + 100, out + 104, out + 116, out + 117, out + 108, k.circumstances, k.decided), whole(out), whole(out + 108, 'B')]
        got += [ask(TACKLES, out, k.circumstances), whole(out)]
        can = ask(LOOSE, out, k.circumstances)
        got += [can, whole(out) if can else -1]
        got += [ask(FAST, k.bodies.shared, 0, frame), ask(KEEPS, k.bodies.shared, 0, frame), ask(TIMING, k.bodies.shared, 0, frame, 0, out + 112), whole(out + 112)]
        put(out + 8, 'h', 0)
        got += [ask(SNAPS, out, out + 8, k.circumstances, out + 109), whole(out), whole(out + 8, 'h')]
        got += [ask(SEES_OFF, k.circumstances, late, frame)]
        m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', 180 * late))[0])
        got += [ask(THERE, k.circumstances, 0, 0, out + 120, out + 124, 1)]
        for name, at in (('later', 0), ('beaten', 2), ('tackle', 3), ('loose', 5), ('fast', 7), ('holds', 8), ('snap', 11), ('sees off', 14), ('has it there', 15)): seen[name] += got[at]
        seen['tackle not yet'] += not got[3] and got[4] >= 0; seen['snap not yet'] += not got[11] and got[12] >= 0; seen[f'suits {got[9]}'] += 1; seen['waits'] += got[10] > 0
        frames.append((given, struct.pack(OUT, *got)))
    print(dict(sorted(seen.items())))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'save_ways', [frames], GIVEN, OUT, store, sections)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
