#!/usr/bin/env python3
"""Where a man runs to who goes into a free room (space_places.h) against the original in a recorded match: each time a team thinks, each search is made for all of its men, and then the whole choice of a place.

usage: space_places_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM3

from delay_live import main
from shape_live import MEN, NOBODY, call
from space_rules_live import CONSTANTS
from space_runs_live import SAME, SpaceRunsCheck

LIMITS, WANTED, BESIDE_HOLDER, PAST_WING, WHOLE = 0x1405ACA50, 0x14059B180, 0x14059F9A0, 0x1406067C0, 0x140602600
# With the context (c) or the question of the choice (q).
SEARCHES = (('pulls_to_goal', 0x140606860, 'c'), ('on_after_pass', 0x140602B20, 'q'), ('past_mate', 0x140603370, 'q'), ('past_mate_deep', 0x140602F20, 'q'), ('past_marker', 0x14059DC20, 'c'), ('gap', 0x140673AD0, 'f'),
            ('across_ball', 0x1406718F0, 'c'), ('across_wing', 0x1406725F0, 'c'))
CROWD_PLACE, NEAR, BEST, AGAIN = 0x1405988F0, 0x14059ED10, 0x14059BA60, 0x140608430
SAYS = (('with_dribbler', 0x140605180, 'q'), ('outside', 0x140605570, 'q'), ('past_holder', 0x140604A00, 'q'), ('waits_far_side', 0x140603830, 'q'), ('plays_wide', 0x140607BC0, 'q'), ('on_play', 0x140604490, 'q'),
        ('through_crowd', 0x140603D00, 'q'), ('first_at_crossing', 0x1405A0F30, 'c'), ('can_be_played', 0x1406613F0, 'p'), ('passes_ball_man', 0x1405AC6A0, 't'))
# What the answer holds, in the order of run_space_places().
ANSWER = ('limits 2fi2f', 'wanted 3f', 'beside_holder 3f', 'past_wing 3f', *(x[0] + ' i3f' for x in SEARCHES), 'crowd_place 4f', 'crowd_place:strict 4f', 'lane_near i3f', 'best_lane i3fI', 'best_lane:replaces i3fI', 'may_call_again i',
          *(x[0] + ' i' for x in SAYS), 'ALL i3f', 'found 6I4i')


class SpacePlacesCheck(SpaceRunsCheck):
    WORK = 'space_places'

    def defence(self, context: int, side: int, touch: int) -> None:
        if not self.filler: return
        super().defence(context, side, touch)
        m, r, s, g = self.m, self.r, self.s, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        own, kept, first = s.team[side], m.pointer(context + 24), MEN * side
        put(own + 47796, '363i', *(r.choice((0, 30, 45, 50, 50, 60, 80, 100)) for _ in range(363)))
        men = r.sample(range(first, first + MEN), MEN)
        for n, (p, worth) in enumerate(zip(men, sorted((r.uniform(0, 100) for _ in men), reverse=True))): put(own + 49248 + 88 * side + 8 * n, 'if', p, worth), put(own + 49426 + p, 'B', n)
        for n in range(2): put(kept + 150816 + 12 * n, 'i', r.choice((NOBODY, first + r.randrange(MEN))))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, self.context = g(asked + 16, 'i'), m.pointer(asked)
        context, own = self.context, s.team[side]
        if not self.runner or not self.filler: return
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        kept = [(at_, m.read(team + at_, size)) for at_, size in SAME]
        for at_, data in kept: m.write(team + at_, m.read(own + at_, len(data)))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        beside = self.beside(context, side, s.ask(0x140A3E190, m.pointer(context + 224), 0)) + self.space(context, side)
        first, now = MEN * side, g(s.info + 4504, 'i')
        called, since, wanted = r.choice((NOBODY, NOBODY, first + r.randrange(MEN), s.whom(0x1405969B0, context, side))), now - r.choice((7, 400)), r.choice((1, 2, 3, 3, 4, 5))
        choice, question, to, place, more, limits = (self.man + n for n in (0, 1024, 1100, 1116, 1132, 1200))
        put(question, '3Q', context, team, 0), put(question + 24, '4i', side, 0, 0, wanted)
        reach = g(s.ask(CONSTANTS, 0, 195) + 28, 'i')
        self.asking = True
        tries, about, want = [], [], []
        for n in range(MEN):
            p = first + n
            if not g(s.info + 5960 + p, 'B') or g(own + 19456 + 4 * n, 'i') == 0: continue
            chosen = [r.random() < 0.06 for _ in range(6)]
            near, most, lanes, any_way = struct.unpack('<3f', struct.pack('<3f', *self.place(side, p))), r.choice((0, 70, 95)), r.choice((1, 2, 4)), r.random() < 0.5
            tries.append(struct.pack('<7i3f3i', n, *chosen, *near, most, lanes, any_way)), about.append((side, n))
            def found(ok: int, where: int = to) -> bytes: return struct.pack('<i', 1) + m.read(where, 12) if ok & 0xFF else bytes(16)
            def start() -> None: m.write(to, bytes(12)), put(place, '3f', *near)
            start(), m.write(limits, bytes(64)), s.ask(LIMITS, limits, context, 0, p)
            answer = [struct.pack('<2fi2f', g(limits + 4, 'f'), g(limits + 12, 'f'), g(limits + 24, 'i'), *g(limits + 28, '2f'))]
            for function, asks in ((WANTED, (to, context, p)), (BESIDE_HOLDER, (context, p, to)), (PAST_WING, (context, p, to))): m.mu.reg_write(UC_X86_REG_XMM3, 0), s.ask(function, *asks), answer.append(m.read(to, 12))
            for _, function, whom in SEARCHES: start(), answer.append(found(s.ask(function, *((context, 0, p, to) if whom == 'f' else (context if whom == 'c' else question, p, to)))))
            for strict in (0, 1): start(), s.ask(CROWD_PLACE, context, p, to, strict), answer.append(struct.pack('<f', s.xmm0) + (m.read(to, 12) if s.xmm0 >= 0 else bytes(12)))
            start(), answer.append(found(s.ask(NEAR, context, p, place, to, 255, most, lanes, int(any_way))))
            for replaces in (0, 1): start(), put(more, 'I', 0), answer.append(found(s.ask(BEST, context, 0, p, to, more, 100 if replaces else reach, 255, replaces)) + m.read(more, 4))
            m.write(choice, bytes(1000)), put(choice + 668, '9i', since, called, *(p if x else NOBODY for x in chosen[:2]), *(NOBODY,) * 3, *(p if x else NOBODY for x in chosen[2:4])), put(choice + 704, '2i', *(p if x else NOBODY for x in chosen[4:]))
            answer.append(struct.pack('<i', s.ask(AGAIN, choice, question) & 0xFF != 0))
            for _, function, whom in SAYS: start(), answer.append(struct.pack('<i', s.ask(function, *((context, p, place) if whom == 't' else (context, 0, place) if whom == 'p' else (context if whom == 'c' else question, p))) & 0xFF != 0))
            start(), s.ask(WHOLE, choice, to, question, p)
            ok, off = g(to + 4, 'f') >= 0, lambda v: NOBODY if v > 21 else v - first
            answer.append(found(ok))
            answer.append(struct.pack('<6I4i', g(choice + 640, 'I'), *g(choice + 648, '5I'), *(off(g(choice + 672, 'I')) if g(choice + 672, 'I') != called or chosen[2] else NOBODY,), *(off(v) for v in g(choice + 684, '3I'))))
            want.append(answer)
        self.asking = False
        tasks = m.read(team + 41632, 44)
        for at_, data in kept: m.write(team + at_, data)
        blocks = [*given, beside + tasks + struct.pack('<3i', called, since, wanted) + b''.join(tries), bytes(sum(len(x) for a in want for x in a))]
        out, at_ = call(self.port, b'space_places', blocks)[13], 0
        for who, answer in zip(about, want):
            for what, a in zip(ANSWER, answer):
                what, form = what.split()
                b, at_ = out[at_:at_ + len(a)], at_ + len(a)
                self.compare(f'{name} {what}', who, a, b, form)
                if form[:2] in ('i', 'i3'): self.seen[f'  {name} {what} says {struct.unpack_from("<i", a)[0]}'] += 1
                if form == '4f': self.seen[f'  {name} {what} finds {struct.unpack_from("<f", a)[0] >= 0}'] += 1
        if b''.join(x for a in want for x in a) == out: self.calls[self.WORK].append([(b, b) for b in blocks[:-1]] + [(bytes(len(out)), out)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=SpacePlacesCheck))
