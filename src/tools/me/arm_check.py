#!/usr/bin/env python3
"""The arm that reaches for an opponent (arm_reach.h) against 0x14080D210, with made-up players inside a frame of a match. Research tool.

usage: arm_check.py <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]

Cases in which the original begins one of the gestures that are not ported are counted apart; the port must then begin nothing.
"""
from __future__ import annotations

import collections
import ctypes
import math
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1

from move_check import CONSTANTS, GENERATOR, MOVE, OBJECT, PATH, PLAYERS, CBlock, MatchFrames, Case, Makers, get, into_a_frame
from port_check import write_calls

FRAME, STARTS, ENDS, LOW, STEP = 0x14080D210, 0x1406F0AA0, 0x1406E5F70, 0x1406EC200, 0x141EB50B0
REACHES, RESTS, IDLES = (3, 4, 8, 9), 20, 24
f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]


def main() -> None:
    library, exe, image, crt, cases, seed = sys.argv[1:7]
    store = next((x[6:] for x in sys.argv[7:] if x.startswith('store=')), '')
    port = ctypes.CDLL(library).match_port_call
    port.restype = ctypes.c_char_p
    m = MatchFrames(exe, image, crt)
    into_a_frame(m)
    c, now = Case(m), {}
    make = Makers(c, int(seed))
    r, some = make.r, make.some
    bits = lambda register: struct.unpack('<f', struct.pack('<I', m.mu.reg_read(register) & 0xffffffff))[0]
    stack = lambda n, kind: get(m.read(m.reg('rsp') + 8 + 8 * n, 4), 0, kind)

    def starts(e) -> None:
        now['asked'] = ('begins', stack(4, 'f'), stack(5, 'i'), stack(6, 'i') & 0xff)
        m.write(now['a'] + 10212, struct.pack('<hB', struct.unpack('<h', struct.pack('<H', m.reg('rdx') & 0xffff))[0], m.reg('r9') & 0xff))
        m.write(now['a'] + 10200, bytes(4))
    def ends(e) -> None:
        now['asked'] = ('ends', bits(UC_X86_REG_XMM1))
        m.write(now['a'] + 10212, struct.pack('<hB', -1, 0)), m.write(now['a'] + 10200, bytes(4))
    m.replace(STARTS, starts), m.replace(ENDS, ends)
    m.replace(LOW, lambda e: e.reg('rax', int(now['low'])))
    m.mu.ctl_flush_tb()

    class Made(dict):
        """Who keeps a goal is asked of two players here (0x140A638C0, replaced by Case)."""
        def __getitem__(self, name: str) -> int: return int(m.reg('rdx') & 0xffffffff in now['keepers']) if name == 'takes' else super().__getitem__(name)

    request = m.synthetic('request', 4096)
    m.define(request, bytes(4096), 'request', 'made up here')
    good, wrong, gestures, shown, stored = collections.Counter(), collections.Counter(), collections.Counter(), 0, []
    for n in range(int(cases)):
        i = r.randrange(22)
        make.a = a = now['a'] = m.pointer(m.pointer(PLAYERS + 8 * i) + 2008)
        other = r.randrange(11) + (0 if i > 10 else 11)
        kept, moved = m.read(a, OBJECT), c.moves[other]
        try:
            make.surroundings(i)
            state = some(3, 3, 3, 1, 4, 6, 9, 16, 23)
            make.player(i, state)
            kind = some(2, 2, 2, 2, 3, 4, 4, 5, 7, 8, 9, 10, 13, 16, 21)
            facing, place = make.facing, struct.unpack('<3f', c.vector(a + 8))
            reaches = r.random() < 0.4
            # An opponent near him, often on the way he goes.
            far, way = r.uniform(0.1, some(0.6, 1.2, 2.2)), math.radians(facing + some(r.uniform(-25, 25), r.uniform(-180, 180)))
            goes, kmh = facing + some(r.uniform(-20, 20), r.uniform(-60, 60), 180 + r.uniform(-60, 60)), some(0.0, r.uniform(1, 10), r.uniform(8, 30))
            step = kmh / 3.6 / c.rate
            data, his = c.player_data(other), c.action(other)
            at = place[0] + far * math.sin(way), 0.0, place[2] + far * math.cos(way)
            make.put(data + 1372, '3f', *at), make.put(data + 1396, '3f', step * math.sin(math.radians(goes)), 0.0, step * math.cos(math.radians(goes)))
            make.put(data + 1364, 'f', f32((goes + r.uniform(-30, 30)) % 360)), make.put(data + 1456, 'i', some(1, 5) if kmh < 3 else 3), make.put(data + 1488, 'i', some(0, 5))
            make.put(his + 1, 'B', some(2, 2, 2, 4, 4, 7, 9, 16, 17, 20, 12)), make.put(his + 200, 'f', some(1.6, 1.6, 1.6, 1.6, 0.7)), make.put(his + 284, 'f', f32((facing + 180 + r.uniform(-120, 120)) % 360))
            c.moves[other] = c.moving(other)
            lists, square = m.pointer(m.pointer(a + 2744 + 0x3008) + 24), f32((at[0] - place[0]) ** 2 + (at[2] - place[2]) ** 2)
            make.put(lists + 142924 + 200 * i + (0 if i > 10 else 88), 'if', other, square)
            make.put(lists + 141524 + 5800 + 88 * i + 4 * other, 'f', f32(math.degrees(math.atan2(at[0] - place[0], at[2] - place[2])) % 360))
            ball = tuple(f32(p + r.uniform(-1, 1) * some(1, 6, 20)) for p in at)
            make.put(c.path + 136, '3f', ball[0], 0.11, ball[2])
            for p in (i, other):
                there = struct.unpack('<3f', c.vector(c.player_data(p) + 1372))
                make.put(lists + 149438 + p, 'B', 0), make.put(lists + 149264 + 88 * (p > 10), 'f', f32((ball[0] - there[0]) ** 2 + (ball[2] - there[2]) ** 2))
            make.put(lists + 149548, '3f', ball[0], 0.0, ball[2])
            make.put(lists + 155676, 'i', some(255, other, other, i)), make.put(c.info + 5460, 'i', some(0, 0, 0, 0, 0, 4, 5, 6))
            if r.random() < 0.3: make.put(c.player_data(i) + 1488, 'i', 54)
            # What he does himself.
            touch, use, style = some(0, 0, 1, 2), some(0, 2, 13), some(0, 0, 1, 2, 3, 5)
            make.put(a + 2760, '2B', kind, kind), make.put(a + 2820, 'B', use), make.put(a + 2824, 'B', state), make.put(a + 9329, 'B', touch), make.put(a + 9304, 'B', i)
            if r.random() < 0.6: make.put(a + 10161, 'b', 0)
            if r.random() < 0.05: make.put(a + 2784, 'h', some(2241, 2247, 3047, 3081, 3056, 743, 4024, 4379, 3040, 2252))
            make.put(a + 3044, 'f', f32((facing + r.gauss(0, 50)) % 360))
            now['low'], now['keepers'], c.made = r.random() < 0.1, {p for p in (i, other) if r.random() < 0.05}, Made(c.made)
            if reaches:
                arm, until = some(3, 3, 4, 8, 9, 20, 24), r.uniform(0.2, 0.7)
                clip = -1 if arm == 20 else some(2808, 2789, 2805, 2810, 2813)
            else: arm, until, clip = 0, r.uniform(0, 0.7), -1
            seconds = f32(until - 1 / c.rate * some(0.5, 5, 10))
            make.put(a + 10200, '2fihB', seconds, f32(until), 0, clip, arm != 20 and reaches and r.random() < 0.5), make.put(a + 10215, 'B', arm)
            order = bytearray(make.order())
            struct.pack_into('<i', order, 88, style), struct.pack_into('<i', order, 96, 0)
            work = c.i(c.player_data(i) + 1488)
            struct.pack_into('<i', order, 0, work)
            m.write(request, bytes(order))
            memory = lambda: struct.pack('<iii2f', c.b(a + 10215), get(m.read(a + 10212, 2), 0, 'h'), c.b(a + 10214), c.f(a + 10200), c.f(a + 10204))
            facts, before, given = c.facts(i, c.neighbours()), memory(), m.read(a, OBJECT)
            c.call(STEP, a, c.scratch + 4096, 1)
            more = c.vector(c.scratch + 4096) + struct.pack('<f4i', c.f(a + 3044), touch, use, style, now['low']) + struct.pack('<3i', i in now['keepers'], other in now['keepers'], other)
            more += b''.join(struct.pack('<f', c.f(c.action(p) + 284)) for p in range(22))
            blocks = [given, bytes(order), facts, m.read(c.path, PATH), given[GENERATOR:GENERATOR + 4], bytes(MOVE), CONSTANTS, more, before, bytes(8)]
            buffers = [ctypes.create_string_buffer(b, len(b)) for b in blocks]
            error = port(b'arm', (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
            if error: sys.exit(error.decode())
            now['asked'] = None
            done = m.call(FRAME, a, request)
            if not done.ok: sys.exit('the original stopped: %s, behind %#x; action %d' % (done.stop, m.pointer(m.reg('rsp')), kind))
            theirs, ours, asked = memory(), buffers[8].raw, now['asked']
            use_now = get(theirs, 0, 'i')
            if arm == 0 and i in now['keepers']:      # a goalkeeper's own gestures are not ported; the port has to leave his arms alone
                gestures['keeper', get(ours, 0, 'i')] += 1
                continue
            if use_now not in (0, *REACHES, RESTS, IDLES):
                gestures[use_now, get(ours, 0, 'i')] += 1
                continue
            want = struct.pack('<if', asked is not None and asked[0] == 'begins', asked[1] if asked and asked[0] == 'ends' else -1.0)
            equal = theirs == ours and m.read(a + GENERATOR, 4) == buffers[4].raw and want == buffers[9].raw and (asked is None or asked[0] == 'ends' or use_now == IDLES or asked[1:] == (0.25, 4, 1))
            if m.read(a + GENERATOR, 4) != given[GENERATOR:GENERATOR + 4]: gestures['drew'] += 1
            what = (kind if arm == 0 else 'from %d' % arm, use_now, get(theirs, 4, 'i') if arm == 0 else 0)
            (good if equal else wrong)[what] += 1
            if equal and store: stored.append([(b, x.raw) for b, x in zip(blocks, buffers)])
            if not equal and shown < 8:
                shown += 1
                show = lambda b: struct.unpack('<3i2f', b)
                print('case', n, 'action', kind, 'state', state, 'before', show(before), 'original', show(theirs), asked, 'port', show(ours), struct.unpack('<if', buffers[9].raw), 'drawn', m.read(a + GENERATOR, 4) != given[GENERATOR:GENERATOR + 4],
                      buffers[4].raw != given[GENERATOR:GENERATOR + 4])
        finally:
            make.restore()
            m.write(a, kept)
            c.moves[other] = moved
    if store and not wrong: write_calls(store, {'arm': stored})
    print('begun', {k: v for k, v in sorted(good.items(), key=str) if k[1] in REACHES and k[2]})
    print('others', {k: v for k, v in sorted(good.items(), key=str) if not (k[1] in REACHES and k[2])}, 'gestures', dict(gestures))
    print(f'arm: {good.total() + wrong.total()} frames, {wrong.total()} different', dict(wrong))
    sys.exit(wrong.total() != 0)


if __name__ == '__main__': main()
