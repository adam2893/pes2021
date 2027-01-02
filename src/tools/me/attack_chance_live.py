#!/usr/bin/env python3
"""Whether it is a good moment for a team to go forward (attack_chance.h) against the original in a recorded match: each time a team thinks, as it is, and then with the ball at other places.

usage: attack_chance_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from delay_live import main
from shape_live import MEN, NOBODY, call
from space_runs_live import SAME, SpaceRunsCheck

CHANCE = 0x140581980
# Each question of it, for the count of how often it says yes: a check in which one never does has not looked at that one.
ASKED = (('attacks', 0x1405807D0, (1, 0)), ('too_early', 0x140580A50, ()), ('outnumbers', 0x140581610, ()), ('played_forward', 0x1405A4B90, ()), ('last_row_torn', 0x140581370, ()), ('holder_at_last_row', 0x140581770, ()),
         ('past_last_row', 0x140580EF0, ()), ('mates_before_him', 0x140581460, ()), ('before_goal', 0x140581190, ()), ('few_before_ball', 0x140580C10, ()), ('told_to_go', 0x1405A58B0, ()))


class AttackChanceCheck(SpaceRunsCheck):
    WORK = 'attack_chance'

    def defence(self, context: int, side: int, touch: int) -> None:
        if not self.filler: return
        super().defence(context, side, touch)
        m, r, s, g = self.m, self.r, self.s, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        own, other, now = s.team[side], s.team[1 - side], g(s.info + 4504, 'i')
        put(own + 47267, 'B', r.random() < 0.05), put(own + 47268, 'B', r.randrange(5)), put(other + 42252, 'i', r.choice((1, 2, 3, 3, 4)))
        if r.random() < 0.5: put(s.info + 4512, 'i', r.choice((20, 90, 170, 400)))
        if r.random() < 0.3: put(s.ask(0x140A3E190, m.pointer(context + 224), 1) + 16, 'i', now - r.choice((5, 60, 110, 300)))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, self.context = g(asked + 16, 'i'), m.pointer(asked)
        context, own, other = self.context, s.team[side], s.team[1 - side]
        if not self.runner or not self.filler: return
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        if not hasattr(self, 'board'):
            self.board = m.synthetic('the board of a team', 0x8000)
            m.define(self.board, bytes(0x8000), 'a team', 'a team')
        kept = [(team + at_, m.read(team + at_, size)) for at_, size in SAME]
        for at_, data in kept: m.write(team + at_, m.read(own + at_, len(data)))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        left = r.choice((0, 0, 0, 1, 30)) if name != 'real' else 0
        small = lambda v: v if 0 <= v < 22 else NOBODY
        def touch(k: int) -> bytes:
            where = s.ask(0x140A3E190, m.pointer(context + 224), k)
            return struct.pack('<3i3f', g(where, 'i'), small(s.ask(0x140A62EA0, context, g(where + 4, 'Q')) & 0xFFFFFFFF), g(where + 16, 'i'), *(v * 0.0625 for v in g(where + 80, '3h')))
        sight = struct.pack('<i2fi', left, g(other + 34652, 'f'), g(other + 34968, 'f'), g(s.team[0] + 597, 'B')) + touch(0) + touch(1)
        has_ball, board = g(team + 597, 'B'), self.board
        self.asking = True
        put(board + 8, 'i', side), put(board + 27888, 'i', left), put(board + 27976, '2Q', context, team)
        s.ask(CHANCE, board, has_ball)
        want = m.read(team + 42248, 4) + m.read(board + 27888, 4)
        for what, function, more in ASKED: self.seen[f'  {name} {what} says {s.ask(function, context, side, *((has_ball, 0) if more else ())) & 0xFF != 0}'] += 1
        self.asking = False
        for at_, data in kept: m.write(at_, data)
        blocks = [*given, sight, bytes(8)]
        out = call(self.port, b'attack_chance', blocks)[13]
        self.compare(f'{name} chance', (side, None), want, out, '2i')
        self.seen[f'  {name} chance {struct.unpack("<i", want[:4])[0]}'] += 1
        if want == out: self.calls[self.WORK].append([(b, b) for b in blocks[:-1]] + [(bytes(8), out)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=AttackChanceCheck))
