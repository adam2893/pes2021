#!/usr/bin/env python3
"""Which opponents a team shuts out while another one has the ball, and who does it (pass_lanes.h), against the original in a recorded match: each time a team thinks, it is asked, with what it told
its men before and with other things told.

usage: lanes_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from cover_live import CoverCheck
from delay_live import main
from marking_live import TEAM
from shape_live import MEN, NOBODY, call

LANES, LISTS = 0x140635AB0, 148
TIGHT, WIDE = 46816, 46857                                                       # two flags that the port does not know: of the other team there are no lanes with the first, with the second they reach farther
ANSWER = (('shut out', 0, 44, 'i'), *((f'man {n}', 44 + 120 * n, 164 + 120 * n, 'i' * 14 + 'fffifff' + 'i' * 9) for n in range(MEN)))


class LanesCheck(CoverCheck):
    WORK, ANSWER = 'lanes', ANSWER

    def told(self, team: int) -> bytes: return self.m.read(team + 1568, 44) + type(self).orders(self, team)

    def tell_otherwise(self, team: int, second: int) -> None:
        """Other tasks, men to look after and men shut out, in what the team is working on."""
        m, r = self.m, self.r
        for n in range(MEN):
            whom = r.randrange(second, second + MEN) if r.random() < 0.5 else NOBODY
            m.write(team + 1568 + 4 * n, struct.pack('<I', whom))
            m.write(team + 41632 + 4 * n, struct.pack('<i', 61 if whom < 22 and r.random() < 0.7 else r.choice((0, 0, 1, 1, 50, 54, 54, 54, 58, 51))))
            m.write(team + 1368 + 4 * n, struct.pack('<I', r.randrange(second, second + MEN) if r.random() < 0.5 else NOBODY))
            m.write(team + 47300 + n, bytes([r.random() < 0.4]))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g = self.m, self.s, self.s.get
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        if name == 'made up': m.write(s.team[1 - side] + TIGHT, bytes(1)), m.write(s.team[side] + WIDE, bytes(1))
        elif g(s.team[1 - side] + TIGHT, 'B') or g(s.team[side] + WIDE, 'B'): self.seen['left out: a flag that the port does not know'] += 1; return
        m.write(team + 540, m.read(s.info + 4504, 4))                            # the team's own number of the frame, which the orders are kept with
        if name == 'made up': m.write(team + 620, m.read(s.team[side] + 620, 64 * MEN)), m.write(team + 47268, m.read(s.team[side] + 47268, 4))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640)]
        lists, now, before = self.object, m.read(team, TEAM), None
        for turn in range(3):
            m.write(team, now)
            if before: m.write(team + 1568, before[:44]), m.write(team + 41632, b''.join(before[44 + 120 * n:48 + 120 * n] for n in range(MEN)))
            if turn == 1 and name == 'made up': self.tell_otherwise(team, MEN * (1 - side))
            told = m.read(team + 1368, 44) + struct.pack('<11i', *m.read(team + 47300, MEN)) + self.told(team)
            m.write(lists, bytes(LISTS)), s.ask(LANES, lists, asked, team)
            want = self.told(team)
            out = call(self.port, b'lanes', [*given, told, bytes(len(want))])[12]
            if out == want: self.calls['lanes'].append([*((b, b) for b in (*given, told)), (bytes(len(want)), want)])
            shut = [n for n in range(MEN) if struct.unpack_from('<I', want, 4 * n)[0] < 22]
            about = side, 'turn', turn, 'shut out', len(shut), 'of', lists and sum(v < 22 for v in g(lists, '11I'))
            for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
            self.seen[f'  {name} shut out: {len(shut)}'] += 1
            self.seen[f'  {name} with that as their task: {sum(struct.unpack_from("<i", want, 44 + 120 * n)[0] == 61 for n in range(MEN))}'] += 1
            before = want
        m.write(team, now)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=LanesCheck))
