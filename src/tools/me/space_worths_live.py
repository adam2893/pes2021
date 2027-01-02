#!/usr/bin/env python3
"""What a team works out once for its runs into free rooms (space_worths.h) against the original in a recorded match: each time a team thinks, the worth of its lanes and of its runs, and the crowd before the goal.

usage: space_worths_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from delay_live import main
from shape_live import MEN, call
from space_places_live import SpacePlacesCheck
from space_runs_live import SAME

LANES, RUNS, CROWD = 0x1404F8C70, 0x140500A00, 0x14045C960
TABLE, LIST, LISTED, KEPT = 47796, 49248, 200, (150816, 56)


class SpaceWorthsCheck(SpacePlacesCheck):
    WORK = 'space_worths'

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, self.context = g(asked + 16, 'i'), m.pointer(asked)
        context, own, first = self.context, s.team[side], MEN * side
        if not self.runner or not self.filler: return
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        if not hasattr(self, 'board'):
            self.board = m.synthetic('the board of a team', 0x8000)
            m.define(self.board, bytes(0x8000), 'a team', 'a team')
        kept_at = m.pointer(context + 24)
        same = (*SAME, (592, 8), (35871, 11), (36072, 2), (TABLE, 4 * 33 * MEN), (LIST, LISTED))
        kept = [(team + at_, m.read(team + at_, size)) for at_, size in same] + [(kept_at + KEPT[0], m.read(kept_at + KEPT[0], KEPT[1]))]
        for at_, size in same: m.write(team + at_, m.read(own + at_, size))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        beside = self.beside(context, side, s.ask(0x140A3E190, m.pointer(context + 224), 0)) + self.space(context, side)
        if name != 'real':
            for n in range(MEN):
                if r.random() < 0.3: put(team + 41632 + 4 * n, 'i', r.choice((0, 1, 16, 30, 33, 34, 39, 50)))
        tasks = m.read(team + 41632, 44)
        board, world = self.board, self.board + 0x7800
        self.asking = True
        put(board + 8, 'i', side), put(board + 27976, '2Q', context, team)
        s.ask(LANES, board), s.ask(RUNS, board)
        table, worth = m.read(team + TABLE, 4 * 33 * MEN), dict(struct.iter_unpack('<if', m.read(team + LIST, 88 * 2)))
        want = table + struct.pack('<11f', *(worth.get(first + n, 0.0) for n in range(MEN)))
        put(board + 8, 'Q', world), put(board + 1288, 'Q', kept_at), put(world + 16, 'Q', s.pitch), put(world + 64, '22Q', *s.data), put(world + 608, '3Q', *s.team, context)
        s.ask(CROWD, board)
        attacks = side == (g(s.team[1] + 597, 'B') != 0)
        crowd = m.read(kept_at + 150840, 1) + bytes(3) + m.read(kept_at + 150844, 12)
        want += crowd if crowd[0] else bytes(16)
        self.asking = False
        for at_, data in kept: m.write(at_, data)
        blocks = [*given, beside + tasks + bytes(8), bytes(len(want))]
        out = call(self.port, b'space_worths', blocks)[13]
        for n in range(MEN):
            a, b = (struct.unpack('<33i', x[132 * n:132 * n + 132]) for x in (want, out))
            for k in range(33): self.compare(f'{name} lanes', (side, n, k), struct.pack('<i', a[k]), struct.pack('<i', b[k]), 'i')
            self.seen[f'  {name} lanes judged'] += m.read(own + TABLE + 132 * n, 132) != struct.pack('<33i', *a)
            self.compare(f'{name} run', (side, n), want[4 * (363 + n):][:4], out[4 * (363 + n):][:4], 'f')
            self.seen[f'  {name} run leads somewhere {struct.unpack_from("<f", want, 4 * (363 + n))[0] > 0}'] += 1
        if attacks:
            self.compare(f'{name} crowd', (side, None), want[-16:], out[-16:], 'i2fI')
            self.seen[f'  {name} crowd says {want[-16]}'] += 1
        if want == out: self.calls[self.WORK].append([(b, b) for b in blocks[:-1]] + [(bytes(len(out)), out)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=SpaceWorthsCheck))
