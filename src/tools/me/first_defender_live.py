#!/usr/bin/env python3
"""How the man who goes at the one with the ball does it (first_defender.h) against the original in a recorded match: each time a team thinks, all of its men are asked.

usage: first_defender_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import ctypes
import math
import struct
import sys

from command_check import write_calls
from holder_live import nobody_at_a_pad
from mark_place_live import PLACES, PlaceCheck
from marking_live import MARKS, SIZE, TEAM
from shape_live import MEN, NOBODY, Play, call

CHOICE, LEAVES, OPEN_WAY, WAITS = 0x1406295A0, 0x14062AF10, 0x140A51D50, 0x14062AEC0


class DefenderCheck(PlaceCheck):
    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int) -> None:
        super().__init__(play, port, prints, made_up, seed)
        play.stops[MARKS], play.stops[PLACES] = self.defenders, lambda: None

    def defender(self, at: int, asked: int, team: int, context: int, side: int) -> bytes:
        """DefenderSight."""
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        kept, info, register, own = m.pointer(context + 24), s.info, m.pointer(s.registry + 384), s.team[side]
        given = [self.memory(at, own)]
        for p in range(22):
            given.append(m.read(s.stats[p] + 5140, 12) + struct.pack('<4i', g(s.stats[p] + 5124, 'B') != 0, g(s.stats[p] + 5176, 'i'), g(s.data[p] + 1720, 'i'), ask(WAITS, register, p) & 0xFF)
                         + m.read(kept + 149572 + 88 * (p // MEN) + 8 * g(kept + 149568 + 178 + p, 'B'), 4))
        given.append(struct.pack('<4i', *(min(v, NOBODY) for v in g(own + 42312, '4I'))))
        touch = ask(0x140A3E190, m.pointer(context + 224), 0)
        given.append(struct.pack('<8if', 0 if g(own + 41628, 'B') else g(own + 41620, 'i'), ask(0x140A55D40, register, side, 1) & 0xFF, g(kept + 150632 + side, 'B') != 0, g(kept + 154060, 'i'), g(touch + 28, 'i'),
                                 g(info + 4456, 'i'), ask(0x140A74DB0, info) & 0xFFFFFFFF, g(own + 46870, 'B') != 0, g(s.ball + 4, 'f')) + m.read(ask(0x140A6CF70, s.ball, 5), 12) + m.read(kept + 149560, 4))
        return b''.join(given)

    def defenders(self) -> None:
        m = self.m
        if self.s is None: self.play.at_rest(self.begin)
        s = self.s
        at, asked, team = m.reg('rcx'), m.reg('rdx'), m.reg('r8')
        if s.get(s.info + 4460, 'i') != 1: return
        self.play.at_rest(lambda: self.each('real', at, asked, team))
        context, side = m.pointer(asked), s.get(asked + 16, 'i')
        touch = self.play.at_rest(lambda: s.ask(0x140A3E190, m.pointer(context + 224), 0))
        regions = [(s.team[0], TEAM), (s.team[1], TEAM), (team, TEAM), (at, SIZE), (m.pointer(context + 24), 160000), (s.ball, 10640), (s.info, 6400), (touch, 96), (m.pointer(s.registry + 384), 4424), *((d, 1800) for d in s.data),
                   *((x, 320) for x in s.action), *((x, 5300) for x in s.stats), *((x, 80) for x in s.live), *((x, 1600) for x in s.data)]
        for _ in range(self.made_up):
            saved = [(where, m.read(where, size)) for where, size in regions]
            def other() -> None:
                self.change(at, team, context, side, touch)
                self.more(at, team, context, side)
                self.defence(context, side, touch), self.rank(m.pointer(context + 24))
                self.each('made up', at, asked, team)
                self.invented = None
            self.play.at_rest(other)
            for where, old in saved: m.write(where, old)

    def defence(self, context: int, side: int, touch: int) -> None:
        """What only this choice asks for."""
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        team, other, kept, info = s.team[side], s.team[1 - side], m.pointer(context + 24), s.info
        ball = g(kept + 149548, '3f')
        for p in range(22):
            put(s.stats[p] + 5140, '3f', ball[0] + r.gauss(0, 4), 0, ball[2] + r.gauss(0, 4)), put(s.stats[p] + 5124, 'B', r.random() < 0.2), put(s.stats[p] + 5176, 'i', r.randint(0, 90)), put(s.data[p] + 1720, 'i', r.choice((0, 10, 27, 28, 60)))
            if r.random() < 0.3: put(s.data[p] + 1364, 'f', math.degrees(math.atan2(ball[0] - g(s.data[p] + 1372, 'f'), ball[2] - g(s.data[p] + 1380, 'f'))) % 360)
            if r.random() < 0.5: put(s.action[p] + 1, 'B', r.choice((2, 3)))
            put(s.data[p] + 1488, 'i', r.choice((1, 1, 1, 1, 50, 51, 51, 52, 52, 54, 54, 61, 5, 17)))
        if r.random() < 0.9: put(team + 120, 'I', NOBODY)
        for where, often in ((46870, .05), (46860, .05), (42300, .15), (47266, .08), (320, .04)): put(team + where, 'B', r.random() < often)
        put(team + 47312, 'i', r.choice((NOBODY,) * 9 + (g(other + 120, 'i'),))), put(team + 41624, 'i', r.choice((0, 1, 2, 2, 3)))
        put(team + 42312, '4I', *(r.choice((NOBODY, NOBODY, NOBODY, r.randrange(MEN) + MEN * side)) for _ in range(4))), put(team + 41620, 'i', r.choice((0, 100, 200, 300, 450, 500, 500, 600)))
        for phase in range(3): put(team + 36360 + 0x19 + 7 * phase, 'B', r.choice((0, 0, 0, 1, 1, 2)))
        for n in range(4): put(kept + 154872 + 16 * side + 4 * n, 'i', r.choice((0, 0, 0, 0, 3, 11, 13, 14, 15)))
        for n in range(MEN): put(team + 632 + 64 * n, 'i', r.choice((0,) * 8 + (50, 50, 51, 52)))
        listed = [g(kept + 149260 + 88 * side + 8 * n, 'if') for n in range(MEN)]      # who is off the pitch is not in the list
        listed = [x for x in listed if x[0] < 22 and g(info + 5960 + x[0], 'B')]
        for n in range(MEN): put(kept + 149260 + 88 * side + 8 * n, 'if', *(listed[n] if n < len(listed) else (NOBODY, 1e6)))
        put(kept + 150632 + side, 'B', r.random() < 0.5), put(kept + 154060, 'i', r.choice((0, 0, 0, 108, 109, 200))), put(info + 4456, 'i', r.choice((1, 1, 3))), put(kept + 149560, 'i', r.choice((NOBODY, NOBODY, r.randrange(22)))), put(s.ball + 4, 'f', r.choice((0.1, 0.1, 0.1, 2.9, 3.1)))
        put(touch, 'i', r.choice((1, 2, 3, 6, 6, 6, 7, 9, 12, 14))), put(touch + 28, 'i', r.choice((0, 0, 0, 0, 1, 3)))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g = self.m, self.s, self.s.get
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side)]
        me = self.room + 128
        for n in range(MEN):
            m.write(me, bytes(4) + struct.pack('<I', MEN * side + n) + bytes(48) + struct.pack('<Q', context))
            for what, about in (('choice', lambda: s.ask(CHOICE, me) & 0xFFFFFFFF), ('leaves', lambda: s.ask(LEAVES, context, me + 4) & 0xFF), ('open way', lambda: s.ask(OPEN_WAY, context, 1 - side) & 0xFF)):
                if what == 'open way' and n: continue
                want = struct.pack('<i', about())
                blocks = [what.encode(), *given, struct.pack('<i', n), bytes(4)]
                out = call(self.port, b'first_defender', blocks)[11]
                if out == want: self.calls['first_defender'].append([(b, want if k == 11 else b) for k, b in enumerate(blocks)])
                self.compare(f'{name} {what}', (side, n), want, out, 'i')
                self.seen[f'  {name} {what}: {struct.unpack("<i", want)[0]}'] += 1


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    if 'pad' not in options: nobody_at_a_pad(play)
    check = DefenderCheck(play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1)))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key, count)
    if 'store' in options: write_calls(options['store'], {'first_defender': check.calls['first_defender'][::max(1, len(check.calls['first_defender']) // int(options.get('stored', 60)))][:int(options.get('stored', 60))]})
    return any('ANOTHER' in str(k) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
