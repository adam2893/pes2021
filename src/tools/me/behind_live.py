#!/usr/bin/env python3
"""How a man covers the one who goes at the ball (stand_behind.h) against the original in a recorded match: each time a team thinks, all of its men are asked what they would do in that work.

usage: behind_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [the options of delay_live.py]
Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from delay_live import main
from follow_live import FollowCheck
from shape_live import MEN


class BehindCheck(FollowCheck):
    WORK = 'stand_behind'
    METHODS, PLACE, WAY, MANNER, ACTION, PACE, EARLY, LOOKS, STYLE = 0x1426317F0, 0x1409C8310, 0x1409C8390, 0x1409C9700, 0, 0, 0x1409C8EF0, 0x1409C7DA0, 0x1409C82F0

    def defence(self, context: int, side: int, touch: int) -> None:
        super().defence(context, side, touch)
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        put(s.team[side] + 1772, 'I', 3)                                         # no side closed: the original never writes anything else
        team, kept, first = s.team[side], m.pointer(context + 24), MEN * side
        up, ball = g(team + 596, 'b'), g(kept + 149548, '3f')
        one = r.choice([n for n in range(1, MEN) if g(s.info + 5960 + first + n, 'B')])      # the man whom the others cover, near the ball
        if r.random() < 0.9:
            put(team + 41632 + 4 * one, 'i', 58)
            put(s.data[first + one] + 1372, '3f', ball[0] - up * r.uniform(-4, 9), 0, ball[2] + r.gauss(0, 3))
        for n in range(MEN):
            x, _, z = g(s.data[first + n] + 1372, '3f')
            if r.random() < 0.3: x, z = ball[0] - up * r.uniform(-3, 14), ball[2] + r.gauss(0, 7)
            put(s.data[first + n] + 1372, '3f', x, 0, z) if n != one else None
            far = r.choice((0.8, 2, 5, 12))
            put(team + 620 + 64 * n, '3f', x + r.gauss(0, far), 0, z + r.gauss(0, far))
        if r.random() < 0.3: put(s.ball + 4, 'f', r.choice((1.0, 1.7, 3.0, 6.0))), put(s.ball + 140, 'f', r.choice((1.0, 1.7, 3.0, 6.0)))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        if name == 'real' and self.s.get(team + 597, 'B'): return                # his team has the ball: nobody has this work then, and where he looks is another rule
        super().each(name, at, asked, team)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=BehindCheck))
