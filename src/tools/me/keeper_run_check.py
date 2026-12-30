#!/usr/bin/env python3
"""A goalkeeper's run for a save, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_run_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
keeper_run.h: saving_run against 0x1409E77E0 (where he runs), 0x1409E80F0 (how fast), 0x1409E75E0 (what he looks at) and 0x1409E7EF0, with the plan of the frame before; then plan_saving_run against 0x14210AAD0.
How soon he would be somewhere, the saves that he could make from there and whether others are at the ball first get made-up answers; what he asks for is compared.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import WORLD, f32
from save_judge_check import BOARD, OTHERS
from keeper_place_check import Places, beyond, degrees, three

PLANS, TARGET, PACE, LOOKS, EASES, HIGH = 0x14210AAD0, 0x1409E77E0, 0x1409E80F0, 0x1409E75E0, 0x1409E7EF0, 0x1405082D0
REACH, DIPS, NOW, CATCH, PARRY, PUNCH = 0x1406B9270, 0x140509E10, 0x14058BCF0, 0x14058BD90, 0x14058C910, 0x14058E700
POINTS = 160
RUN = '2i3f3ff4i'                                  # SavingRun
GIVEN = '<' + BOARD + f'{3 * POINTS}f3f' + 'fi3f3fi3f' + '5i' + RUN + 'i' + 'f7i3i'
OUT = '<i3f2i3f2i' + RUN + '2i7fi2i'
FIELDS = ((4808, 'B'), (4860, 'B'), (4812, '3f'), (4824, '3f'), (4836, 'f'), (4861, 'B'), (4856, 'i'), (4862, 'B'), (4864, 'i'))   # of SavingRun in the original's memory of him


class Runs(Places):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        put, whole, reg, stack = self.bodies.put, self.whole, m.reg, lambda n: m.pointer(m.reg('rsp') + 0x28 + 8 * n)
        self.thing = m.synthetic('saving run', 64)
        m.define(self.thing, bytes(64), 'made up', 'made up')
        self.answers = {}

        def reach(e) -> None:
            to, a = whole(stack(0), '3f'), self.answers
            stops, looks = stack(1) & 0xFF, stack(2) & 0xFF
            far = math.sqrt((to[0] - self.place[0]) * (to[0] - self.place[0]) + (to[2] - self.place[2]) * (to[2] - self.place[2]))
            self.count += 1
            frames = a['least'] + int(far * a['per_metre'] * (6 - (reg('r9') & 0xFFFFFFFF))) + 5 * stops + 3 * looks
            put(reg('rdx'), 'f', (frames + 0.5) / 54), reg('rax', int(far <= 45))
        def judged(which: int, frame: int, place: int, step: int, facing: int, gait: int, waits: int, last: int) -> None:
            self.judged |= 1 << which
            self.asked_for = (*whole(place, '3f'), *whole(step, '3f'), struct.unpack('<f', struct.pack('<I', facing & 0xFFFFFFFF))[0], whole(gait)[0], whole(waits)[0], whole(last)[0])
            put(frame, 'i', self.answers['frame'][which]), reg('rax', self.answers['can'] >> which & 1)
        def catch(e) -> None: put(reg('rdx'), 'i', self.answers['meets']), put(stack(6), 'B', self.answers['beaten']), judged(0, reg('rcx'), reg('r9'), stack(0), stack(1), stack(2), reg('r8'), stack(3))
        def punch(e) -> None: judged(1, reg('rcx'), reg('r9'), stack(0), stack(1), stack(2), reg('r8'), reg('rdx'))
        def parry(e) -> None: judged(2, reg('rcx'), stack(1), stack(2), stack(3), stack(4), stack(0), reg('r9'))
        def now(e) -> None: self.judged |= 8; self.last_look = whole(reg('r9'))[0]; put(reg('rcx'), 'i', self.answers['now']), reg('rax', self.answers['settled'])
        for at, f in ((REACH, reach), (CATCH, catch), (PUNCH, punch), (PARRY, parry), (NOW, now)): m.replace(at, f)
        m.replace(DIPS, lambda e: reg('rax', self.answers['dips'])), m.replace(OTHERS, lambda e: reg('rax', self.answers['others'])), m.mu.ctl_flush_tb()

    def ball_and_he(self, side: int) -> tuple[list, tuple]:
        """A ball on its way to his goal line, hard or slow, low or high, and he somewhere between; some go wide, some fall short."""
        r, pick, (half, post) = self.r, self.r.choice, self.half
        start = [half - pick((r.uniform(1, 12), r.uniform(8, 35), r.uniform(20, 60))), pick((0.11, r.uniform(0.11, 2))), r.uniform(-1, 1) * pick((3, 15, 30))]
        to = [half + pick((0, 0, 3)), r.uniform(-1, 1) * (post + pick((-0.5, 1, 6)))]
        flies = pick((r.randrange(8, 50), r.randrange(30, 140)))                          # frames to the line
        lands = pick((r.uniform(0.2, 2.6), r.uniform(0.2, 2.6), r.uniform(2, 6), 0.11))    # how high it is there
        dx, dz = (to[0] - start[0]) / flies, (to[1] - start[2]) / flies
        up = pick(((lands - start[1]) / flies * 54 + 9.8 / 54 / 2 * flies, (lands - start[1]) / flies * 54 + 9.8 / 54 / 2 * flies, 0, r.uniform(0, 14)))
        at, out = list(start), []
        for _ in range(POINTS):
            out.append(three(-side * at[0], at[1], at[2]))
            at[0] += dx; at[2] += dz; at[1] += up / 54; up -= 9.8 / 54
            if at[1] < 0.11: at[1], up = 0.11, -up * 0.55 if up < -1.5 else 0
        way, behind = r.uniform(0, 1), (-side * half, 0, 0)
        on = out[r.randrange(0, POINTS)]
        near = lambda p, wide: three(p[0] + r.uniform(-wide, wide), 0, p[2] + r.uniform(-wide, wide))
        he = pick((near(behind, 1), near((-side * (half - r.uniform(0, 6)), 0, r.uniform(-post, post)), 1), near((behind[0] + (out[0][0] - behind[0]) * way, 0, out[0][2] * way), 1.5), near(on, 0.4), near(on, 3),
                   near((-side * (half - r.uniform(4, 25)), 0, r.uniform(-8, 8)), 2)))
        return out, he

    def case(self) -> tuple[bytes, bytes]:
        r, m, put, whole, lists, pick = self.r, self.m, self.bodies.put, self.whole, self.lists, self.r.choice
        flip = lambda p: int(r.random() < p)
        near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
        side, half, post = pick((1, -1)), *self.half
        path, place = self.ball_and_he(side)
        self.place, ball, goal = place, path[0], (f32(-side * half), 0, 0)
        for n in range(250): put(self.ball + 136 + 40 * n, '3f', *path[min(n, POINTS - 1)])
        velocity = three(*((b - a) * 54 for a, b in zip(path[0], path[1])))
        put(self.ball + 10568, '3f', *velocity), put(self.vector, '3f', *velocity), m.call(0x14046F230, self.vector, self.vector + 16), m.write(self.ball + 10564, m.read(self.vector + 16, 4)), put(self.ball + 64, '3i', 0, 0, 0)
        owner, frame = pick((255, 255, 255, 255, 255, 255, 14, 0)), r.randrange(100, 5000)
        put(self.ball + 10140, 'i', owner), put(lists + 155676, 'i', owner)

        # the plan of the frame before
        crosses = path[r.randrange(0, POINTS)]
        to = pick((place, near(place, 0.3), near(place, 0.8), near(place, 2), near(place, 6), near(path[r.randrange(0, 90)], 1)))
        to = (to[0], pick((0, r.uniform(0, 3))), to[2]) if flip(0.5) else to
        kept = (flip(0.4), flip(0.5), *pick((crosses, three(place[0], 1, place[2]))), *three(*to), f32(pick((0, r.uniform(-3, 60), r.uniform(0, 8), r.uniform(0, 200)))), pick((0, 1, 2, 3, 5)), pick((0, 0, 0, 67, 68, 70)), pick((0, 0, r.randrange(1, 12))), None)
        touched = frame - pick((0, 0, 3, 20))
        kept = (*kept[:-1], pick((touched, touched, touched, touched - 5, frame)))
        values = (kept[0], kept[1], kept[2:5], kept[5:8], kept[8], *kept[9:])
        for (at, kind), value in zip(FIELDS, values): put(self.minds[0] + at, kind, *(value if isinstance(value, tuple) else (value,)))

        # everybody
        players, faced = [], pick((degrees(place, ball), degrees(place, goal), r.uniform(0, 360)))
        for p in range(22):
            data, state, mind, stat = self.data(p), self.table(6600, p), self.minds[p], self.stats[p]
            at = place if p == 0 else near(path[r.randrange(0, 90)], pick((6, 20, 40)))
            speed = pick((0, r.uniform(0, 7))) / 54
            going = pick((degrees(place, to) + r.uniform(-15, 15), r.uniform(0, 360)))
            step, aim = three(speed * math.sin(math.radians(going)), 0, speed * math.cos(math.radians(going))), pick((beyond(at, going + r.uniform(-40, 40), r.uniform(0.2, 6)), near(at, 5), to))
            aim = three(aim[0], 0, aim[2])
            facing, action = f32((faced if p == 0 else r.uniform(0, 360)) + r.uniform(-1, 1) * pick((4, 20, 90))) % 360, pick((2, 2, 3, 3, 71, 56)) if p == 0 else 2
            facing, gait, height, work = f32(facing), r.randrange(0, 6), r.randrange(165, 205), pick((77, 77, 77, 63, 62)) if p == 0 else 1
            put(state + 1, 'B', action), put(data + 4, 'B', 0), put(data + 8, '3f', *aim), put(data + 1364, 'f', facing), put(data + 1372, '3f', *at), put(data + 1396, '3f', *step), put(data + 1456, 'i', gait)
            put(state + 64, 'B', gait), put(data + 1488, 'i', work), put(mind + 4775, 'B', height), put(stat + 49, 'B', height), put(self.info + 5960 + p, 'B', 1)
            players.append((*at, *step, *aim, facing, action, 100, 0, 0, 0, 0, 0, work, gait, height, 40))
        pace, data = pick((0, 2, 3, 3, 4, 4)), self.data(0)
        put(data + 264, 'B', 0), put(data + 1012, 'B', 1), put(data + 1020, 'f', (0, 5, 11, 16, 28)[pace])
        looks = near(ball, 4)
        put(data + 1516, '3f', *looks)

        # who is at the ball first, and what lies where
        rows = []
        for t in (0, 1):
            fast, squad = pick((15, 60, 120, 250)), list(range(11 * t, 11 * t + 11))
            r.shuffle(squad)
            rows.append(list(zip(squad, sorted(f32(r.uniform(0, fast)) for _ in squad))))
            for i, (p, frames) in enumerate(rows[t]): put(lists + 149568 + 88 * t + 8 * i, 'if', p, frames), put(lists + 149568 + 178 + p, 'B', i)
        square = lambda a, b: f32(f32(f32(a[2] - b[2]) ** 2) + f32(f32(a[0] - b[0]) ** 2))
        put(lists + 149460, 'f', self.way_to(ball, place)), put(lists + 141524, '2f', 270, 90)
        for i, x in ((0, -half), (1, half)): put(lists + 141532 + 8 * i, '2f', square((f32(x), 0, 0), ball), self.way_to(ball, (f32(x), 0, 0)))
        for t in (0, 1): put(self.squad[t] + 596, 'b', side if t == 0 else -side), put(self.squad[t] + 592, 'f', 90 if (side > 0) == (t == 0) else 270)
        meets, soon, goes_by = near(path[r.randrange(0, POINTS)], 1), pick((r.randrange(0, 249), r.randrange(55, 160))), near(path[r.randrange(0, POINTS)], 1)
        put(self.minds[0] + 5180, '3f', *meets), put(self.minds[0] + 5176, 'i', soon), put(self.minds[0] + 5140, '3f', *goes_by)
        kind, restart, state = pick((5, 5, 1, 3)), pick((0, 0, 0, 0, 5, 6)), pick((0,) * 15 + (9,))
        put(self.log, '3i', kind, 1, 5), put(self.log + 16, 'i', touched), put(self.log + 28, 'i', restart), put(self.info + 4504, 'i', frame), put(self.info + 4456, '2i', state, 1)
        a = self.answers = dict(per_metre=f32(r.uniform(1, 9)), least=pick((0, r.randrange(0, 25))), others=flip(0.3), settled=flip(0.3), now=pick((-1, 0, r.randrange(1, 60))), can=pick((0, 0, 0, 1, 2, 4, 7)), beaten=flip(0.2),
                                meets=r.randrange(0, 70), frame=[pick((-1, 0, r.randrange(1, 60))) for _ in range(3)], dips=flip(0.2))
        past = pick((0, 0, 2))
        put(self.thing + 8, 'i', past), put(self.thing + 48, 'B', 1)
        self.count, self.judged, self.asked_for, self.last_look = 0, 0, (0.0,) * 7 + (0, 0, 0), None

        given = struct.pack(GIVEN, owner, 255, 1, frame, 0, 0, 0, *(v for p in players for v in p), *(v for row in rows for pair in row for v in pair), *(v for p in path for v in p), *velocity,
                            side, pace, *looks, *meets, soon, *goes_by, kind, touched, restart, a['dips'], state == 9, *kept, past == 2,
                            a['per_metre'], a['least'], a['others'], a['settled'], a['now'], a['can'], a['beaten'], a['meets'], *a['frame'])

        def run(f: int, *args) -> int:
            done = m.call(f, *args)
            if not done.ok: sys.exit(f'the original stopped in {f:x}: ' + done.stop)
            return done.rax
        run(TARGET, self.thing, self.target, self.circumstances)
        target = whole(self.target, '3f')
        run(PACE, self.thing, self.circumstances, self.decided, self.target, self.pace, self.action), run(LOOKS, self.thing, self.circumstances, self.target, self.looks)
        eases, high, past = run(EASES, self.thing, self.circumstances, self.target) & 0xFF, run(HIGH, self.circumstances) & 0xFF, whole(self.thing + 8)[0]
        run(PLANS, self.circumstances, self.decided, self.minds[0])
        planned = [v for at, kind in FIELDS for v in whole(self.minds[0] + at, kind)]
        from_there = self.asked_for[:9] + (self.last_look if self.last_look is not None else self.asked_for[9],)
        return given, struct.pack(OUT, past == 2, *target, whole(self.pace)[0], whole(self.action)[0], *whole(self.looks, '3f'), eases, high, *planned, self.count, self.judged, *from_there)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Runs(m, r), [], collections.Counter()
    put = k.bodies.put
    put(k.circumstances + 4, 'i', 0), put(k.circumstances + 40, 'Q', 0)
    for _ in range(int(count)):
        frames.append(k.case())
        out = struct.unpack(OUT, frames[-1][1])
        seen['holds' if out[12] else 'none'] += 1; seen['stage', out[20]] += 1; seen['pace', out[4], out[5]] += 1; seen['asks', out[25]] += 1; seen['lets past'] += out[0]; seen['stays high'] += out[10]; seen['asks how soon', min(out[24], 4)] += 1
    print({(n if isinstance(n, str) else ' '.join(map(str, n))): seen[n] for n in sorted(seen, key=str)})
    return compare(library, 'keeper_run', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
