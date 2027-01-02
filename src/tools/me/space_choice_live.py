#!/usr/bin/env python3
"""Who is sent into a free room, and with what (space_choice.h), against the original in a recorded match: each time a team thinks, its whole choice of these runs.

usage: space_choice_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from delay_live import main
from shape_live import MEN, NOBODY, call
from space_places_live import SpacePlacesCheck
from space_runs_live import SAME
from space_worths_live import LIST, LISTED, RUNS

SELECT, TABLE, CHANCE = 0x140602060, 0x1425C61B0, 30


class SpaceChoiceCheck(SpacePlacesCheck):
    WORK = 'space_choice'

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, self.context = g(asked + 16, 'i'), m.pointer(asked)
        context, own, first, now = self.context, s.team[side], MEN * side, g(s.info + 4504, 'i')
        if not self.runner or not self.filler: return
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        if not hasattr(self, 'board'):
            self.board = m.synthetic('the board of a team', 0x8000)
            m.define(self.board, bytes(0x8000), 'a team', 'a team')
        board, selector, question, scores = self.board, self.board + 0x7000, self.board + 0x7900, self.board + 0x7A00
        same = (*SAME, (540, 4), (620, 704), (41676, 572), (47144, 12), (19456, 44), (LIST, LISTED))
        kept = [(team + at_, m.read(team + at_, size)) for at_, size in same]
        for at_, size in same: m.write(team + at_, m.read(own + at_, size))
        put(team + 540, 'i', now)
        if name != 'real':
            for n in range(MEN):
                if r.random() < 0.3: put(team + 41632 + 4 * n, 'i', r.choice((0, 0, 0, 1, 30, 30, 33, 34, 39, 47)))
                if r.random() < 0.3: put(team + 648 + 64 * n, 'B', 5)
            put(team + 47144, 'B', r.random() < 0.6), put(team + 47148, '2i', *r.sample(range(first, first + MEN), 2))
        put(board + 8, 'i', side), put(board + 27976, '2Q', context, team)
        self.asking = True
        s.ask(RUNS, board)
        self.asking = False
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        beside = self.beside(context, side, s.ask(0x140A3E190, m.pointer(context + 224), 0)) + self.space(context, side)
        small = lambda v: v if 0 <= v < 22 else NOBODY
        beside = beside[:-12] + struct.pack('<3i', g(team + 47144, 'B'), *(small(v) for v in g(team + 47148, '2i')))      # the choice asks for the pair of this frame
        called, since = (r.choice((NOBODY, NOBODY, first + r.randrange(MEN))), now - r.choice((7, 400))) if name != 'real' else (NOBODY, 0)
        wanted, before = r.choice((1, 2, 3, 3, 4)), type(self).orders(self, team)
        m.write(selector, bytes(0x800)), put(selector, 'Q', TABLE), put(selector + 228, 'B', MEN), put(selector + 284, 'i', CHANCE), put(selector + 668, '2i', since, called)
        put(question, '3Q4i', context, team, 0, side, 0, 0, wanted), put(question + 48, 'Q', scores), put(scores, '11f', *(1.0,) * MEN)
        self.asking = True
        s.ask(SELECT, selector, team, question)
        self.asking = False
        want = struct.pack('<2i', small(g(selector + 672, 'i')), g(selector + 668, 'i')) + type(self).orders(self, team)
        for at_, data in kept: m.write(at_, data)
        blocks = [*given, beside + before + struct.pack('<3i', called, since, wanted), bytes(len(want))]
        out = call(self.port, b'space_choice', blocks)[13]
        tasks = [[struct.unpack_from('<i', v, 120 * n + more)[0] for n in range(MEN)] for v, more in ((before, 0), (want, 8), (out, 8))]
        why = [[struct.unpack_from('<i', v, 8 + 120 * n + 88)[0] if t[n] == CHANCE else -1 for n in range(MEN)] for v, t in ((want, tasks[1]), (out, tasks[2]))]
        about = side, 'wanted', wanted, 'before, original, port', *tasks, 'why', *why
        self.compare(f'{name} kept', about, want[:8], out[:8], '2i')
        for n in range(MEN):
            a, b = (v[8 + 120 * n:128 + 120 * n] for v in (want, out))
            self.compare(f'{name} task', (n, *about), a[:56], b[:56], '14i')
            self.compare(f'{name} place', (n, *about), a[56:88], b[56:88], '3fi3fi')
            self.compare(f'{name} manner', (n, *about), a[88:], b[88:], '4i16B')
            if tasks[1][n] == CHANCE: self.seen[f'  {name} {"goes on" if tasks[0][n] == CHANCE else "sent"}, why {why[0][n]}'] += 1
            self.seen[f'  {name} ended for another one'] += tasks[0][n] == CHANCE != tasks[1][n]
        if want == out: self.calls[self.WORK].append([(b, b) for b in blocks[:-1]] + [(bytes(len(out)), out)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=SpaceChoiceCheck))
