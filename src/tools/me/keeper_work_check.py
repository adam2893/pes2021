#!/usr/bin/env python3
"""When a goalkeeper thinks and what he then does, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_work_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
keeper_work.h, keeper_thinks against 0x140928710 and keeper_work against 0x14092A340. What he has decided and what his side's tactics want is made up.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import WORLD, f32
from keeper_mind_check import GIVEN as MIND_GIVEN, MIND, Minds, direction

THINKS, DISPATCHES, STARTS, TACTICS, WANTED, ATTENTION, LEAVES, OF_SIDE = 0x140928710, 0x14092A340, 0x1409F5240, 0x1421019D0, 0x142101930, 0x140A54220, 0x1406B03D0, 0x140A489A0
GIVEN = MIND_GIVEN + '11i4f'
HE = struct.calcsize(MIND_GIVEN[:MIND_GIVEN.index('3f3ff5i')])   # in GIVEN: the first player
SAVES = {67: 56, 68: 57, 70: 58, 72: 58, 71: 61, 74: 60, 75: 59}


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Minds(m, r), [], collections.Counter()
    unit, put, pick = m.pointer(0x1436F3FC0), k.bodies.put, r.choice
    of_side = m.call(OF_SIDE, k.bodies.registry, 0).rax
    made: dict[str, int] = {}
    m.replace(MIND, lambda e: put(m.reg('rcx') + 8, 'i', made['decided'])), m.replace(TACTICS, lambda e: None), m.replace(WANTED, lambda e: m.reg('rax', made['tactics']))
    m.replace(ATTENTION, lambda e: m.reg('rax', 0)), m.replace(LEAVES, lambda e: m.reg('rax', made['leaves'])), m.replace(STARTS, lambda e: made.update(work=m.reg('r9') & 0xFFFFFFFF))
    m.mu.ctl_flush_tb()
    data, state, squad = k.data(0), k.table(6600, 0), k.squad[0]
    for _ in range(int(count)):
        flip = lambda p: int(r.random() < p)
        given = bytearray(k.situation())
        work = pick((0, 5, 17, 21, 52, 62, 62, 63, 63, 64, 65, 66, 67, 68, 70, 71, 72, 74, 75, 76, 77, 78, 79, 80, 83, 85, 85))
        action = SAVES[work] if work in SAVES and flip(0.7) else pick((0, 2, 2, 2, 3, 3, 56, 57, 58, 59, 60, 61, 65, 66, 68, 69, 71, 13))
        played = r.randrange(0, 30)
        touch = pick((0, played, played + 1, r.randrange(1, 40)))
        clip = pick((1845, 1889, 1897, 1910, 4212, r.randrange(1, 4390)))
        put(data + 1488, 'i', work), put(state + 1, 'B', action), put(state + 3, 'B', 0), put(state + 24, 'H', clip), put(state + 26, '2h', played, touch)
        height, = struct.unpack_from('<i', given, HE + 28 + 12)
        struct.pack_into('<5i', given, HE + 28, action, played, touch, height, work)
        # Nobody steers him, he takes no restart and does not have the ball.
        if struct.unpack_from('<i', given, 24)[0] == 0: put(k.lists + 155676, 'i', 255), struct.pack_into('<i', given, 24, 255)
        put(k.users + 32, 'i', 9), put(k.circumstances + 40, 'Q', 0), struct.pack_into('<2i', given, 0, 0, 0)
        reaction = pick((0, 0, 0, 5))
        put(squad + 1700, 'i', reaction), struct.pack_into('<i', given, 8, reaction)
        put(k.circumstances + 72, '6B', 1, 1, 0, 0, 0, 0), put(k.decided + 2168, 'i', 0)
        taker, = struct.unpack('<i', m.read(k.info + 5948, 4))
        put(k.info + 5952, 'i', taker), put(k.info + 4564, 'i', 0), put(k.info + 5492, 'i', 6), put(k.info + 6005, 'B', 0), put(squad + 1765, 'B', 0), put(k.lists + 155660, 'i', 255)
        made.update(decided=pick((0, 0, 5, 21, 52, 62, 63, 67, 68, 70, 71, 72, 74, 75, 77, 77, 80, 85)), tactics=pick((63, 63, 63, 0, 3, 5, 21, 52, 62)), leaves=r.randrange(1, 40), work=-1)
        always, wakes, watchful, stays, over, leaves, before = flip(0.04), flip(0.08), flip(0.1), flip(0.2), int(played >= made['leaves']), flip(0.3), flip(0.95)
        put(of_side + 108, 'B', always), put(unit + 2448, 'B', wakes), put(squad + 46814, 'B', watchful), put(squad + 1767, 'B', stays), put(k.his + 9312, 'I', 0x20 * leaves), put(unit + 41828, 'i', 77 * before)
        put(squad + 597, 'B', flip(0.5)), put(squad + 120, 'i', pick((0, 7, 255))), put(unit + 41872, '2i', work, action), put(k.minds[0] + 86, 'B', 0)
        gait, step, his = r.randrange(0, 6), tuple(f32(r.uniform(-1, 1) * pick((0.002, 0.1))) if i != 1 else 0.0 for i in range(3)), f32(pick((r.uniform(0, 60), r.uniform(0, 400))))
        put(data + 1456, 'i', gait), put(data + 1396, '3f', *step), put(k.lists + 149568, 'if', 0, his), put(k.lists + 149746, 'B', 0)
        place, ball = struct.unpack('<3f', m.read(data + 1372, 12)), struct.unpack('<3f', m.read(k.ball + 136, 12))
        put(k.lists + 149460, 'f', f32(direction(ball, place)))
        thinks = m.call(THINKS, unit, k.circumstances, 0)
        if not thinks.ok: sys.exit('the original stopped: ' + thinks.stop)
        done = m.call(DISPATCHES, unit, k.circumstances, k.decided, k.minds[0])
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        seen['thinks' if thinks.rax & 0xFF else 'does not think'] += 1
        seen['goes on' if made['work'] == work else 'waits' if made['work'] == 17 else 'as decided' if made['work'] == made['decided'] else 'tactics' if made['work'] == made['tactics'] else 'other'] += 1
        frames.append((bytes(given) + struct.pack('<11i4f', made['tactics'], made['decided'], always, wakes, watchful, stays, over, leaves, before, clip, gait, his, *step), struct.pack('<2i', thinks.rax & 0xFF, made['work'])))
    print(dict(seen))
    return compare(library, 'keeper_work', [frames], GIVEN, '<2i', store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
