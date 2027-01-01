#!/usr/bin/env python3
"""When a player looks anew where he meets the ball and what he keeps of the answer, against the original's function, with made-up answers inside a frame of a match. Research tool
(docs/me/slice-c.md).

usage: ball_plans_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
ball_plans.h: renew_plan against 0x14092ED30. The questions that it asks (0x140677700 where he meets the ball, 0x140928120 how long he runs there) give made-up answers; that both sides ask
the same is compared, too.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import f32
from way_plan_check import Walks

LOOKS, MEETS, RUNS, UNITS = 0x14092ED30, 0x140677700, 0x140928120, 0x1436F3FC0
GIVEN, OUT = '<5i4f9f6i4i3f4i3fi', '<9f7i3f'
KEPT = '3i3f'


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Walks(m, r), [], collections.Counter(), r.choice
    put, lists, info, log = k.bodies.put, k.lists, k.info, k.log
    units, touches = [m.pointer(UNITS + 8 * p) for p in range(22)], m.pointer(k.bodies.shared + 224)
    run = touches + 6408 + 800 * k.whole(touches + 12812)[0]
    before_last = m.call(0x140A3E190, touches, 1).rax
    made: dict = {}

    def meets(e) -> None:
        view, record, out = m.reg('r8'), m.reg('r9'), m.reg('rcx')
        pace, not_before = k.whole(view + 104)[0], k.whole(view + 120)[0]
        if pace == 3: made['asked'] = not_before
        elif (pace, not_before) != (4, 0): sys.exit(f'the original asks for pace {pace}, not before {not_before}')
        opponent, skill, how, there_in, *place = made['answers'][pace == 3]
        put(record, '4B', 1, opponent, skill, how == 6), put(record + 4, 'i', how), put(record + 12, 'i', there_in), put(out, '3f', *place)
        e.reg('rax', out)

    def runs(e) -> None:
        made['to'] = k.whole(m.pointer(m.reg('rsp') + 0x28), '3f')
        e.reg('rax', made['runs'])
    m.replace(MEETS, meets), m.replace(RUNS, runs)
    m.mu.ctl_flush_tb()
    three = lambda wide: tuple(f32(r.uniform(-wide, wide)) for _ in range(3))
    flip = lambda p: int(r.random() < p)
    for _ in range(int(count)):
        me = r.randrange(22)
        unit, mind, side = units[me], k.minds[me], me // 11
        kind, by = pick((1, 3, 5, 6, 6, 6, 7, 10)), r.randrange(22)
        other = pick((by, by, r.randrange(22)))
        since, has, jumped, frame = pick((0, 0, 1, 2, 2, 3, r.randrange(0, 60))), flip(0.5), flip(0.1), r.randrange(1000, 5000)
        place, facing, fooled = three(40), f32(r.uniform(0, 360)), pick((0, 0, 0, 1, 2, r.randrange(1, 19)))
        ahead = lambda: tuple(f32(place[i] + r.uniform(1, 9) * (math.sin, lambda _: 0, math.cos)[i](math.radians(facing + pick((r.uniform(-70, 70), r.uniform(-180, 180)))))) for i in range(3))
        kept = [ahead(), ahead(), ahead()]
        numbers = [r.randrange(0, 90) for _ in range(3)] + [r.randrange(0, 7), flip(0.3)]
        made.clear(), made.update(answers=[(flip(0.3), flip(0.3), pick((0, 2, 3, 4, 5, 6)), r.randrange(0, 249), *ahead()) for _ in range(2)], runs=r.randrange(0, 200), asked=-1, to=(0.0, 0.0, 0.0))
        put(info + 4456, '2i', 0, 1), put(info + 4504, '2i', frame, 1000)
        owned = flip(0.5)   # then the frames count from when he got it
        put(log, '3i', kind, *divmod(by, 11)), put(log + 16, 'i', frame - (r.randrange(90) if owned else since)), put(before_last, '3i', pick((1, 6)), *divmod(other, 11)), put(before_last + 16, 'i', frame - since - r.randrange(1, 40))
        put(run, 'i', 8), put(run + 20, 'i', since if owned else r.randrange(90)), put(run + 28, '2i', *(divmod(by, 11) if owned else (2, 255))), put(lists + 149968, 'B', jumped)
        for t in (0, 1): put(k.squad[t] + 597, 'B', has if t == side else 1 - has)
        put(unit + 1564, 'f', facing), put(unit + 1572, '3f', *place), put(unit + 44232, 'i', fooled)
        put(mind + 5128, '9f', *kept[1], *kept[0], *kept[2]), put(mind + 5164, '4i', numbers[0], numbers[0], numbers[1], numbers[2]), put(mind + 5192, 'i', numbers[3]), put(mind + 5124, 'B', numbers[4])
        if not (done := m.call(LOOKS, unit, mind)).ok: sys.exit('the original stopped: ' + done.stop)
        newest, at, at_run = (k.whole(mind + n, '3f') for n in (5128, 5140, 5152))
        there_in, again, run_in, soon = k.whole(mind + 5164, '4i')
        if there_in != again: sys.exit('the two numbers of frames differ')
        after = struct.pack(OUT, *at, *newest, *at_run, there_in, run_in, soon, k.whole(mind + 5192)[0], m.read(mind + 5124, 1)[0], k.whole(unit + 44232)[0], made['asked'], *made['to'])
        frames.append((struct.pack(GIVEN, me, since, kind == 6 and by == other, has, jumped, *place, facing, *(v for row in kept for v in row), *numbers, fooled, *(v for row in made['answers'] for v in row), made['runs']), after))
        seen['looks' if made['asked'] >= 0 else 'looks and keeps the old place' if made['to'] != (0.0, 0.0, 0.0) else 'looks: his own touch' if newest != kept[1] else 'keeps all'] += 1
        seen['is fooled'] += fooled == 0 and k.whole(unit + 44232)[0] > 0
    print(dict(seen))
    return compare(library, 'ball_plans', [frames], GIVEN, OUT, store, [])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
