#!/usr/bin/env python3
"""How a man holds back before the offside line (hold_before_line.h) against the original in a recorded match: each time a team thinks, all of its men are asked about the way they are on.

usage: hold_before_line_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import math
import struct
import sys

from delay_live import main
from runs_live import RunsCheck
from shape_live import MEN, call

OFFSIDE, HOLDS_BACK, WITH_LAST = 0x140594A10, 0x140592120, 0x1405922B0
ANSWER = (('offside', 0, 4, 'i'), ('holds back', 4, 8, 'i'), ('with the last man', 8, 12, 'i'))


class HoldCheck(RunsCheck):
    WORK, ANSWER = 'hold_before_line', ANSWER

    def defence(self, context: int, side: int, touch: int) -> None:
        super().defence(context, side, touch)
        m, r, own = self.m, self.r, self.s.team[side]
        m.write(touch + 56, struct.pack('<i', r.choice((0, 3, 4, 5))))
        kept, up, first, second, g = m.pointer(context + 24), self.s.get(own + 596, 'b'), MEN * side, MEN * (1 - side), self.s.get
        line = g(kept + 56 + 20 * (1 - side) + 12, 'f')
        for p in (*r.sample(range(first, first + MEN), 6), *r.sample(range(second, second + MEN), 5)):      # many near the line, on their way forward
            d, way, speed, count = self.s.data[p], (90 if up == 1 else 270) + r.gauss(0, 30), r.choice((8, 14, 20, 27)) / 3.6 / 54, r.choice((2, 3))
            x, z = line + up * r.uniform(-9, 2), g(d + 1380, 'f')
            m.write(d + 1372, struct.pack('<f', x)), m.write(d + 1396, struct.pack('<3f', speed * math.sin(math.radians(way)), 0, speed * math.cos(math.radians(way)))), m.write(d + 1364, struct.pack('<f', way % 360))
            end = x + up * r.uniform(2, 20), z + r.gauss(0, 7)
            for n in range(count): m.write(d + 24 + 12 * n, struct.pack('<3f', x + (end[0] - x) * n / (count - 1), 0, z + (end[1] - z) * n / (count - 1)))
            m.write(d + 8, struct.pack('<3f', end[0], 0, end[1])), m.write(d + 3, bytes([1, count])), m.write(d + 1012, b'\1'), m.write(self.s.stats[p] + 4784, m.read(self.s.ask(0x140A76240, d), 12))
            m.write(self.s.stats[p] + 4772, bytes([r.choice((2, 3, 4, 4))]))
        for n in range(MEN):
            if r.random() < 0.15: m.write(own + 41632 + 4 * n, struct.pack('<i', 30)), m.write(own + 669 + 64 * n, bytes([r.random() < 0.5]))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        kept = [(at_, m.read(team + at_, size)) for at_, size in ((46920, 44), (46860, 1), (41632, 44))]
        for at_, data in kept: m.write(team + at_, m.read(s.team[side] + at_, len(data)))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        for at_, data in kept: m.write(team + at_, data)
        me, number, touch = self.room + 128, self.room + 256, s.ask(0x140A3E190, m.pointer(context + 224), 0)
        for n in range(MEN):
            p = MEN * side + n
            if not g(s.info + 5960 + p, 'B'): continue
            m.write(me, bytes(4) + struct.pack('<I', p) + bytes(48) + struct.pack('<Q', context))
            pace, asks, metres = r.choice((1, 2, 3, 4, 4)), r.choice((0, 2, 3, 4)), r.choice((-1.0, -1.0, 2.5, 0.3))
            paces = []
            m.write(number, struct.pack('<f', metres))
            offside = s.ask(OFFSIDE, context, p, s.data[p], asks, g(number, "I")) & 0xFF
            for what in (HOLDS_BACK, WITH_LAST):
                m.write(number, struct.pack('<i', pace)), s.ask(what, me, s.data[p], number)
                paces.append(g(number, 'i'))
            want = struct.pack('<3i', offside, *paces)
            blocks = [*given, struct.pack('<4if', g(touch + 56, 'i'), n, pace, asks, metres), bytes(len(want))]
            out = call(self.port, b'hold_before_line', blocks)[13]
            if out == want: self.calls[self.WORK].append([(b, want if k == 13 else b) for k, b in enumerate(blocks)])
            about = side, n, 'pace', pace, 'asks', asks, metres, 'task', g(s.team[side] + 41632 + 4 * n, 'i'), 'way', g(s.data[p] + 4, 'B')
            for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
            self.seen[f'  {name} offside: {offside}'] += 1
            for what, now in zip(('holds back', 'with the last man'), paces): self.seen[f'  {name} {what}: {now - pace:+d}'] += 1


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=HoldCheck))
