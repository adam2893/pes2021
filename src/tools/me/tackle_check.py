#!/usr/bin/env python3
"""The choice of a standing tackle: the port (tackle_choice.h) against 0x140791870, with made-up pairs inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: tackle_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM2

from command_check import REGISTRY, MatchFrames, compare, into_a_frame, pesemu
from contact_check import ABILITY, Bodies
from match_frames import PLAYERS

SEARCH, WAY, SPEED, EXPECTED, POINT = 0x140791870, 0x140458740, 0x140477130, 0x140A6C8F0, 0x140A6CF70
BODY, POINTS = '6i5f9f', 40
RESULT = '10i3f15f'


def tackle(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, rate = bodies.put, r.choice, bodies.rate
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    floats = lambda at, n: struct.unpack('<%df' % n, m.read(at, 4 * n))
    request, out, vector = (m.synthetic(name, 1024) for name in ('request', 'tackle', 'vector'))
    for at in (request, out, vector): m.define(at, bytes(1024), 'made up', 'made up')
    ball, match = m.pointer(bodies.registry + 64), m.pointer(bodies.registry + 624)
    points = [m.call(POINT, ball, n).rax for n in range(POINTS)]
    m.replace(0x140479470, lambda e: m.reg('rax', made['steered'])), m.replace(0x140A40BC0, lambda e: m.reg('rax', 3 if made['aggressive'] > 1 else 0)), m.replace(0x140A3B520, lambda e: m.reg('rax', 0))
    info = m.pointer(m.pointer(PLAYERS + 8) + 2008) + 2744
    m.replace(m.pointer(m.pointer(info) + 0x28), lambda e: m.reg('rax', made['pace']))
    m.mu.ctl_flush_tb()
    row = m.call(0x141E5CA20, m.pointer(0x1437F4808), 60).rax
    limits = m.read(row + 8, 148)                # section tackle.o of constant_player.bin

    def number(function: int, *arguments: int, share: float = 0.0) -> float:
        m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', share))[0])
        done = m.call(function, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return struct.unpack('<f', struct.pack('<I', done.xmm0 & 0xFFFFFFFF))[0]

    for _ in range(int(count)):
        a = r.randrange(1, 11) + pick((0, 11))
        b = r.randrange(1, 11) + (0 if a > 10 else 11)
        pressing, facing, apart = r.random() < 0.45, r.uniform(0, 360), pick((0.6, 1.0, 1.6, 2.5))
        who = b if r.random() < 0.9 else 255
        owner = pick((b, b, b, b, 255, a)) if who == b else pick((255, a))
        put(bodies.holder, 'i', owner)
        first = tuple(map(f32, (r.uniform(-20, 20), 0, r.uniform(-20, 20))))
        way = math.radians(facing + r.uniform(-1, 1) * pick((15, 60, 180)))
        places = [first, (f32(first[0] + math.sin(way) * apart * r.uniform(0.4, 1)), 0.0, f32(first[2] + math.cos(way) * apart * r.uniform(0.4, 1)))]
        fast = pick((0, 4, 8, 13, 17, 22, 26))
        given = b''
        for p, place in zip((a, b), places):
            of = lambda table: m.pointer(bodies.registry + table + 40 * p)
            his, act, live, object_ = of(40 * 0xBF), of(6600), of(40 * 0xF3), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
            action = pick((2, 3, 4, 5, 6, 7, 18, 8, 13, r.randrange(94))) if p == b else pick((2, 3, 4))
            frame = r.randrange(0, 30)
            touch, clip, gait = pick((0, max(0, frame + r.randint(-6, 20)))), pick((r.randrange(1, 4389), r.randrange(1201, 1211))), pick((0, 2, 3, 5))
            work = pick((0, 2, 5, 17, 52, 52, 53))
            heading = f32((facing + (r.uniform(-1, 1) * pick((20, 60, 180)) if p == b else 0)) % 360)
            second, kick = (f32((heading + r.uniform(-1, 1) * pick((10, 60, 180))) % 360) for _ in 'ab')
            go, size = math.radians(heading + r.uniform(-1, 1) * pick((10, 40, 180))), max(0, fast + r.uniform(-4, 4)) / 3.6 / rate
            before = tuple(f32(v - d) for v, d in zip(place, (math.sin(go) * size, 0, math.cos(go) * size)))
            step = tuple(f32(v - w) for v, w in zip(place, before))
            shift, moved = [f32(r.uniform(-0.02, 0.02)) for _ in 'xz'], r.random() < 0.3
            put(act + 1, 'B', action), put(act + 24, 'H', clip), put(act + 26, 'H', frame), put(act + 28, 'H', touch), put(act + 64, 'B', gait), put(act + 284, 'f', kick)
            put(object_ + 8, '3f', *place), put(object_ + 20, '3f', *before), put(object_ + 32, 'f', heading)
            put(his + 1364, 'f', heading), put(his + 1368, 'f', second), put(his + 1372, '3f', *place), put(his + 1396, '3f', *step), put(his + 1456, 'i', 0), put(his + 1488, 'i', work)
            put(his + 1612, '3f', *((shift[0], 0, shift[1]) if moved else (0, 0, 0))), put(his + 1633, 'B', moved)
            if p == a:
                abilities, aggressive = [r.randint(35, 99) for _ in 'ab'], pick((0, 0, 1, 2))
                made.update(steered=r.random() < 0.5, aggressive=aggressive, pace=pick((0, 1, 2, 3, 3)))
                put(live + 0x70 + 30, '2B', *abilities), put(live + 0x70 + 72, 'I', 0x1000 if aggressive else 0)
                put(object_ + 15128, 'f', body := f32(r.uniform(0.9, 1.1)))
                object_a, live_a = object_, live
                abilities = [m.call(ABILITY, object_, n).rax & 0xFF for n in (30, 31)]
            share = 0.69444442 / rate
            m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', share))[0])
            m.call(EXPECTED, his, vector)
            expected = floats(vector, 3)
            given += struct.pack('<' + BODY, action, frame, touch, clip, gait, work, heading, number(WAY, his), number(SPEED, his), second, kick, *place, *step, *expected)
        # the ball: at the opponent's feet or loose, on a straight way
        go, size = math.radians(facing + r.uniform(-1, 1) * pick((30, 90, 180))), pick((0, 0.02, 0.06, 0.1, 0.25))
        at = [f32(v + r.uniform(-0.6, 0.6)) for v in (places[1] if r.random() < 0.7 else places[0])]
        height = pick((0.11, 0.11, 0.5))
        path = [(f32(at[0] + math.sin(go) * size * n), height, f32(at[2] + math.cos(go) * size * n)) for n in range(POINTS)]
        for where, point in zip(points, path): put(where, '3f', *point)
        moves = r.random() < 0.9
        ball_way = f32(math.degrees(go) % 360)
        put(ball + 10564, 'f', ball_way), put(ball + 10568, '3f', *((f32(math.sin(go)), 0, f32(math.cos(go))) if moves else (0, 0, 0)))
        now, last = 5000, 5000 - r.randrange(0, 30)
        put(match + 4504, 'i', now)
        done = m.call(0x140A3E190, m.pointer(m.call(m.pointer(m.pointer(object_a + 2744)), object_a + 2744).rax + 224), 0)
        put(done.rax + 16, 'i', last)
        kind, charges = pick((0, 0, 2, 3, 5)), r.random() < 0.3
        put(request, '256x'), put(request + 140, '3f2i2B', *path[0], who, kind, pressing, charges)
        put(out, '128x'), put(out, '2i', 2410, 9), put(out + 16, 'f', 1.0), put(out + 56, 'i', 255), put(out + 64, '2i', 7, 7)
        work_a = struct.unpack_from('<i', given, 20)[0]
        done = m.call(SEARCH, out, object_a, request, work_a)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        given += struct.pack('<5i3f', who, owner, kind, pressing, charges, *(places[owner == b] if owner <= 21 else (0, 0, 0)))
        given += struct.pack('<3f8i', body, rate, ball_way, moves, now, last, *abilities, aggressive, made['steered'], made['pace']) + b''.join(struct.pack('<3f', *p) for p in path)
        whole, half, real = (lambda n: struct.unpack('<i', m.read(out + n, 4))[0]), (lambda n: struct.unpack('<h', m.read(out + n, 2))[0]), (lambda n, k=1: floats(out + n, k))
        found = done.rax & 0xFF
        want = struct.pack('<' + RESULT, found, whole(0), whole(4), m.read(out + 100, 1)[0], half(12), half(14), whole(56), whole(60), whole(64), whole(68), *real(8), *real(16), *real(104),
                           *real(20, 3), *real(32, 3), *real(44, 3), *real(72, 3), *real(84, 3))
        frames.append((given, want))
        seen[('found' if found else 'not found'), whole(64), whole(0) if found else whole(68)] += 1
    print(dict(seen.most_common(40)))
    return compare(library, 'tackle', [frames], '<' + 2 * BODY + '5i3f3f8i' + '%df' % (3 * POINTS), '<' + RESULT, store, [limits], near=2e-5)


if __name__ == '__main__':
    if len(sys.argv) not in (7, 8): sys.exit(__doc__)
    sys.exit(tackle(*sys.argv[1:]))
