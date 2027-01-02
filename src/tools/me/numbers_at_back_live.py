#!/usr/bin/env python3
"""Whether a team is outnumbered before its own goal (numbers_at_back.h) against the original in a recorded match, each frame as it is and with the situation changed.

usage: numbers_at_back_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import collections
import ctypes
import math
import random
import struct
import sys

from command_check import write_calls
from holder_live import nobody_at_a_pad
from shape_live import MEN, NOBODY, Play, Situation, call

NUMBERS = 0x14045C230


class NumbersCheck:
    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int) -> None:
        self.play, self.m, self.port, self.prints, self.made_up, self.r = play, play.m, port, prints, made_up, random.Random(seed)
        self.s, self.calls, self.seen = None, [], collections.Counter()
        play.stop_at(NUMBERS, self.numbers)

    def begin(self) -> None: self.s = Situation(self.m)

    def numbers(self) -> None:
        at = self.m.reg('rcx')
        if self.s is None: self.play.at_rest(self.begin)
        m, s, r = self.m, self.s, self.r
        kept = m.pointer(at + 1288)
        regions = [(at, 1300), (kept + 149548, 1100), (s.info + 5960, 22), *((t, 48000) for t in s.team), *((d, 1800) for d in s.data)]
        for n in range(self.made_up + 1):
            saved = [(where, m.read(where, size)) for where, size in regions]
            if n: self.change(at, kept)
            self.play.at_rest(lambda: self.each('made up' if n else 'real', at, kept))
            for where, old in saved: m.write(where, old)

    def change(self, at: int, kept: int) -> None:
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        line, half = g(s.pitch, '2f')
        ball = r.uniform(-line, line), r.uniform(-half, half)
        put(kept + 149548, '3f', ball[0], 0.1, ball[1]), m.write(at + 18, bytes(r.choice((0, 0, 0, 1, 2, 30)) for _ in range(44))), put(kept + 150632, '2B', r.random() < 0.5, r.random() < 0.5)
        for p in range(22):
            near = r.random() < 0.7
            put(s.data[p] + 1372, '3f', ball[0] + r.gauss(0, 12) if near else r.uniform(-line, line), 0, ball[1] + r.gauss(0, 10) if near else r.uniform(-half, half))
            put(s.data[p] + 1488, 'i', r.choice((1,) * 15 + (5,))), put(s.info + 5960 + p, 'B', r.random() < 0.95)
        for side in range(2):
            follows = [NOBODY] * MEN
            for n in range(MEN):
                if r.random() < 0.6:
                    p = follows[n] = r.randrange(MEN) + MEN * (1 - side)
                    if r.random() < 0.7:                                          # he stands between him and the goal
                        x, _, z = g(s.data[p] + 1372, '3f')
                        put(s.data[n + MEN * side] + 1372, '3f', x + r.uniform(-1, 4), 0, z + r.gauss(0, 1.5))
            put(s.team[side] + 1368, '11i', *follows), put(s.team[side] + 47268, 'i', r.choice((-1, 0, 1, 2, 2, 3, 4)))

    def each(self, name: str, at: int, kept: int) -> None:
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        whole = lambda v: struct.pack('<i', v)
        ask(0x140A3E7D0, m.pointer(m.pointer(at + 8) + 56), s.buffer, 0)
        record = g(s.buffer, 'Q')
        toucher = s.whom(0x140A62E40, s.roster[record & 1], record) if ask(0x140A60530, s.buffer) & 0xFF else NOBODY
        given = b''.join(m.read(s.data[p] + 1372, 12) + struct.pack('<3i', g(s.info + 5960 + p, 'B'), g(s.data[p] + 1488, 'i') == 5, s.whom(0x140A62850, m.pointer(s.registry + 624), p)) for p in range(22))
        for side in range(2): given += struct.pack('<3i', g(s.team[side] + 596, 'b'), g(s.team[side] + 47268, 'i'), ask(0x140A62610, side, s.info, s.team[side]) & 0xFFFFFFFF)
        ask(0x141E532D0)
        given += m.read(kept + 149548, 12) + whole(toucher) + m.read(s.pitch, 4) + m.read(s.pitch + 28, 4) + struct.pack('<f', s.xmm0)
        before = m.read(at + 18, 44) + struct.pack('<2i', *g(kept + 150632, '2B'))
        ask(NUMBERS, at)
        want = m.read(at + 18, 44) + struct.pack('<2i', *g(kept + 150632, '2B'))
        blocks = [given, before]
        out = call(self.port, b'numbers_at_back', blocks)[1]
        if out == want:
            self.seen[name + ': equal'] += 1
            self.calls.append([(given, given), (before, want)])
        else:
            self.seen[name + ': ANOTHER'] += 1
            if self.seen[name + ': ANOTHER'] <= self.prints: print(name, 'original', list(want[:44]), struct.unpack('<2i', want[44:]), 'port', list(out[:44]), struct.unpack('<2i', out[44:]), flush=True)
        self.seen[f'  {name}: outnumbered {struct.unpack("<2i", want[44:])}'] += 1


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    if 'pad' not in options: nobody_at_a_pad(play)
    check = NumbersCheck(play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1)))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key, count)
    if 'store' in options: write_calls(options['store'], {'numbers_at_back': check.calls[::max(1, len(check.calls) // int(options.get('stored', 60)))][:int(options.get('stored', 60))]})
    return any('ANOTHER' in str(k) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
