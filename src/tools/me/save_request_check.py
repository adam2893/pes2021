#!/usr/bin/env python3
"""What a goalkeeper asks his body for once he has decided on a save, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_request_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
save_request.h, one frame at a time: he begins with it, or has been at it for a while and the ball comes there, passes by or leaves the pitch.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import KEEPER, MORE, SECTION, WORLD, f32
from save_judge_check import BOARD, VIEW
from save_ways_check import Ways

RUNS = {67: 0x1409D58B0, 68: 0x1409D69F0, 70: 0x1440ECF40, 73: 0x1409D8BD0, 74: 0x1440F68E0, 75: 0x1409D98F0, 72: 0x1409D8680}   # KeeperTask
KINDS, ORDER = 0x1426486A0, 2164
GIVEN, OUT = '<' + KEEPER[1:] + MORE + '3f' + BOARD + VIEW + '7i' + '13i3f2i3f', '<14i3f'
SAVING, SINCE, RESTART, STAGED = 4 * 9, 4 * 16, 4 * 18, struct.calcsize('<' + KEEPER[1:] + '8i')   # in GIVEN
ACTION = struct.calcsize('<' + KEEPER[1:] + MORE + '3f' + '4i3f10f')   # in GIVEN: his kind of action


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Ways(m, r), [], collections.Counter(), r.choice
    put, works, asked, flip = k.bodies.put, k.made, k.decided, lambda p: int(r.random() < p)
    kinds = struct.unpack('<122i', m.read(KINDS, 488))
    for _ in range(int(count)):
        given = bytearray(k.situation()[0])
        for at in (RESTART, STAGED): struct.pack_into('<i', given, at, 0)
        put(k.log + 28, 'i', 0), put(k.info + 4456, 'i', 0)   # a penalty is something else
        task, stage, action = pick(tuple(RUNS)), pick((0, 0, 1, 2, 2)), pick((2, 2, 56, 57, 69))
        struct.pack_into('<i', given, ACTION, action), put(k.table(6600, 0) + 1, 'B', action), struct.pack_into('<i', given, SAVING, action != 2), put(k.his + 2761, 'B', action)
        now = struct.unpack('<i', m.read(k.info + 4504, 4))[0]
        frame, waits, began = pick((r.randrange(0, 60), r.randrange(0, 80), 250, 255) if task in (70, 74) else (r.randrange(0, 60), r.randrange(1, 80))), pick((0, 1, r.randrange(0, 60), 255)), max(0, now - r.randrange(0, 9))
        last = max(0, now - pick((0, 1, 3, 20)))
        put(k.log + 16, 'i', last), struct.pack_into('<i', given, SINCE, now - last)
        point = struct.unpack('<3f', m.read(k.ball + 136 + 40 * pick((r.randrange(0, 60), waits if waits < 60 else 3)), 12))
        off = pick((0.0, 0.0, 0.08, 1.0, 4.0))
        meets = tuple(f32(v + r.uniform(-1, 1) * off) for v in point)
        marks = close, other, loose, beaten, fast = [flip(0.3) for _ in range(5)]
        beaten_from, may_hold = pick((0, r.randrange(0, 40))), flip(0.5)
        m.write(works, bytes(64)), m.write(asked, bytes(6656))
        put(works + 8, 'i', stage), put(works + 16, '3f', *meets), put(works + 24 + 4, 'i', 0)
        if task == 67: put(works + 28, 'B', may_hold), put(works + 32, 'i', began)
        elif task == 73: waits &= 255; put(works + 28, '2B', waits, may_hold)
        elif task == 70: put(works + 28, 'i', began)
        elif task == 72: waits &= 255; put(works + 28, 'B', waits)
        else: put(works + 28, 'i', waits)
        if task == 75 and stage: waits = max(1, waits); put(works + 28, 'i', waits)
        put(asked + 6549, 'B', frame), put(asked + 6550, 'B', close), put(asked + 6552, '2B', other, loose), put(asked + 6555, '2B', beaten, beaten_from)
        put(k.minds[0] + 5008, 'B', fast)
        late_free, late_at = flip(0.5), tuple(f32(v + r.uniform(-1, 1) * pick((1, 6))) for v in struct.unpack('<3f', m.read(k.his + 8, 12)))
        if task == 72: put(asked + 6551, 'B', other), put(asked + 6554, 'B', late_free), put(asked + 6560, '3f', *late_at)
        done = m.call(RUNS[task], works, k.circumstances, asked)
        if not done.ok: sys.exit(f'the original stopped in {task}: ' + done.stop)
        whole = lambda at, kind='i': struct.unpack('<' + kind, m.read(at, struct.calcsize(kind)))[0]
        has, order = done.rax & 0xFF, asked + ORDER
        kind = (whole(order + 4) or kinds[task]) if has else 58
        got = [has, kind, whole(order + 1906, 'B'), *m.read(order + 1897, 2), whole(order + 1892, 'B'), *(m.read(order + 1903, 2) if has else (0, 0)), whole(order + 1900, 'B'), whole(order + 1902, 'B'), whole(order + 1893, 'B'), whole(works + 8)]
        got += {67: [waits, whole(works + 32)], 73: [whole(works + 28, 'B'), began], 72: [whole(works + 28, 'B'), began], 70: [waits, whole(works + 28)]}.get(task, [whole(works + 28), began])
        given += struct.pack('<13i3f', task, frame, close, other, loose, beaten, beaten_from, fast, stage, waits, began, may_hold, last, *meets) + struct.pack('<2i3f', late_free, other, *late_at)
        frames.append((bytes(given), struct.pack(OUT, *got, *struct.unpack('<3f', m.read(works + 16, 12)))))
        seen[f'{task}'] += 1; seen[f'{task} leaves'] += got[10]; seen[f'{task} looks on'] += stage == 2 and meets != struct.unpack('<3f', m.read(works + 16, 12))
        seen[f'{task} none'] += not has
        if task == 73 and stage == 0: seen['73 close' if got[3] else '73 at once'] += 1
    print(dict(sorted(seen.items())))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'save_request', [frames], GIVEN, OUT, store, sections)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
