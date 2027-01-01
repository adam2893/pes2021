#!/usr/bin/env python3
"""Whether a goalkeeper may use his hands, against the original's function, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: hands_law_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
hands_law.h, judge_hands against 0x1404AEB60. Both goalkeepers are judged in every situation.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare
from move_check import into_a_frame
from save_check import WORLD, f32

JUDGES, TOUCH = 0x1404AEB60, 0x140A3E190
GIVEN = '<30i5f'


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m, JUDGES)
    referee = m.reg('rcx')
    around = m.pointer(referee)
    put = lambda at, kind, *v: m.write(at, struct.pack('<' + kind, *v))
    info, pitch, ball, records = (m.pointer(around + at) for at in (0, 16, 32, 56))
    put(records + 6400, '2i', 8, 0)
    ring = [m.call(TOUCH, records, i).rax for i in range(8)]
    area, wide = struct.unpack('<2f', m.read(pitch + 24, 8))
    pick, frames, seen = r.choice, [], collections.Counter()
    squads = [m.pointer(around + 608 + 8 * side) for side in (0, 1)]
    keepers = [11 * side + struct.unpack('<11i', m.read(squads[side] + 19456, 44)).index(0) for side in (0, 1)]
    for _ in range(int(count)):
        kinds = pick(((1, 2, 3, 4, 5, 6, 7, 8, 9, 13, 14, 16), (13, 13, 13, 14, 14, 3, 6), (1, 3, 6, 7, 8)))
        players = pick((range(22), range(11), range(11, 22), keepers, (*keepers, *keepers, 3, 14)))
        touches = [(pick(kinds), 255 if r.random() < 0.03 else pick(players), r.randrange(0, 21)) for _ in range(8)]
        if r.random() < 0.2: touches[:7] = [(pick((13, 14, 6)), touches[0][1], pick((14, 13, 1))) for _ in range(7)]
        for at, (kind, who, part) in zip(ring, touches): put(at, '3i', kind, *((who // 11, who % 11) if who < 22 else (2, 11))), put(at + 32, 'i', part)
        phase, state = pick((1, 1, 1, 1, 2, 3)), pick((0,) * 9 + (9,))
        put(info + 4460, 'i', phase), put(info + 4456, 'i', state), put(referee + 56, 'B', 0)
        first = pick((1, -1))
        at = tuple(f32(v) for v in (r.uniform(-1, 1) * pick((56, area + 3)), 0.11, r.uniform(-1, 1) * pick((wide + 4, 36))))
        put(ball + 136, '3f', *at)
        given = []
        for side in (0, 1):
            attack, x, kept = first if side == 0 else -first, f32(r.uniform(-54, 54)), pick((255, 255, 255, keepers[side], keepers[side], 11 * side + 4))
            before = r.randrange(0, 2), r.randrange(0, 2)
            put(squads[side] + 596, 'b', attack), put(m.pointer(around + 64 + 8 * keepers[side]) + 1372, 'f', x)
            put(referee + 64 + 4 * side, 'i', kept), put(referee + 316 + side, 'B', kept != 255), put(referee + 318 + side, 'B', before[0]), put(referee + 320 + side, 'B', before[1])
            given.append(struct.pack(GIVEN, *(v for t in touches for v in t), keepers[side], phase, state == 9, kept, *before, attack, x, *at))
        done = m.call(JUDGES, referee)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        for side in (0, 1):
            out = struct.unpack('<i', m.read(referee + 64 + 4 * side, 4)) + tuple(m.read(referee + at + side, 1)[0] for at in (318, 320))
            seen['has let go' if out[0] != 255 else 'may pick up' if out[2] else 'may' if out[1] else 'may not'] += 1
            frames.append((given[side], struct.pack('<3i', *out)))
    print(dict(seen))
    return compare(library, 'hands_law', [frames], GIVEN, '<3i', store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
