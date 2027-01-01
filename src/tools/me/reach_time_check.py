#!/usr/bin/env python3
"""How long a player needs to a place, against the original's estimate, with players made up inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: reach_time_check.py <library> <exe> <image> <ucrtbase.img> <count of cases> <seed> [<calls to write>]
reach_time.h: time_to_reach against 0x1406B9270, and how soon he can trap or tackle at the earliest (TrapRules::soonest, soonest_tackle) against 0x1406B3D60. The players are those of move_check.py, in every state of movement; here they are also in the middle of an action, with every kind of clip.
"""
from __future__ import annotations

import collections
import ctypes
import math
import os
import struct
import sys

from move_check import CBlock, DONE, OBJECT, PLAYERS, TOP_PACE, Case, Makers, MatchFrames, into_a_frame
from port_check import write_calls

ESTIMATE, TOUCHES, OWN_STEP, SOONEST, SECTION = 0x1406B9270, 0x140A3E190, 0x140A6C8F0, 0x1406B3D60, 0x141E5CA20
GIVEN, OUT = '<ifBBBBi2f2f3f3f5i3f3i3ffi', '<fiiii'
KINDS = (2, 2, 2, 2, 3, 3, 0, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 18, 20, 56, 61, 69, 72, 74, 80, 82, 87)


def main() -> int:
    library, exe, image, crt, cases, seed, *store = sys.argv[1:]
    port = ctypes.CDLL(os.path.abspath(library)).match_port_call
    port.restype = ctypes.c_char_p
    m = MatchFrames(exe, image, crt)
    into_a_frame(m)
    c = Case(m)
    make = Makers(c, int(seed))
    r, pick = make.r, make.r.choice
    place, out = m.synthetic('place', 64), m.synthetic('answer', 64)
    for at in (place, out): m.define(at, bytes(64), 'made up', 'made up')
    pitch = struct.unpack('<2f', m.read(m.pointer(c.registry + 10920), 8))
    tackles = m.call(SECTION, m.pointer(0x1437F4808), 60).rax   # section tackle.o: the speed from which he tackles out of a run, 60ths left out at the start
    tackles = m.read(tackles + 36, 4) + m.read(tackles + 52, 4)
    seen, wrong, calls = collections.Counter(), collections.Counter(), []
    for n in range(int(cases)):
        i, state = r.randrange(22), pick(DONE + (11, 17, 17))
        make.a = a = m.pointer(m.pointer(PLAYERS + 8 * i) + 2008)
        make.surroundings(i), make.player(i, state)
        put, kind, clip = make.put, pick(KINDS), r.randrange(4389) if r.random() < 0.5 else c.i(a + 2784) & 0xffff
        size, data, body = pick((1.0, r.uniform(0.86, 1.12))), c.player_data(i), m.pointer(a + 2568)
        me, facing = struct.unpack('<3f', m.read(a + 8, 12)), c.f(a + 32)
        put(a + 2761, 'B', kind), put(a + 2784, 'h', clip), put(a + 9329, 'B', pick((0, 0, 1, 2, 5)))
        put(m.pointer(body + 240) + 192, 'f', size), put(body + 0x1b2, 'B', pick((0, 1, 1))), put(body + 0x1b4, 'f', r.uniform(0, 1))
        for at in (10132, 10152): put(a + at, 'i', r.randrange(-1, 4))
        put(a + 13540, '3f', me[0] + r.uniform(-1.5, 1.5), me[1], me[2] + r.uniform(-1.5, 1.5)), put(a + 13616 + 501, 'B', 0)
        told = [r.uniform(-0.15, 0.15), 0, r.uniform(-0.15, 0.15)] if r.random() < 0.3 else [x - y for x, y in zip(me, struct.unpack('<3f', m.read(a + 20, 12)))]
        put(data + 1396, '3f', *told), put(data + 1364, 'f', facing), put(data + 1456, 'i', pick((3, 3, 0, 1, 5)))
        now = c.i(c.info + 4504)
        log = m.pointer(m.pointer(a + 2744 + 0x3008) + 224)
        touch = m.call(TOUCHES, log, 0).rax
        by, since = pick((i, r.randrange(22))), pick((2, 8, 11, 12, 40))
        put(touch, 'iii', 1, by // 11, c.i(m.pointer(c.registry + 40 * 0xA3 + 40 * (by // 11)) + 4 + 4 * (by % 11))), put(touch + 16, 'i', now - since)
        c.made['elapsed'] = pick((0, 3, r.randrange(90), r.randrange(40)))
        far, way = pick((r.uniform(0, 1.5), r.uniform(0, 4), r.uniform(3, 30), 100 * (r.random() < 0.1))), math.radians(pick((facing + r.uniform(-60, 60), r.uniform(0, 360), make.way + r.uniform(-20, 20))))
        put(place, '3f', me[0] + far * math.sin(way), 0, me[2] + far * math.cos(way))
        pace, elsewhere, stops = pick((4, 4, 3, 2, 1, 0, 5)), int(r.random() < 0.4), int(r.random() < 0.4)
        next_place = m.pointer(m.pointer(a + 2744 + 0x3008) + 24) + 149548
        put(next_place, '3f', r.uniform(-50, 50), 0.1, r.uniform(-30, 30))
        c.call(TOP_PACE, a)
        put(a + 13552, 'i4f', -5, c.f(a + 14204), 0.0, size, 0.0)   # what it keeps for a frame; body and highest pace it takes from the last one
        ability = lambda at: c.b(c.abilities(i) + at)
        step = [struct.unpack('<f', struct.pack('<f', x - y))[0] for x, y in zip(me, struct.unpack('<3f', m.read(a + 20, 12)))]
        given = struct.pack(GIVEN, i, size, ability(39), ability(43), ability(21), c.made['short'], c.i(data + 1488), c.rate, c.f(body + 0x1b4) if c.b(body + 0x1b2) else -1.0, *pitch, *step,
                            *struct.unpack('<3f', m.read(m.call(OWN_STEP, data, out + 16).rax, 12)), kind, c.made['elapsed'], c.b(a + 9329), by == i, since, *struct.unpack('<3f', m.read(place, 12)), pace, elsewhere, stops,
                            *struct.unpack('<3f', m.read(next_place, 12)), *struct.unpack('<fi', tackles))
        his = m.read(a, OBJECT)
        put(out, '4i', 0, 0, 0, 0)
        done = m.call(ESTIMATE, a, out, out + 4, pace, place, stops, elsewhere, 2, 0, max_insns=2_000_000)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        sent = done.rax & 0xff
        want = m.read(out, 4) + struct.pack('<ii', c.b(out + 4), sent) if sent else bytes(12)
        soonest = [m.call(SOONEST, a, kind, 0) for kind in (7, 13)]
        if not all(x.ok for x in soonest): sys.exit('the original stopped: ' + ' '.join(str(x.stop) for x in soonest))
        want += struct.pack('<ii', *(x.rax & 0xffff for x in soonest))
        blocks = [ctypes.create_string_buffer(x, len(x)) for x in (his, given, bytes(20))]
        error = port(b'reach_time', (CBlock * 3)(*(CBlock(ctypes.cast(x, ctypes.c_char_p), len(x)) for x in blocks)), ctypes.c_size_t(3))
        if error: sys.exit(error.decode())
        got, label = blocks[2].raw, (kind if kind not in (2, 3) else 'moves', state)
        seen[label] += 1
        if got != want:
            wrong[label] += 1
            if sum(wrong.values()) <= int(os.environ.get('SHOW', 12)):
                print(n, 'state', state, 'kind', kind, 'clip', clip, 'played', c.made['elapsed'], 'pace', pace, 'elsewhere', elsewhere, 'stops', stops, 'far %.2f' % far, 'original', struct.unpack(OUT, want), 'port',
                      struct.unpack(OUT, got))
        else: calls.append([(his, his), (given, given), (bytes(20), want)])
        make.restore()
    print('of (action, state):', len(seen), 'pairs; different:', dict(wrong.most_common(12)))
    print(f'reach_time: {sum(seen.values())} cases, {sum(wrong.values())} different')
    if store and not wrong: write_calls(store[0], {'reach_time': calls})
    return wrong.total() != 0


if __name__ == '__main__': sys.exit(main())
