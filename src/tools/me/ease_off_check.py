#!/usr/bin/env python3
"""How a player comes to his place (slower, and with his eyes where he is to look), against the original's function, with made-up situations of a goalkeeper inside a frame of a match. Research tool
(docs/me/slice-c.md).

usage: ease_off_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
ease_off.h: ease_off against 0x1405BE2E0. Not made up: tired players, the referee.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0

from command_check import MatchFrames, compare, into_a_frame
from keeper_place_check import POINTS, Places, three
from save_check import f32
from save_judge_check import BOARD

EASES, LENGTH = 0x1405BE2E0, 0x140A760E0
GIVEN, OUT = '<' + BOARD + f'{3 * POINTS}f3f' + 'i6ff5i' + 'f2i', '<2i'


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Places(m, r), [], collections.Counter(), r.choice
    put, touches = k.bodies.put, m.pointer(k.bodies.shared + 224)
    run, order = touches + 6408 + 800 * k.whole(touches + 12812)[0], m.synthetic('order', 1536)
    m.define(order, bytes(1536), 'made up', 'made up')
    head = struct.calcsize('<' + BOARD)
    for _ in range(int(count)):
        s = k.situation()
        s['seed'] = 1
        given = k.measure(s)[0]
        me, him, phase = s['me'], s['players'][s['me']], pick((1, 1, 1, 1, 2, 3))
        put(k.info + 4460, 'i', phase)
        put(run, 'i', 55 if s['owner'] > 21 else 0), put(run + 28, '2i', *divmod(s['owner'], 11) if s['owner'] < 22 else (2, 255))
        first, work = pick((me, me + 1, 255)), pick((1, 51, 63))
        put(k.squad[me // 11] + 120, 'i', first), put(k.data(me) + 1488, 'i', work)
        near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
        target, sees, bend = near(him, pick((0.5, 1.5, 4, 12))), near(him, 10), near(him, 3)
        action, pace, points = pick((2, 3, 5)), r.randrange(0, 5), pick((0, 1, 3))
        put(order + 20, '3f', *sees), put(order + 32, '3f', *target), put(order + 107, '2B', 0, points)
        for i, at in enumerate((him, bend, target) if points == 3 else (target,)): put(order + 104 + 24 + 12 * i, '3f', *at)
        put(k.target, '3f', *target), put(k.pace, 'i', pace), put(k.action, 'i', action), put(k.asked, 'i', me)
        metres = f32(f32(f32(target[2] - him[2]) ** 2 + f32(target[0] - him[0]) ** 2) ** 0.5)
        if points == 3:
            put(k.vector, '3f', *him), m.call(LENGTH, order + 104, k.vector)
            metres = struct.unpack('<f', struct.pack('<I', m.mu.reg_read(UC_X86_REG_XMM0) & 0xffffffff))[0]
        now = k.whole(k.data(me) + 1012, 'B')[0]
        if not (done := m.call(EASES, k.bodies.shared, order, k.asked, 0, k.action, k.pace, k.target, 1)).ok: sys.exit('the original stopped: ' + done.stop)
        after = k.whole(k.action)[0], k.whole(k.pace)[0]
        board = bytearray(given[:head]); struct.pack_into('<i', board, 8, phase)
        path = given[head + struct.calcsize('<' + 22 * '3fi3f'):][:4 * (3 * POINTS + 3)]
        frames.append((bytes(board) + path + struct.pack('<i6ff5if2i', me, *target, *sees, metres, sum(s['kmh'] > v for v in (0.05, 8, 13.5, 22)) if now else 0, work, s['has'], first == me, 0, s['side'], action, pace), struct.pack(OUT, *after)))
        seen[f'phase {phase}, ' + ('as asked' if after == (action, pace) else 'slower' if after[0] == action else 'watches' if after[1] == pace else 'both')] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'ease_off', [frames], GIVEN, OUT, store, [])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
