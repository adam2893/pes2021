#!/usr/bin/env python3
"""Feet that stand while clips change or he glides (foot_lead.h) against 0x1406F19F0, with made-up bodies. Research tool.

usage: plant_check.py <library> <exe> <image> <ucrtbase.img> <cases> <seed>

What another part leads (a ball lead) is left out; the standing foot of the clip (0x1406FD740) decides as it does without a lead under way.
"""
from __future__ import annotations

import collections
import ctypes
import math
import random
import struct
import sys

from move_check import FRAME_RATE, PLAYERS, CBlock, MatchFrames, get, into_a_frame

PLANT, KEEPER, FADES, COUNT, FROM, TO = 0x1406F19F0, 0x140A62690, 0x141AF4120, 0x1406B1360, 0x1406B16B0, 0x1406B1400
FIXED = (1721, 1725, 1779, 1886, 1888, 2871, 3264, 3265, 3266, 3267)
WITH_BALL = (4, 5, 6, 7, 8, 9, 10, 18)
OBJECT, LEG = 15360, 320


def main() -> None:
    library, exe, image, crt, cases, seed = sys.argv[1:7]
    port = ctypes.CDLL(library).match_port_call
    port.restype = ctypes.c_char_p
    m = MatchFrames(exe, image, crt)
    into_a_frame(m)
    r, now, rate = random.Random(int(seed)), {}, struct.unpack('<f', m.read(FRAME_RATE, 4))[0]
    def ask(address: int, *arguments: int):
        """Whole number and float of an answer."""
        done = m.call(address, *arguments)
        if not done.ok: raise RuntimeError('%#x: %s' % (address, done.stop))
        return done.rax & 0xffffffff, struct.unpack('<f', struct.pack('<I', done.xmm0 & 0xffffffff))[0]
    some = lambda *values: r.choice(values)
    m.replace(KEEPER, lambda e: e.reg('rax', now['keeper'])), m.replace(FADES, lambda e: e.reg('rax', int(now['fades'])))
    m.mu.ctl_flush_tb()
    good, wrong, shown = collections.Counter(), collections.Counter(), 0
    for n in range(int(cases)):
        i = r.randrange(22)
        a = m.pointer(m.pointer(PLAYERS + 8 * i) + 2008)
        put = lambda at, kind, *values: m.write(a + at, struct.pack('<' + kind, *values))
        parts = m.pointer(m.pointer(a + 2568) + 280)
        legs = [m.pointer(parts + 240), m.pointer(parts + 232)]
        kept, kept_legs = m.read(a, OBJECT), [m.read(leg, LEG) for leg in legs]
        info = m.call(0x1406B0ED0).rax
        try:
            clip = some(*FIXED) if r.random() < 0.1 else 0
            while not clip or (r.random() < 0.9 and not ask(COUNT, info, clip)[0] and clip not in FIXED): clip = r.randrange(1, 4345)
            count, mirrored = ask(COUNT, info, clip)[0], r.randrange(2)
            size, facing, speed = some(*(cm / 180 for cm in (155, 170, 180, 188, 203))), r.uniform(0, 360), some(1.0, r.uniform(0.7, 1.3))
            around = lambda x, z: (x * math.cos(math.radians(facing)) + z * math.sin(math.radians(facing)), z * math.cos(math.radians(facing)) - x * math.sin(math.radians(facing)))
            seconds = r.uniform(0, 1.0)
            if count:
                k = r.randrange(count)
                seconds = r.uniform(ask(FROM, info, clip, k)[1] - 0.05, ask(TO, info, clip, k)[1] + 0.03)
            plays, seconds = r.random() < 0.9, max(seconds, 0.0)
            place, far, way = (r.uniform(-50, 50), 0.0, r.uniform(-30, 30)), some(0.0, 0.01, r.uniform(0, 0.15)), r.uniform(0, 7)
            step = far * math.sin(way), 0.0, far * math.cos(way)
            put(8, '3f', *place), put(20, '3f', *(p - s for p, s in zip(place, step))), put(32, 'f', facing), put(764, '3f', *(s * r.uniform(0.5, 1.2) for s in step))
            put(15128, 'f', size), put(14168, 'f', speed), put(2784, 'h', clip), put(9330, 'B', mirrored), put(13356, 'B', 0), put(0xa04, 'B', 1), put(14174, 'B', 0)
            other = clip % 4000 + 5
            rows = [(clip, 0.0, seconds, 0.02, speed), (other, 0.0, 0.3, 0.02, 1.0)] if plays else [(other, 0.0, 0.3, 0.02, 1.0)]
            for k, row in enumerate(rows): put(852 + 20 * k, 'i4f', *row)
            put(1056, 'i', len(rows))
            # The state, then a body that fits it more or less.
            action, gait, mode = some(2, 2, 3, 4, 4, 7, 9, 11, 13, 17, 18), some(0, 1, 1, 2, 3, 4, 5, 5), some(0, 8, 9, 9, 9, 10, 10)
            put(2761, 'B', action), put(2824, 'B', gait), put(13076, 'i', mode), put(9312, 'I', get(kept, 9312, 'I') & ~0x1820000), put(10392, 'B', 0)
            now['keeper'], now['fades'] = i if r.random() < 0.1 else 255, r.random() < 0.6
            glides, turns = r.random() < 0.1, r.random() < 0.3
            put(1064 + 8, 'i', 2 if glides else 0), put(1232 + 8, 'i', 2 if turns else 0)
            joint = lambda j, at: put(1336 + 12 * j, '3f', *at)
            pelvis = place[0], size * r.uniform(0.7, 1.0), place[2]
            joint(0, pelvis)
            for side in (0, 1):
                state = some(-1, 0, 0, 1, 1, 10, 11, 12) if mode == 9 else some(-1, 0, 0, 1, 1, 10, 10)
                x, z = around((1 - 2 * side) * r.gauss(0.15, 0.2) * size, r.gauss(0, 0.25) * size)
                high = size * some(r.uniform(0.1, 0.15), r.gauss(0.12, 0.008), r.uniform(0.1, 0.4))
                ankle = place[0] + x, high, place[2] + z
                near = lambda at, wide: tuple(p + wide * r.gauss(0, 0.6) for p in at)
                before, held = near(ankle, some(0.0, 0.0005, 0.005, 0.03, 0.1, 0.2)), near(ankle, some(0.00005, 0.0005, 0.001, 0.002, 0.01, 0.03, 0.08, 0.2))
                joint(3 + 3 * side, ankle), put(13124 + 24 * side, '3f', *before), put(13092 - 12 * side, '3f', *held)
                put(13112 + 2 * side, 'h', state), put(13116 + 2 * side, 'h', r.randrange(-1, 8)), put(13120 + side, 'B', r.randrange(2) if state >= 10 else 0)
                put(13104 + 4 * side, 'f', some(0.0, 0.05, 0.1, 0.4, 0.5, 0.7, 0.8, 0.99))
                m.write(legs[side] + 148, struct.pack('<if', r.randrange(4), r.uniform(0, 1))), m.write(legs[side] + 272, struct.pack('<3f', *(r.uniform(-0.1, 0.2) for _ in range(3))))
                m.write(legs[side] + 48, struct.pack('<3f', -1.0, 30.0, r.uniform(0, 30)))
            given, given_legs = m.read(a, OBJECT), b''.join(m.read(leg, LEG) for leg in legs)
            facts = struct.pack('<3f4i', rate, 1.0, get(given, 15128, 'f'), plays, now['fades'], glides, turns) + (b'' if plays else struct.pack('<i', other)) + struct.pack('<ff', seconds, speed)
            facts += struct.pack('<2i', gait in (1, 5) and now['keeper'] != i, action in WITH_BALL)
            buffers = [ctypes.create_string_buffer(b, len(b)) for b in (given, given_legs, facts)]
            error = port(b'planting', (CBlock * 3)(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(3))
            if error: sys.exit(error.decode())
            done = m.call(PLANT, a)
            if not done.ok: sys.exit('the original stopped: %s' % done.stop)

            def told(o: bytes, l: bytes) -> tuple:
                """Whole numbers, then lengths."""
                whole, real = [get(o, 13076, 'i')], []
                for side in (0, 1):
                    whole += [get(o, 13112 + 2 * side, 'h'), get(o, 13116 + 2 * side, 'h'), o[13120 + side], get(l, LEG * side + 148, 'i')]
                    real += [get(o, 13104 + 4 * side, 'f'), *struct.unpack_from('<3f', o, 13092 - 12 * side), *struct.unpack_from('<f', l, LEG * side + 152), *struct.unpack_from('<3f', l, LEG * side + 272)]
                    real += struct.unpack_from('<3f', l, LEG * side + 224) if whole[-1] in (1, 2) else ()
                return whole, real
            theirs, ours = told(m.read(a, OBJECT), b''.join(m.read(leg, LEG) for leg in legs)), told(buffers[0].raw, buffers[1].raw)
            equal = theirs[0] == ours[0] and len(theirs[1]) == len(ours[1]) and all(abs(x - y) < 2e-5 for x, y in zip(theirs[1], ours[1]))
            for side in (0, 1): (good if equal else wrong)[mode, theirs[0][0], get(given, 13112 + 2 * side, 'h'), theirs[0][1 + 4 * side]] += 1
            if not equal and shown < 6:
                shown += 1
                print('case', n, 'mode', mode, 'action', action, 'gait', gait, 'clip', clip, 'plays', plays, 'fades', now['fades'], 'keeper', now['keeper'] == i, 'glides', glides, 'turns', turns)
                for name, value in (('original', theirs), ('port', ours)): print('   ', name, value[0], ' '.join('%.4f' % x for x in value[1]))
        finally:
            m.write(a, kept)
            for leg, data in zip(legs, kept_legs): m.write(leg, data)
    ways = collections.Counter()
    for (_, after, *_), k in (good + wrong).items(): ways[after] += k // 1
    print('feet by mode after:', dict(ways), '; changes of state seen:', len({k[1:] for k in good}))
    print(f'planting: {int(cases)} frames, {wrong.total() // 2} different', dict(wrong.most_common(8)))
    sys.exit(wrong.total() != 0)


if __name__ == '__main__': main()
