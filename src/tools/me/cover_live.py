#!/usr/bin/env python3
"""Who covers the first man at the ball, and where (cover.h), against the original in a recorded match: each time a team thinks, it is asked, with what it kept before and with other things kept.

usage: cover_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

import port_check
from delay_live import DelayCheck, main
from marking_live import TEAM
from shape_live import MEN, NOBODY, call

COVER, MEMORY = 0x1406315B0, 76                                                  # what it keeps lies 92 bytes before what the marking keeps
ANSWER = (('first', 0, 4, 'i'), ('place', 4, 16, '3f'), ('row', 16, 20, 'i'), ('men', 20, 28, 'i'), ('spot 0', 28, 40, '3f'), ('spot 1', 40, 52, '3f'), ('sides', 52, 56, 'i'), ('close', 56, 60, 'i'), ('behind', 60, 64, 'i'),
          ('had', 64, 76, 'i'), ('waits', 76, 84, 'i'), *((f'man {n}', 84 + 120 * n, 204 + 120 * n, 'i' * 14 + 'fffifff' + 'i' * 9) for n in range(MEN)))


class CoverCheck(DelayCheck):
    WORK, ANSWER = 'cover', ANSWER

    def begin(self) -> None:
        super().begin()
        files = self.m.pointer(self.m.pointer(self.m.pointer(port_check.TUNING)) + 8 * 187), self.m.pointer(self.m.pointer(self.m.pointer(port_check.TUNING)) + 8 * 186)
        self.sections = b''.join(self.m.read(self.m.pointer(file + 8) + 8, 144) for file in files)

    def defence(self, context: int, side: int, touch: int) -> None:
        super().defence(context, side, touch)
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        team, kept, first = s.team[side], m.pointer(context + 24), MEN * side
        up, ball, (line, half) = g(team + 596, 'b'), g(kept + 149548, '3f'), g(s.pitch, '2f')
        inside = lambda x, z: (max(-line, min(line, x)), 0.0, max(-half, min(half, z)))
        for n in range(MEN): put(team + 41632 + 4 * n, 'i', r.choice((0, 0, 1, 50, 50, 54, 54, 54, 51, 52, 60)))
        there = [n for n in range(1, MEN) if g(s.info + 5960 + first + n, 'B')]      # a man off the pitch is not in the kept lists
        one = r.choice(there)                                                # the first man, and how he stands to the ball and the goal
        if r.random() < 0.9: put(team + 41632 + 4 * one, 'i', 58)
        put(team + 120, 'I', r.choice((NOBODY, NOBODY, first + one, first + r.choice(there))))
        x, z = ball[0] - up * r.uniform(-4, 9), ball[2] + r.gauss(0, 4)
        put(s.data[first + one] + 1372, '3f', *inside(x, z)), put(s.data[first + one] + 8, '3f', *(inside(x + r.gauss(0, 5), z + r.gauss(0, 5)) if r.random() < 0.7 else inside(x, z)))
        for p in range(22): m.write(s.stats[p] + 4784, m.read(s.ask(0x140A76240, s.data[p]), 12))             # what was published of a way is the way
        place = {first + n: g(s.data[first + n] + 1372, '3f') for n in range(MEN)}
        for where, far in ((149260, lambda a: (a[0] - ball[0]) ** 2 + (a[2] - ball[2]) ** 2), (141748, lambda a: abs(a[0] + line)), (142236, lambda a: abs(a[0] - line))):
            listed = [p for p, _ in (g(kept + where + 88 * side + 8 * n, 'if') for n in range(MEN)) if 0 <= p < 22]
            for n, p in enumerate(sorted(listed, key=lambda p: far(place[p]))): put(kept + where + 88 * side + 8 * n, 'if', p, far(place[p])), put(kept + where + 178 + p, 'B', n)
        for p in range(22): put(s.action[p] + 1, 'B', r.choice((2, 2, 2, 3, 3, 3, 13, 20, 7, 4, 16)))
        for row in range(3): put(team + 34665 + 20 * row, 'B', max(0, g(team + 34664 + 20 * row, 'B') - r.choice((0, 0, 0, 1))))
        back, mid = g(team + 34652, 'f'), g(team + 34672, 'f')
        put(team + 34948, '3f', back + r.uniform(-1, 4), back + r.uniform(-3, 3), mid + r.uniform(-3, 3)), put(team + 1772, 'I', r.choice((3,) * 9 + (2,)))
        put(s.ball + 4, 'f', r.choice((0.11, 0.11, 0.11, 1.0, 2.5, 6.0)))
        if r.random() < 0.06: put(touch, 'i', 3), put(touch + 28, 'i', 4)

    def other_memory(self, before: bytes) -> bytes:
        """Something else kept, in the original's order: whom they had, whose cover that was, the waits, the plan."""
        r = self.r
        man = lambda: r.choice((NOBODY, r.randrange(MEN), r.randrange(MEN)))
        plan = struct.pack('<I3f4I6f4B', man(), 0, 0, 0, r.randrange(4), man(), man(), 0, *(0,) * 6, r.randrange(4), r.randint(0, 1), r.randint(0, 1), 0)
        plan = plan[:28] + bytes(24) + plan[-4:]
        waits = r.choice((0, 0, 0, 1, 7)), r.choice((0, 0, 0, 1, 7))
        return struct.pack('<5I', man(), man(), r.choice((NOBODY, struct.unpack_from('<I', before, 20)[0])), *waits) + plan

    def as_kept(self, v: bytes) -> bytes:
        """CoverMemory."""
        return v[20:72] + struct.pack('<3i', *v[72:75]) + v[:20]

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g = self.m, self.s, self.s.get
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        m.write(team + 540, m.read(s.info + 4504, 4))                            # the team's own number of the frame, which the orders are kept with
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640)]
        keeps, now, told = self.object, m.read(team, TEAM), lambda: type(self).orders(self, team)
        orders, memory = told(), m.read(at - 92, MEMORY)
        for turn in range(4):
            if turn and name == 'made up' and turn != 2: memory = self.other_memory(memory)                      # the third: with what the one before has left
            m.write(keeps, memory)
            self.ask_cover(keeps, asked, team)
            after = m.read(keeps, MEMORY)
            want = self.as_kept(after) + told()
            m.write(team, now)
            blocks = [*given, self.sections, self.as_kept(memory) + orders, bytes(len(want))]
            out = call(self.port, b'cover', blocks)[13]
            if out == want: self.calls['cover'].append([(b, want if k == 13 else b) for k, b in enumerate(blocks)])
            about = side, 'first', struct.unpack_from('<i', want)[0], 'turn', turn, 'row', struct.unpack_from('<i', want, 16)[0], 'close', struct.unpack_from('<i', want, 56)[0]
            for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
            v = struct.unpack_from('<i3f3i6f6i', want)
            self.seen[f'  {name} row {v[4]} close {v[14]} behind {v[15]}'] += 1
            if v[14]: self.seen[f'  {name} sides {v[13]}'] += 1; self.seen[f'  {name} covered by {sum(n != NOBODY for n in v[5:7])}'] += 1
            memory = after

    def ask_cover(self, keeps: int, asked: int, team: int) -> None: self.s.ask(COVER, keeps, asked, team)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=CoverCheck))
