#!/usr/bin/env python3
"""Who could run into a free room (space_runs.h) against the original in a recorded match: each time a team thinks, its choice of candidates, and each question of it about each man.

usage: space_runs_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from delay_live import main
from shape_live import MEN, NOBODY, call
from space_rules_live import SpaceRulesCheck

CANDIDATES, SWITCH = 0x140606CD0, 0x140CA1A50
TEAM = (('is_settled', 0x140593290, ()), ('team_goes', 0x1405938A0, (126,)), ('team_goes:counter', 0x1405938A0, (31,)))
# What is asked about each man: with the context (c) or the question of the choice (q), the man, and the rest.
MAN = (('through', 0x140A54130, 'c', (3,)), ('comes_back', 0x14060A4D0, 'q', ()), ('just_ran', 0x14060A750, 'q', ()), ('on_wing', 0x140608570, 'c', ()), ('in_for_cross', 0x1406087A0, 'c', ()), ('comes_out', 0x140609350, 'c', ()),
       ('after_short_pass', 0x140608AC0, 'c', 'kind'), ('before_goal', 0x140608F40, 'c', ()), ('round_ball', 0x140607E00, 'c', ()), ('past_line', 0x140608180, 'c', ()), ('diagonal', 0x14059F250, 'c', 'places'),
       ('others_first', 0x140609B40, 'q', ()), ('behind_back', 0x140609E60, 'q', ()), ('hides_well', 0x1406046B0, 'q', ()), ('can_be_found', 0x14060A100, 'q', ()), ('may_go_in', 0x1405A8290, 'c', (0,)))
CHOSEN = ('past_wing', 'wing_play', 'beside_holder', 'round_ball', 'past_line', 'before_goal')
SAME = ((596, 2), (18156, 16844), (42248, 4), (47266, 2), (47288, 4), (49448, 2), (41632, 44), (46920, 44), (46860, 1))       # what the choice reads of the team that is being thought out: here as it was last


class SpaceRunsCheck(SpaceRulesCheck):
    WORK = 'space_runs'

    def defence(self, context: int, side: int, touch: int) -> None:
        if not self.filler: return
        super().defence(context, side, touch)
        m, r, s, g = self.m, self.r, self.s, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        own, kept, now, first = s.team[side], m.pointer(context + 24), g(s.info + 4504, 'i'), MEN * side
        put(own + 42248, 'i', r.choice((1, 2, 2, 0) if r.random() < 0.5 else (1, 2))), put(own + 47288, 'I', r.getrandbits(11) | r.getrandbits(11)), put(own + 49448, 'H', r.getrandbits(11) & r.getrandbits(11) & r.getrandbits(11))
        put(own + 47267, 'B', r.random() < 0.2)
        for n in range(MEN):
            if r.random() < 0.7: put(own + 46920 + 4 * n, 'i', 48)
            if r.random() < 0.3: put(own + 652 + 64 * n, 'i', r.choice((0, 1, 2, 2)))
        if r.random() < 0.5:                                                     # a pass has just been played by one of them
            by = first + r.randrange(1, MEN)
            (x, _, z), b = g(s.data[by] + 1372, '3f'), g(kept + 149548, '3f')
            far, wide = r.uniform(3, 18), r.choice((-1, 1)) * r.uniform(0, 14)
            put(s.data[by] + 1372, '3f', max(-52, min(52, b[0] - g(own + 596, 'b') * far * r.choice((1, 1, -0.3)))), 0, max(-33, min(33, b[2] + wide)))
            put(touch + 4, 'Q', s.ask(0x140A62FE0, context, by))
            put(touch, 'i', r.choice((1, 1, 2, 3))), put(touch + 16, 'i', now - r.choice((0, 2, 10, 40)))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, self.context = g(asked + 16, 'i'), m.pointer(asked)
        context, own = self.context, s.team[side]
        if not self.runner or not self.filler or s.ask(SWITCH, 23) & 0xFF == 0: return
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        kept = [(at_, m.read(team + at_, size)) for at_, size in SAME]
        for at_, data in kept: m.write(team + at_, m.read(own + at_, len(data)))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        beside = self.beside(context, side, s.ask(0x140A3E190, m.pointer(context + 224), 0)) + self.space(context, side)
        if name != 'real':
            for n in range(MEN):
                if r.random() < 0.3: put(team + 41632 + 4 * n, 'i', r.choice((0, 1, 16, 30, 33, 34, 38, 39, 50)))
        first, off = MEN * side, lambda v: v - MEN * side if v < 22 else NOBODY
        called = r.choice((NOBODY, first + r.randrange(MEN), s.whom(0x1405969B0, context, side))) if name != 'real' else NOBODY
        now, since = m.read(team + 41632, 44), g(s.info + 4504, 'i') - 7 if called != NOBODY else 0
        choice, question, more = self.man, self.man + 1024, self.man + 1280
        m.write(choice, bytes(1400)), put(choice + 668, '2i', since, called if called != NOBODY else 255), put(question, '3Qi', context, team, 0, side)
        self.asking = True
        men = s.ask(CANDIDATES, choice, question, team) & 0xFFFFFFFF
        found = [men, *(off(v) for v in g(choice + 676, '2I')), *(off(v) for v in (g(choice + 696, 'I'), *g(choice + 700, '3I')))]
        keeps = g(choice + 668, '2i')
        found += [NOBODY if keeps[1] > 21 else keeps[1], keeps[0]]
        for _, function, rest in TEAM: found.append(s.ask(function, context, side, *rest) & 0xFF != 0)
        for n in range(MEN):
            if not g(s.info + 5960 + first + n, 'B'):
                found += [0] * len(MAN)
                continue
            for _, function, whom, rest in MAN:
                m.write(more, bytes(64))
                last = (more, more + 16) if rest == 'places' else (more,) if rest == 'kind' else rest
                said = s.ask(function, context if whom == 'c' else question, first + n, *last) & 0xFF != 0
                found.append(g(more, 'B') if rest == 'kind' and said else said)
        self.asking = False
        for at_, data in kept: m.write(team + at_, data)
        want = struct.pack(f'<{len(found)}i', *found)
        blocks = [*given, beside + now + struct.pack('<2i', called, since), bytes(len(want))]
        out = call(self.port, b'space_runs', blocks)[13]
        ours, names = struct.unpack(f'<{len(found)}i', out), ['men', *CHOSEN, 'called', 'since', *(x[0] for x in TEAM), *(x[0] for _ in range(MEN) for x in MAN)]
        for k, (what, a, b) in enumerate(zip(names, found, ours)):
            man = (k - 12) // len(MAN) if k >= 12 else None
            if man is not None and not g(s.info + 5960 + first + man, 'B'): continue
            self.compare(f'{name} {what}', (side, man), struct.pack('<i', a), struct.pack('<i', b), 'i')
            self.seen[f'  {name} {what} says {bin(a).count("1") if what == "men" else a if k < 10 or a < 2 or what == "after_short_pass" else a}'] += what != 'since'
        if want == out: self.calls[self.WORK].append([(b, b) for b in blocks[:-1]] + [(bytes(len(out)), out)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=SpaceRunsCheck))
