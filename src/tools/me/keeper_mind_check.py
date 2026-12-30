#!/usr/bin/env python3
"""What a goalkeeper decides in a frame, against the original's function, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_mind_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
keeper_mind.h, decide_keeper against 0x142104C90. The save he would choose, the plan of a run, coming out and what he does at a penalty get made-up answers.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import WORLD, f32
from save_judge_check import OTHERS, Judge

MIND, CHOOSES, PLANS_RUN, COMES_OUT, PENALTY, SQUAD, OF_PLAYER = 0x142104C90, 0x142112A50, 0x14210AAD0, 0x142115100, 0x142114940, 0x140A489D0, 0x140A3AF90
POINTS = 120
GIVEN = '<' + '27i' + '17f' + '6i4f' + 22 * '3f3ff5i' + f'{3 * POINTS}f'
OUT = '<13i4f'
direction = lambda a, b: math.degrees(math.atan2(b[0] - a[0], b[2] - a[2])) % 360


class Minds(Judge):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.made = m.synthetic('made', 64)
        m.define(self.made, bytes(64), 'made up', 'made up')
        self.member = m.call(OF_PLAYER, m.call(SQUAD, self.bodies.registry, 0).rax, 0).rax
        self.asked = collections.Counter()
        put, reg = self.bodies.put, m.reg

        def decides(name: str, order: str) -> None:
            tasks = self.answers[name]
            task = tasks[min(self.asked[name], len(tasks) - 1)]
            self.asked[name] += 1
            if name == 'choose': self.asked['ready', struct.unpack('<i', m.read(reg(order) + 8, 4))[0]] += 1
            if task >= 0: put(reg(order) + 8, 'i', task)
        def runs(e) -> None: self.asked['plan'] += 1; put(reg('r8') + 4836, 'f', self.answers['waits'])
        def comes(e) -> None: decides('comes', 'rcx'), put(reg('r9') + 5140, '3f', *self.answers['to']), put(reg('r9') + 5026, 'B', self.answers['out'])
        m.replace(CHOOSES, lambda e: decides('choose', 'rcx')), m.replace(PENALTY, lambda e: decides('penalty', 'rcx')), m.replace(PLANS_RUN, runs), m.replace(COMES_OUT, comes)
        m.replace(OTHERS, lambda e: reg('rax', self.answers['others'])), m.mu.ctl_flush_tb()

    def situation(self) -> bytes:
        r, m, put, pick = self.r, self.m, self.bodies.put, self.r.choice
        flip = lambda p: int(r.random() < p)
        three = lambda *v: tuple(f32(x) for x in v)
        near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
        half, post = self.half
        side = pick((1, -1))
        goal, inside = (f32(-side * half), 0, 0), lambda far, z: three(-side * (half - far), 0, z)
        scene = pick(('shot', 'shot', 'shooter', 'shooter', 'shooter', 'deflection', 'plain'))
        calm = scene == 'shooter' and flip(0.75)   # nothing else is going on
        tasks = lambda: pick((-1, 0, 62, 62, 67, 68, 70, 71, 72, 74, 77, 80, 85, 21))
        self.answers = {'choose': (tasks(), tasks()), 'comes': (pick((-1, -1, 62, 0)),), 'penalty': (pick((-1, 77, 83, 70)),), 'waits': f32(pick((r.uniform(-2, 2), r.uniform(0, 30)))),
                        'out': flip(0.5), 'to': inside(pick((r.uniform(-1, 20), 16.5)), r.uniform(-25, 25)), 'others': flip(0.15)}
        self.asked.clear()

        # He, and the ball: a shot at the goal, one about to be made, one that has been deflected near him.
        place = inside(r.uniform(-0.3, pick((3, 20))), r.uniform(-1, 1) * pick((3, 25)))
        start = three(-side * (half - r.uniform(-0.5, 28)), r.uniform(0.11, pick((0.3, 2))), r.uniform(-16, 16))
        end = three(-side * (half + pick((0.05, 1, 8))), r.uniform(0.11, pick((2.5, 5))), r.uniform(-1, 1) * (post + pick((-0.5, 1, 4))))
        flies = r.randrange(3, 70)
        if scene == 'deflection':
            to = near(place, r.uniform(0.6, 1.9))
            start, end, flies = three(place[0] + side * r.uniform(1, 8), r.uniform(0.8, 1.6), place[2] + r.uniform(-4, 4)), (to[0], 0.11, to[2]), r.randrange(6, 40)
        elif scene in ('shooter', 'plain'): end, flies = three(*(v + r.uniform(-2, 2) for v in (start[0],)), r.uniform(0.11, pick((0.4, 2.2))), start[2] + r.uniform(-2, 2)), 60
        points = [three(*(a + (b - a) * n / flies for a, b in zip(start, end))) for n in range(POINTS)]
        points = [three(x, max(0.11, y), z) for x, y, z in points]
        for n in range(250): put(self.ball + 136 + 40 * n, '3f', *points[min(n, POINTS - 1)])
        velocity = three(*((b - a) * self.bodies.rate for a, b in zip(points[0], points[1])))
        bounce = pick((0, r.randrange(1, 90)))
        put(self.ball + 10568, '3f', *velocity), put(self.ball + 116, 'i', bounce)

        # Everybody. In a scene with a shooter an opponent has the ball before the goal, and he stands on the line between.
        other = 11 + r.randrange(0, 11)
        owner, following, taker = pick((other, other, 255) if scene == 'shooter' else (255, 255, 255, 0, 5, other)), pick((other, other, 255, 7)), pick((other, 255, 6))
        if scene == 'shooter':
            place = three(*(p + (g - p) * k for k in (r.uniform(0.3, 0.98),) for p, g in zip((start[0], 0, start[2]), goal)))
            place = near(place, pick((0.1, 0.6, 2)))
            if calm: place = three(start[0] + (goal[0] - start[0]) * (k := r.uniform(0.35, 0.95)), 0, start[2] * (1 - k) + r.uniform(-0.5, 0.5))
        aim = pick((place, near(place, 0.5), near(place, 5)))
        next_place = near(points[r.randrange(0, 40)], pick((0.3, 4)))
        players = []
        facing = f32((direction(place, points[10]) + r.uniform(-1, 1) * pick((10, 10 if calm else 60, 60 if calm else 180))) % 360)
        for p in range(22):
            at = place if p == 0 else three(points[0][0] + r.uniform(-0.8, 0.8), 0, points[0][2] + r.uniform(-0.8, 0.8)) if p == other else near(points[0], 25)
            faces = facing if p == 0 else f32((direction(at, goal) + r.uniform(-1, 1) * pick((20, 60, 60 if calm else 180))) % 360)
            action = pick((2, 2, 2, 3, 56, 58, 61, 69, 71)) if p == 0 else pick((8, 9, 10, 10, 54, 2) if scene == 'shooter' else (2, 4, 7, 8, 9, 10, 54))
            played = r.randrange(0, 30)
            if calm and p == 0: action = pick((2, 2, 2, 3, 71))
            touch, height, work = pick((0, played + r.randrange(0, 34), played + r.randrange(0, 34), r.randrange(1, 60))) if not calm or flip(0.2) else played + r.randrange(8, 27), r.randrange(165, 205), pick((0, 5, 62, 62, 63, 63, 63, 67, 70, 71, 74, 75, 77, 77, 85)) if p == 0 else 1
            data = self.data(p)
            put(data + 1372, '3f', *at), put(data + 1364, 'f', faces), put(data + 1488, 'i', work), put(self.stats[p] + 49, 'B', height)
            put(self.table(6600, p) + 1, 'B', action), put(self.table(6600, p) + 26, '2h', played, touch)
            if p == 0: put(data + 4, 'B', 1), put(data + 24, '3f', *aim)
            players.append((*at, *(aim if p == 0 else at), faces, action, played, touch, height, work))
        # The lists: how far from the ball and from his goal, and who is there first.
        lists = self.lists
        square = lambda a, b: f32(f32(f32(a[2] - b[2]) ** 2) + f32(f32(a[0] - b[0]) ** 2))
        for at, middle in ((149260, points[0]), (141548 if side > 0 else 142036, goal)):
            for team in (0, 1):
                order = sorted((square(players[p], middle), p) for p in range(11 * team, 11 * team + 11))
                for i, (far, p) in enumerate(order): put(lists + at + 88 * team + 8 * i, 'if', p, far), put(lists + at + 178 + p, 'B', i)
        for p in range(22): put(lists + (141948 if side > 0 else 142436) + 4 * p, 'f', f32(direction(goal, players[p])))
        first = f32(pick((r.uniform(0, 60), 90, 400)))
        put(lists + 149568 + 88, 'if', 14, first), put(lists + 155676, 'i', owner), put(lists + 149564, 'i', following), put(lists + 149548, '3f', *next_place)

        # What the match and the user say, and what was before.
        now, reaction = r.randrange(1, 4000), pick((0, 0, 0, 1, r.randrange(1, 20)))
        user, listens, command = flip(0.2), flip(0.7), pick((0, 0, 59, 15, 128 + 59, 250))
        steered, bound = int(user and listens), int(listens and command < 0xF8 and command & 0x7F in (15, 59))
        put(self.users + 32, 'i', 0 if user else 9), put(self.made, 'B', command), put(self.circumstances + 40, 'Q', self.made if listens else 0)
        if calm: reaction, steered, bound = 0, 0, 0; put(self.users + 32, 'i', 9), put(self.circumstances + 40, 'Q', 0)
        kind = 5 if scene == 'deflection' else pick((1, 2, 3, 4, 5, 8, 10, 10, 10, 16))
        by, to, ago, restart = pick((0, 0, 5, 11, 14)), pick((0, 0, 4, 9)), pick((0, 0, 3, 20)), pick((0, 0, 0, 0, 0, 5, 6))
        if calm: ago, restart = 20, 0
        marks = pick((0, 0, 1 << 12, 1 << 13, 1 << 15, 1 << 17, r.randrange(0, 1 << 20)))
        aimed = pick((0, 0, 1))
        touched = tuple(int(16 * v) / 16 for v in (points[0][0] + r.uniform(-1, 1) * pick((1, 8, 20)), pick((0.5, 1.1, 1.5)), points[0][2] + r.uniform(-1, 1) * pick((1, 8))))
        put(self.log, '3i', kind, by // 11, by % 11), put(self.log + 16, 'i', now - ago), put(self.log + 28, 'i', restart), put(self.log + 56, '2i', *((marks, 0) if kind == 5 else (aimed, to)))
        put(self.log + 80, '3h', *(int(16 * v) for v in touched))
        meant = 255 if kind == 5 else 11 * aimed + to
        may, phase, state, restarts = flip(0.85), pick((1, 1, 1, 1, 1, 2, 3)), pick((0,) * 12 + (9,)), pick((0,) * 9 + (5, 6))
        if calm: phase, state = 1, 0
        put(lists + 152058, '2B', may, 0), put(self.info + 4504, 'i', now), put(self.info + 4460, 'i', phase), put(self.info + 4456, 'i', state), put(self.info + 5460, 'i', restarts), put(self.info + 5948, 'i', taker)
        at_once, busy, keeps, ability, shot, trunk = flip(0.06), flip(0.05), flip(0.93), pick((45, 50, r.randrange(40, 100), 99)), r.randrange(0, 8), f32((facing + r.uniform(-1, 1) * pick((5, 80))) % 360)
        squad = self.squad[0]
        put(squad + 1700, 'i', reaction), put(squad + 242, 'B', at_once), put(squad + 596, 'b', side), put(self.table(6600, 0) + 325, 'B', busy), put(self.member + 57, 'B', keeps)
        put(self.stats[0] + 22, 'B', ability), put(self.data(0) + 1544, 'i', shot), put(self.data(0) + 1368, 'f', trunk)
        begun, waits, one_height, out, before = flip(0.25), f32(r.uniform(-1, 20)), pick((0, 0, 1, 5)), flip(0.5), inside(r.uniform(5, 20), 0)
        mind = self.minds[0]
        put(mind + 4808, 'B', begun), put(mind + 4836, 'f', waits), put(mind + 5012, 'i', one_height), put(mind + 5009, '2B', 0, 0), put(mind + 5016, 'B', 0), put(mind + 5019, 'B', 0), put(mind + 5025, '2B', 0, out), put(mind + 5140, '3f', *before)
        put(self.circumstances + 72, 'B', 1), put(self.order + 8, 'i', 99), put(self.decided + 6555, '2B', 1, 7)
        a = self.answers
        return struct.pack(GIVEN, steered, bound, reaction, may, phase, now, owner, following, kind, by // 11, now - ago, restart, meant, marks if kind == 5 else 0, by == 0, shot, restarts, taker, state == 9, at_once, busy, keeps, ability,
                           begun, one_height, out, bounce, *next_place, *touched, trunk, side, square(place, points[0]), first, waits, *before, *velocity,
                           *a['choose'], *a['comes'], *a['penalty'], a['out'], a['others'], a['waits'], *a['to'], *(v for p in players for v in p), *(v for p in points for v in p))


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Minds(m, r), [], collections.Counter()
    for _ in range(int(count)):
        given = k.situation()
        done = m.call(MIND, k.order, k.circumstances, k.decided, k.minds[0])
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        whole = lambda at, kind='i': struct.unpack('<' + kind, m.read(at, struct.calcsize(kind)))
        task, mind = whole(k.order + 8)[0], k.minds[0]
        out = task, *whole(k.decided + 6555, '2B'), *whole(mind + 4808, 'B'), *whole(mind + 5012), *whole(mind + 5009, '2B'), *whole(mind + 5016, 'B'), *whole(mind + 5026, 'B'), *(k.asked[n] for n in ('choose', 'plan', 'comes', 'penalty'))
        seen[task] += 1
        for name in ('choose', 'plan', 'comes', 'penalty'): seen[name] += k.asked[name]
        seen['holds the line'] += out[7]
        seen['gets ready'] += k.asked['ready', 85]
        seen['waits for the run'] += out[3]
        frames.append((given, struct.pack(OUT, *out, *whole(mind + 4836, 'f'), *whole(mind + 5140, '3f'))))
    print({str(n): seen[n] for n in sorted(seen, key=str)})
    return compare(library, 'keeper_mind', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
