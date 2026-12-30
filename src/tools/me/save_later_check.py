#!/usr/bin/env python3
"""What a goalkeeper could do from another place a little later, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_later_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
A catch, a parry and a punch from where a run brings him (save_judge.h, judge_later_* against 0x14058BD90, 0x14058C910 and 0x14058E700).
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import KEEPER, MORE, SECTION, WORLD, f32
from save_judge_check import BOARD, VIEW, Judge

CATCH, PARRY, PUNCH = 0x14058BD90, 0x14058C910, 0x14058E700
FROM = '7f3i'   # place, step, facing, gait, frames until then, frames that he looks at
OUT = '<8i'


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Judge(m, r), [], collections.Counter()
    put, pick = k.bodies.put, r.choice
    out = m.synthetic('later', 128)
    m.define(out, bytes(128), 'made up', 'made up')
    frame, last, waits, place, step, gait, flags = out, out + 4, out + 8, out + 16, out + 32, out + 48, out + 56
    number = lambda at: struct.unpack('<i', m.read(at, 4))[0]
    for _ in range(int(count)):
        s = k.make()
        more = bytearray(k.surround(s))
        put(k.stats[0] + 35, 'B', k.able.get(35, 60))
        view, body = k.view(s)
        given = bytearray(s['given'])
        struct.pack_into('<f', given, 80 + 4 * 12, body), struct.pack_into('<2i', more, 4 * 11, *(int(t) for t in k.first_times)), struct.pack_into('<f', more, 4 * (18 + 4 + 1), k.first_metres)
        near = pick((0.3, 1.5, 4))
        there = tuple(f32(v + r.uniform(-1, 1) * w) for v, w in zip(s['place'], (near, 0, near)))
        runs = tuple(f32(r.uniform(-1, 1) * w) for w in (0.09, 0, 0.09)) if r.random() < 0.8 else (0.0, 0.0, 0.0)
        facing = s['facing'] if r.random() < 0.4 else f32((s['facing'] + r.uniform(-1, 1) * pick((20, 60, 180))) % 360)
        at, until, asked = pick((0, r.randrange(0, 60), max(0, s['until'] - r.randrange(5, 40)))), pick((r.randrange(20, 60), 59, r.randrange(60, 200))), r.randrange(0, 5)
        put(place, '3f', *there), put(step, '3f', *runs), put(gait, 'i', asked), put(waits, 'i', at)
        bits, got = struct.unpack('<I', struct.pack('<f', facing))[0], []
        for ask, name in ((CATCH, 'catch'), (PARRY, 'parry'), (PUNCH, 'punch')):
            put(frame, 'i', -1), put(last, 'i', until), put(flags, '8B', *bytes(8)), put(out + 72, 'i', 0)
            if ask == CATCH: done = m.call(CATCH, frame, out + 72, waits, place, step, bits, gait, last, flags, flags + 1, flags + 2, k.circumstances, k.decided)
            elif ask == PARRY: done = m.call(PARRY, frame, flags, flags + 1, last, waits, place, step, bits, gait, k.circumstances)
            else: done = m.call(PUNCH, frame, last, waits, place, step, bits, gait, k.circumstances, flags + 1)
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            can = done.rax & 0xFF
            got += [can, number(frame)]
            if ask == CATCH: got += [m.read(flags + 2, 1)[0], number(out + 72) if can or number(frame) > 0 else 0]
            seen[name if can else name + ' later' if number(frame) > 0 else 'no ' + name] += 1
        frames.append((bytes(given) + bytes(more) + view + struct.pack('<' + FROM, *there, *runs, facing, asked, at, until), struct.pack(OUT, *got)))
    print(dict(seen))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'save_later', [frames], KEEPER + MORE + '3f' + BOARD + VIEW + FROM, OUT, store, sections)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
