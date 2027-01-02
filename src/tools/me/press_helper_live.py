#!/usr/bin/env python3
"""Who helps the man sent to the one with the ball (press_helper.h), against the original in a recorded match: each time a team thinks, it is asked several times, each time with what the time before has
left, and with other things told.

usage: press_helper_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from cover_live import CoverCheck
from delay_live import main
from marking_live import TEAM
from shape_live import MEN, NOBODY, SHAPE, call

HELPS, KEPT, LEVEL = 0x140634470, 12, 41620      # nobody helps below level 300, and the recorded matches are played below it
ANSWER = (('kept', 0, 12, 'i'), ('presses', 12, 56, 'i'), ('shuts', 56, 100, 'i'), *((f'man {n}', 100 + 120 * n, 220 + 120 * n, 'i' * 14 + 'fffifff' + 'i' * 9) for n in range(MEN)))


class PressHelperCheck(CoverCheck):
    WORK, ANSWER = 'press_helper', ANSWER

    def told(self, team: int) -> bytes:
        m = self.m
        return m.read(self.object, KEPT) + struct.pack('<11i', *struct.unpack('<11h', m.read(team + 47244, 22))) + m.read(team + 3100, 44) + type(self).orders(self, team)

    def settled(self, team: int, side: int) -> bytes:
        m, g = self.m, self.s.get
        return m.read(team + 1368, 44) + struct.pack('<11i', *m.read(team + 47300, MEN)) + m.read(team + 1568, 44) + m.read(team + 124, 4) + m.read(team + 120, 4) + m.read(self.s.ball + 24, 4) + \
            struct.pack('<2i', g(team + 41624, 'i') == 3, g(team + 46870, 'B') != 0) + m.read(team + 46964, 44) + m.read(team + 46920, 44) + \
            struct.pack('<4i', g(team + 47268, 'i'), g(team + 42300, 'B') != 0, g(team + 42308, 'i'), g(self.s.info + 5320 + 4 * (1 - side), 'i') == 1)

    def send(self, team: int, side: int, real: bool) -> None:
        """Somebody who goes at the ball in this frame, as 0x140536210 leaves it."""
        m, r, g = self.m, self.r, self.s.get
        for n in range(MEN):
            if g(team + 41632 + 4 * n, 'i') == 58: m.write(team + 41632 + 4 * n, bytes(4))
        before = [n for n in range(MEN) if g(self.s.team[side] + 41632 + 4 * n, 'i') == 58]
        he = before[0] if before and (real or r.random() < 0.8) else None if real or r.random() < 0.3 else r.randrange(MEN)
        m.write(team + 124, struct.pack('<I', NOBODY if he is None else he + MEN * side))
        if he is not None: m.write(team + 41632 + 4 * he, struct.pack('<i', 58))

    def tell_otherwise(self, team: int, side: int) -> None:
        m, r, g = self.m, self.r, self.s.get
        second = MEN * (1 - side)
        for n in range(MEN):
            whom = r.randrange(second, second + MEN) if r.random() < 0.5 else NOBODY
            m.write(team + 1568 + 4 * n, struct.pack('<I', whom)), m.write(team + 1368 + 4 * n, struct.pack('<I', r.randrange(second, second + MEN) if r.random() < 0.5 else NOBODY))
            m.write(team + 41632 + 4 * n, struct.pack('<i', r.choice((0, 0, 0, 1, 1, 50, 54, 54, 54, 61, 61, 60)))), m.write(team + 47300 + n, bytes([r.random() < 0.15]))
            m.write(team + 46964 + 4 * n, struct.pack('<i', r.choice((0, 0, 0, 0, 53)))), m.write(team + 3100 + 4 * n, struct.pack('<I', r.choice((NOBODY, r.randrange(second, second + MEN)))))
        m.write(team + 46870, bytes([r.random() < 0.1])), m.write(team + 42300, bytes([r.random() < 0.15])), m.write(team + 42308, struct.pack('<i', r.choice((0, 50, 269, 270, 271, 400))))
        m.write(team + 41624, struct.pack('<i', r.choice((0, 1, 2, 2, 3)))), m.write(team + 47268, struct.pack('<i', r.choice((0, 1, 2, 2, 2, 3, 4)))), m.write(self.s.ball + 24, struct.pack('<f', r.choice((0, 0.1, 0.1, 0.1, 1.4, 2.0))))
        m.write(self.s.info + 5320 + 4 * (1 - side), struct.pack('<i', r.choice((0, 0, 1)))), m.write(team + 120, struct.pack('<I', r.choice((g(self.s.team[side] + 120, 'I'), g(team + 124, 'I'), *(NOBODY,) * 8))))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        m.write(team + 540, m.read(s.info + 4504, 4))                            # the team's own number of the frame, which the orders are kept with
        if name == 'made up': m.write(team + 620, m.read(s.team[side] + 620, 64 * MEN)), m.write(team + 47268, m.read(s.team[side] + 47268, 4))
        now, own = m.read(team, TEAM), g(team + LEVEL, 'i')
        level = struct.pack('<i', max(own, 500) if name == 'real' else r.choice((own, 299, *(300, 399, 500, 600, 650) * 4)))
        published = m.read(s.team[side] + LEVEL, 12)
        m.write(team + LEVEL, level), m.write(s.team[side] + LEVEL, m.read(team + LEVEL, 12))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640)]
        flags, height, kept = m.read(s.info + 5320, 8), m.read(s.ball + 24, 4), struct.pack('<3I', NOBODY, NOBODY, NOBODY)
        for turn in range(3 if name == 'real' else 5):
            if name == 'made up' and turn in (1, 3): self.tell_otherwise(team, side)
            if name == 'made up' and turn == 4: m.write(team + 42300, bytes(1)), m.write(team + 41676 + 4, struct.pack('<i', 0))
            self.send(team, side, name == 'real')
            m.write(self.object, kept)
            settled, before = self.settled(team, side), self.told(team)
            s.ask(HELPS, self.object, asked, team)
            want = self.told(team)
            kept = want[:KEPT]
            out = call(self.port, b'press_helper', [*given, m.read(team + 3144, SHAPE), settled + before, bytes(len(want))])[13]
            if out == want: self.calls[self.WORK].append([*((b, b) for b in (*given, m.read(team + 3144, SHAPE), settled + before)), (bytes(len(want)), want)])
            had, whom, sent, helper = struct.unpack_from('<I', before, 8)[0], *struct.unpack_from('<3I', want)
            why = struct.unpack_from('<i', want, 12 + 4 * (helper % MEN))[0] if helper < 22 else 0
            about = side, 'turn', turn, 'whom', whom, 'sent', sent, 'had', had, 'helper', helper, 'port', *struct.unpack_from('<3I', out)
            for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
            self.seen[f'  {name} {"goes on" if had < 22 and had == helper else "ends" if had < 22 and helper > 21 else "changes" if had < 22 else "begins" if helper < 22 else "nobody"}, occasion {why}'] += 1
        m.write(team, now), m.write(s.info + 5320, flags), m.write(s.ball + 24, height), m.write(s.team[side] + LEVEL, published)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=PressHelperCheck))
