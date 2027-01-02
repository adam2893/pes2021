#!/usr/bin/env python3
"""The rules by which a man may run into a free room (space_rules.h) against the original in a recorded match: each time a team thinks, each rule is asked about places for all of its men, and then all rules together.

usage: space_rules_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM2, UC_X86_REG_XMM3

from delay_live import main
from run_into_box_live import RunIntoBoxCheck
from shape_live import MEN, NOBODY, call

LOOK, PASS, ALL, CONSTANTS = 0x140591B70, 0x140594470, 0x140664EE0, 0x141E5D4C0
WORTH, START = 0x14059A1F0, 0x14059B630
# What the original is asked with. c: the context, v: what it measured of the place, m: the man, t: the place, l: the limits, f: the flags, a digit: that one of the flags, o: `open`, G: `goes`, + - =: 1, 0, 2,
# K: the file of constants, w: the way there, r: metres, T: the team, N and C: the kinds of run 30 and 31.
FIRST = ('has_zone 6612B0 cm', 'went_deep 676210 cm', 'past_marker 5A8DF0 cm', 'level_with_marker 5A9050 cm', 'runs_home 593BD0 cm', 'wide_forward - cm', 'near_back_man 5AA300 cm', 'steps_out 5C1620 cm',
         'outermost_forward A63680 cm', 'beside_toucher 5A0D20 cm', 'ball_from_outside 5A9950 cm', 'near_holder 5A0EC0 ct', 'near_mates_place 5A2590 cmt', 'crosses_mate 5A2190 cmw', 'has_rival 676410 cmtr',
         'shuts_wing:wide 68AC40 cmt+', 'shuts_wing 68AC40 cmt-', 'meets_ball 674F00 cmt', 'line_is_free 6680E0 cmt-', 'line_is_free:going 6680E0 cmt+', 'worth_calling 66BDE0 cmtvlf', 'safe_dribble:1 675DE0 cmtvf+',
         'safe_dribble:2 675DE0 cmtvf=', 'crosses_holder 5A1310 cmtz',
         'free_to_run 593430 cTmN', 'free_to_run:counter 593430 cTmC', 'may_change 592CF0 cmN', 'may_change:counter 592CF0 cmC')
RULES = ('wing_order 66F080 cvmt', 'wide_order 6697B0 cvmt', 'keeps_lane 596470 cmt', 'settled_width 66CC20 cvmt', 'edge_is_enough 661550 cvm', 'keeps_near_ball 66AF40 cvmt', 'play_six 667480 cvmt', 'play_two 667310 cvmt',
         'needed_before_goal 66F450 cvmt', 'stays_wide 663440 cvmt4', 'sent_inside 663970 cvmt', 'target_in_middle 66C920 cvmt', 'target_turns_out 66CA20 cvmt', 'striker_slows 66E130 cvmtf', 'wish_near 6665D0 cvmtf',
         'reach_by_wish 662D60 cvmt1K4G', 'reach_by_line 662A10 cvmt1o4G', 'leaves_crowd 66C7F0 cvmt', 'wing_wishes 66D720 cmtvf', 'far_wishes 66D980 cmtvf',
         'keeps_from_runs 66F200 cmt', 'keeps_from_ends 6683A0 cmt', 'one_on_wing 6693E0 cmt', 'keeps_from_puller 667B90 cmt', 'wing_is_taken 593E30 cvmt', 'ends_apart 663E70 cmt', 'sees_mates_first 66FD10 cvmtf',
         'nobody_nearer 663C50 cvmt', 'first_on_side 66E900 cmt0', 'ways_part 666F20 cvmt', 'outer_mate_first 66E5F0 cvmt', 'wing_mate_first 66ED80 cvmt', 'middle_is_free 66B070 cvmtf',
         'from_deep 6705D0 cmtv', 'quick_call 6749C0 cmt', 'open_for_short 5A4F40 cmt', 'far_and_free 675A10 cmtv', 'ball_gets_by 66D100 cvmt', 'across_soon 668620 cvmt0', 'across_is_short 660220 cvmt0o',
         'across_is_held 65FF20 cvmt', 'corner_is_free 596010 cvmt', 'dribbler_near 66A5A0 cvmt0o', 'ball_is_loose 66A200 cvmt', 'before_holder 66DAD0 cmt2o', 'deep_dribble 676010 cmtvf', 'beside_line 66D250 cvmtf',
         'gap_at_ball 664320 cmtvf', 'clears_ball 664CA0 cmtvf', 'way_of_pass 676530 cmt', 'comes_first 66F6E0 cvmt', 'comes_to_ball 670230 cvmtf', 'away_from_ball 667CB0 cvmt', 'faces_pass 66A880 cvmt',
         'pass_by_foot 669940 cvmt14', 'in_time 66CD50 cvmt', 'beats_others 66B210 cvmt', 'asked_way 66A130 cvmt', 'room_at_side 66B6E0 cvmt', 'pass_is_free 66B590 cvmtf',
         'turns_gently 66CE40 cvmt', 'keeps_run 660EA0 cvmt', 'bends_at_line 6711D0 cvmt', 'strips_are_free 670E20 cvmt', 'near_goal_line 663750 cmt', 'before_goal 664200 cmt', 'winger_goes_in 66B980 cvmt',
         'faster_than_marker 661BE0 cvmtf', 'keeps_bend 6622D0 cvmt', 'same_bend 666B20 cvmt', 'goes_wide 671440 cvmt0', 'deep_wing 670CB0 cvmt', 'deep_side 670A10 cvmt', 'deep_angle 670B80 cvmt', 'past_ball_way 668D00 cvmt0',
         'crosses_ball 66E470 cvmt', 'turns_little 6679E0 cvmt', 'marker_allows 6676C0 cvmt', 'across_goal 669080 cvmt', 'new_way 6615E0 cvmt', 'same_side_again 6627C0 cvmt', 'nobody_better 666710 cmtvf')
ASKED = [x.split() for x in (*FIRST, *RULES)]
NAMES = ['shut', 'contested', *(x[0] for x in ASKED), 'ALL']
TRY, FLAGS = '<i3fiffiff', 12


class SpaceRulesCheck(RunIntoBoxCheck):
    WORK, ANSWER = 'space_rules', ()
    PLACES = 2

    def defence(self, context: int, side: int, touch: int) -> None:
        if not self.filler: return
        super().defence(context, side, touch)
        m, r, s, g = self.m, self.r, self.s, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        own, kept, now, first = s.team[side], m.pointer(context + 24), g(s.info + 4504, 'i'), MEN * side
        rare = lambda: r.getrandbits(11) & r.getrandbits(11) & r.getrandbits(11)
        for k in range(1, 9):
            for n in range(5): put(own + 47352 + 40 * k + 8 * n, '2i', rare() & r.getrandbits(11) if r.random() < 0.4 else 0, r.choice((NOBODY, NOBODY, NOBODY, first + r.randrange(MEN))))
        put(own + 47320, 'i', r.choice((NOBODY, first + r.randrange(MEN))))
        for n in range(MEN):
            put(own + 35882 + n, 'B', r.random() < 0.3), put(own + 35656 + 4 * n, 'i', r.choice((0, 30, 100, 200, 300))), put(own + 35871 + n, 'B', r.random() < 0.3)
            if r.random() < 0.5:                                                 # he runs, for longer or shorter
                task, since = r.choice((29, 30, 30, 30, 31, 47, 39)), now - r.choice((0, 3, 20, 60, 110, 170, 300))
                put(own + 41632 + 4 * n, 'i', task), put(own + 41676 + 52 * n, '13i', *(v for k in range(4) for v in (task, since, now)), r.randrange(4))
            marker = MEN * (1 - side) + n
            if r.random() < 0.4:                                                 # somebody close looks after him
                x, _, z = g(s.data[first + n] + 1372, '3f')
                put(s.data[marker] + 1372, '3f', x + r.gauss(0, 2.5), 0, z + r.gauss(0, 2.5)), put(s.team[1 - side] + 1368 + 4 * n, 'i', first + n)
        put(own + 36072, 'H', r.choice((0, 0, 13, 5, 17)))
        put(s.ask(0x140A7B2C0, kept + 152440, 1 - side, 0), '33B', *(r.choice((0, 0, 10, 30, 60, 90)) for _ in range(33)))
        put(kept + 150840, 'B', r.random() < 0.4), put(kept + 150844, '2fi', *sorted((r.uniform(-15, 15), r.uniform(-15, 15)), reverse=True), r.getrandbits(11))

    def space(self, context: int, side: int) -> bytes:
        """SpaceSight, without RunIntoBoxSight."""
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        own, kept, first = s.team[side], m.pointer(context + 24), MEN * side
        small = lambda v: v if 0 <= v < 22 else NOBODY
        given = [struct.pack('<9I', 0, *(sum((ask(which, own, k, n + plus) & 0xFF != 0) << n for n in range(MEN)) for k in range(1, 9))) for which, plus in ((0x140A41B30, 0), (0x140A41B80, first))]
        given.append(struct.pack('<3i3f', g(own + 47336, 'B'), small(g(own + 47316, 'i')), small(g(own + 47320, 'i')), *g(own + 47324, '3f')))
        given.append(struct.pack('<11i', *g(own + 35882, '11B')) + struct.pack('<11i', *g(own + 35656, '11i')) + struct.pack('<11i', *g(own + 35871, '11B')))
        given.append(struct.pack('<22i', *(g(x + 8, 'I') >> 27 & 1 for x in s.action)) + struct.pack('<11i', *(g(s.action[first + n] + 8, 'Q') >> 37 & 1 for n in range(MEN))))
        given.append(struct.pack('<3i', g(own + 47266, 'B'), g(own + 47267, 'B'), g(s.team[0] + 597, 'B')))
        signed = lambda v: (v & 0xFFFFFFFF) - ((v >> 31 & 1) << 32)
        entry = lambda p: ask(0x141B59E20, ask(0x140A3AF90, s.roster[p // MEN], p))
        given.append(struct.pack('<11i', *(signed(ask(0x1408C75C0, entry(first + n) + 220, 0)) for n in range(MEN))))
        by = s.whom(0x1405969B0, context, side)
        given.append(struct.pack('<2i', *(g(entry(by) + 36, 'B'), g(entry(by) + 72, 'I') >> 13 & 1) if by < 22 else (0, 0)))
        given.append(struct.pack('<33i', *g(ask(0x140A7B2C0, kept + 152440, 1 - side, 0), '33B')))
        constants = ask(CONSTANTS, 0, 195)
        given.append(struct.pack('<ifi2fI', g(constants + 232, 'B'), g(constants + 116, 'f'), g(kept + 150840, 'B'), *g(kept + 150844, '2f'), g(kept + 150852, 'I')))
        given.append(struct.pack('<2i', *(small(g(kept + 150816 + 12 * n, 'i')) for n in range(2))) + m.read(own + 47796, 4 * 33 * MEN))
        worth = dict(struct.iter_unpack('<if', m.read(own + 49248, 176)))
        given.append(struct.pack('<11f', *(worth.get(first + n, 0.0) for n in range(MEN))) + struct.pack('<11i', *(g(s.team[1 - side] + 34768 + 8 * n, 'i') == 0 for n in range(MEN))))
        for far, least, most, reach, width in ((100, 108, 180, 156, 84), (104, 112, 184, 168, 88)): given.append(struct.pack('<2fi2f', *(g(constants + at, 'i' if at == most else 'f') for at in (far, least, most, reach, width))))
        given.append(m.read(constants + 28, 8) + struct.pack('<i', g(constants + 215, 'B')) + struct.pack('<45I', *(g(own + 47352 + 40 * k + 8 * n, 'I') for k in range(9) for n in range(5))))
        given.append(struct.pack('<3i', g(own + 47144, 'B'), *(small(v) for v in g(own + 47148, '2i'))))
        return b''.join(given)

    def place(self, side: int, p: int) -> tuple:
        """Where somebody could run to: mostly to the line of the others, as the original's search does."""
        r, g, s = self.r, self.s.get, self.s
        up, (x, _, z), (line, half) = g(s.team[side] + 596, 'b'), g(s.data[p] + 1372, '3f'), g(s.pitch, '2f')
        theirs = g(self.m.pointer(self.context + 24) + 56 + 20 * (1 - side) + 8, 'f') + 0.2 * up
        ahead = theirs if r.random() < 0.5 and up * (theirs - x) > 0 else x + up * r.choice((r.uniform(1, 12), r.uniform(4, 35), -1))
        aside = z + r.choice((r.gauss(0, 2), r.gauss(0, 8), r.gauss(0, 20)))
        if r.random() < 0.3: aside = half - 2 - 2 * r.randrange(33)
        return max(-line, min(line, ahead)), 0.0, max(-half, min(half, aside))

    def original(self, p: int, side: int, place: tuple, more: tuple, flags: tuple) -> list[int]:
        m, s, g, context, at = self.m, self.s, self.s.get, self.context, self.man
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        worth, least, far, most, reach, width = more
        v, t, limits, given, shut = at, at + 128, at + 160, at + 256, at + 320
        m.write(at, bytes(512)), put(t, '3f', *place), put(limits + 4, 'f', far), put(limits + 12, 'f', least), put(limits + 24, 'i', most), put(limits + 28, '2f', reach, width), m.write(given, bytes(flags[:10])), put(shut, '2B', 1, 1)
        constants = s.ask(CONSTANTS, 0, 195)
        self.asking = True
        s.ask(LOOK, v, context, p, t, worth), s.ask(PASS, context, limits, p, t, shut, shut + 1)
        found = [*g(shut, '2B')]
        measured, worths = m.read(v + 4, 24), b''
        for which in (WORTH, START):
            s.ask(which, context, p, t)
            worths += struct.pack('<f', s.xmm0)
        values = {'c': context, 'v': v, 'm': p, 't': t, 'l': limits, 'f': given, 'o': flags[10], 'G': flags[11], 'K': constants, '+': 1, '-': 0, '=': 2, 's': side, 'T': s.team[side], 'N': 30, 'C': 31, **{str(n): flags[n] for n in range(10)}}
        pace = g(s.stats[p] + 4, 'i')
        for name, function, asks in ASKED:
            if function == '-':                                                  # only as a part of the whole
                found.append(None)
                continue
            for letter, register, value in (('w', UC_X86_REG_XMM2, struct.unpack('<f', measured[:4])[0]), ('r', UC_X86_REG_XMM3, 5.0), ('z', UC_X86_REG_XMM3, 0.0)):
                if letter in asks: m.mu.reg_write(register, struct.unpack('<I', struct.pack('<f', value))[0])
            found.append(s.ask(0x140000000 + int(function, 16), *(values.get(x, 0) for x in asks)) & 0xFF != 0)
            if m.read(v + 4, 24) != measured: sys.exit(f'{name} changes what was measured')
        found.append(s.ask(ALL, context, 0, limits, p, t, given, worth) & 0xFF != 0)
        self.asking = False
        return measured + worths, found

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, self.context = g(asked + 16, 'i'), m.pointer(asked)
        context = self.context
        if not self.runner or not self.filler: return
        kept = [(at_, m.read(team + at_, size)) for at_, size in ((46920, 44), (46860, 1), (41632, 44))]      # as in run_past_live.py
        for at_, data in kept: m.write(team + at_, m.read(s.team[side] + at_, len(data)))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        for at_, data in kept: m.write(team + at_, data)
        beside = self.beside(context, side, s.ask(0x140A3E190, m.pointer(context + 224), 0)) + self.space(context, side)
        tries, want, about = [], [], []
        for n in range(MEN):
            p = MEN * side + n
            if not g(s.info + 5960 + p, 'B') or g(s.team[side] + 19456 + 4 * n, 'i') == 0: continue
            for _ in range(self.PLACES):
                place = struct.unpack('<3f', struct.pack('<3f', *self.place(side, p)))
                more = r.choice((0, 30, 51, 90)), r.choice((0.0, 0.5, 2.0)), r.choice((15.0, 25.0, 35.0)), r.choice((0, 1, 2, 5)), r.choice((20.0, 30.0, 45.0)), r.choice((10.0, 20.0, 40.0))
                flags = tuple(int(r.random() < often) for often in (0.3, 0.5, 0.5, 0.4, 0.2, 0.2, 0.2, 0.2, 0.4, 0.4, 0.5, 0.5))
                tries.append(struct.pack(TRY, n, *place, *more) + struct.pack('<12i', *flags)), want.append(self.original(p, side, place, more, flags)), about.append((side, n, 'to', *(round(v, 1) for v in place), 'flags', *flags))
        size = 32 + 4 * len(NAMES)
        out = call(self.port, b'space_rules', [*given, beside + b''.join(tries), bytes(size * len(tries))])[13]
        whole = b''
        for k, (measured, found) in enumerate(want):
            part = out[size * k:size * (k + 1)]
            self.compare(f'{name} measured', about[k], measured, part[:32], '8f')
            ours = struct.unpack(f'<{len(NAMES)}i', part[32:])
            found = [b if a is None else int(a) for a, b in zip(found, ours)]
            for what, a, b in zip(NAMES, found, ours):
                self.compare(f'{name} {what}', about[k], struct.pack('<i', a), struct.pack('<i', b), 'i')
                self.seen[f'  {name} {what} says {a}'] += 1
            whole += measured + struct.pack(f'<{len(NAMES)}i', *found)
        if whole == out: self.calls[self.WORK].append([(b, b) for b in (*given, beside + b''.join(tries))] + [(bytes(len(out)), out)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=SpaceRulesCheck))
