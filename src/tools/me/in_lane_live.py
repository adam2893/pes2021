#!/usr/bin/env python3
"""How a man closes the way of a pass (stand_in_lane in pass_lanes.h) against the original in a recorded match: each time a team thinks, all of its men are asked what they would do in that work.

usage: in_lane_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [the options of delay_live.py]
Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from delay_live import main
from follow_live import FollowCheck
from shape_live import MEN


class InLaneCheck(FollowCheck):
    WORK = 'stand_in_lane'
    METHODS, PLACE, WAY, MANNER, ACTION, PACE, EARLY, LOOKS, STYLE = 0x142639F18, 0x1409C6D80, 0x1409C6DA0, 0, 0x1409C6B90, 0x1409C6E20, 0, 0x140515610, 0x1409C6C20

    def defence(self, context: int, side: int, touch: int) -> None:
        super().defence(context, side, touch)
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        team, kept, first, second = s.team[side], m.pointer(context + 24), MEN * side, MEN * (1 - side)
        ball, holder = g(kept + 149548, '3f'), g(kept + 155676, 'I')
        for n in range(MEN):
            whom = r.randrange(second, second + MEN)
            put(team + 1568 + 4 * n, 'I', whom)
            if r.random() < 0.2: put(team + 47312, 'I', whom)
            there, t = g(s.data[whom] + 1372, '3f'), r.uniform(0.3, 1.0)
            far, near = r.choice((0.3, 1, 3, 10)), r.choice((0.2, 0.8, 3, 9))
            x, z = ball[0] + (there[0] - ball[0]) * t + r.gauss(0, far), ball[2] + (there[2] - ball[2]) * t + r.gauss(0, far)
            put(team + 620 + 64 * n, '3f', x, 0, z), put(s.data[first + n] + 1372, '3f', x + r.gauss(0, near), 0, z + r.gauss(0, near))
            if holder < 22 and r.random() < 0.15: put(s.data[holder] + 1516, '3f', *there)
            if holder < 22 and r.random() < 0.1: put(s.data[holder] + 1364, 'f', g(kept + 147324 + 4 * (first + n + 22 * holder), 'f') % 360)

    def compare(self, name: str, about: tuple, *more) -> None:
        """In the real situation only who shuts somebody out does this work, and only without the ball is it known where he looks."""
        g, team = self.s.get, self.s.team[about[0]]
        if name.startswith('real') and g(team + 1568 + 4 * about[1], 'I') > 21: self.seen['left out: shuts nobody out'] += 1
        elif name == 'real look' and g(team + 597, 'B'): self.seen['left out: the look of a man whose team has the ball'] += 1
        else: super().compare(name, about, *more)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=InLaneCheck))
