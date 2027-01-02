#!/usr/bin/env python3
"""What the computer's goalkeeper does with the ball in his hands (keeper_hands.h) against the original in a recorded match: each time he is asked, the port is, too.

usage: hands_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [store=<file> [stored=<n>]]
The recorded match has a user; his pad is taken away. made_up=n: each time also n times with the situation changed at random: who stands where, who wants the ball,
what the team plans. store=file: the first calls with equal answers, for match_port_test. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import ctypes
import math
import struct
import sys

from command_check import write_calls
from holder_live import HolderCheck, nobody_at_a_pad
from save_check import SECTION
from shape_live import MEN, NOBODY, Play, call
from walk_live import Walks

GIVES, PLANS, SINCE, TOUCH, IS_OUTFIELD = 0x142111DB0, 0x1409E8840, 0x140A3E840, 0x140A3E190, 0x140509890   # what a team has a man do; the plays it has for one; frames since the last touch, and that touch
WAY_END = 0x140A76240
IN_HANDS, HANDLED = 0x20, 8


class HandsCheck(HolderCheck):
    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int) -> None:
        super().__init__(play, port, prints, made_up, seed)
        play.stops.clear()                                                       # but not at the decisions of the man with the ball
        play.stop_at(GIVES, self.gives)

    def begin(self) -> None:
        self.s = Walks(self.m)
        constants = open(SECTION, 'rb').read()
        self.sections = constants[77664:77792], constants[77792:77824]           # gk.o, goalKick.o
        self.calls: list = []

    def counted(self, context: int) -> int:
        """Where the log counts the frames since the last touch (0x140A3E840 reads it)."""
        log = self.m.pointer(context + 224)
        return log + 0x1908 + 0x320 * self.s.get(log + 0x320C, 'i') + 20

    def gives(self) -> None:
        m, play = self.m, self.play
        if self.s is None: play.at_rest(self.begin)
        s, at, asked, request = self.s, m.reg('rcx'), m.reg('rdx'), m.reg('r8')
        me, context = s.get(asked + 4, 'i'), m.pointer(asked + 56)
        side = int(me >= MEN)
        if me % MEN: return
        play.at_rest(lambda: self.one('in his hands', at, asked, request, context, me, side))
        if not self.made_up: return
        kept, plans = m.pointer(context + 24), play.at_rest(lambda: s.ask(PLANS, s.team[side], me))
        regions = self.regions(context, me, side) + [(kept + 141524, 8000), (plans, 120), (s.team[side] + 46826, 1), (s.team[side] + 47266, 1), (at + 8, 12), (request + 5016, 16)] + [(x, 8) for x in s.stats]
        regions += [(x, 80) for x in s.action] + [(self.counted(context), 4)]
        for _ in range(self.made_up):
            saved = [(a, m.read(a, size)) for a, size in regions]
            def other() -> None:
                self.side = side
                self.change(context, me, side), self.can(context, side), self.holds(context, me, side, at, request, plans)
                self.one('made up', at, asked, request, context, me, side)
            play.at_rest(other)
            for a, old in saved: m.write(a, old)

    def holds(self, context: int, me: int, side: int, at: int, request: int, plans: int) -> None:
        """He has caught the ball some time ago, and his men are more or less free."""
        m, s, r, kept = self.m, self.s, self.r, self.m.pointer(context + 24)
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        up, now, rate = s.get(s.team[side] + 596, 'b'), s.get(s.info + 4504, 'i'), 54
        touch, line = m.pointer(context + 224) + 0x180698, s.get(s.pitch, 'f')
        named = s.ask(0x140A62FE0, context, me) & 0xFFFFFFFFFFFFFFFF
        mine = -up * (line - r.uniform(1, 15)), 0, r.uniform(-16, 16)
        put(s.data[me] + 1372, '3f', *mine), put(s.data[me] + 1364, 'f', ((90 if up == 1 else 270) + r.choice((r.uniform(-14, 14), r.uniform(-180, 180) * (r.random() < 0.3)))) % 360)
        for n in range(1, MEN):
            p = MEN * side + n
            far, way = r.uniform(4, 52), math.radians(r.uniform(-95, 95))
            put(s.data[p] + 1372, '3f', mine[0] + up * far * math.cos(way), 0, mine[2] + far * math.sin(way)), put(s.info + 5960 + p, 'B', r.random() < 0.95)
            put(s.stats[p] + 4, 'B', r.random() < 0.02)
            if r.random() < 0.5: put(s.data[p] + 8, '3f', mine[0] + up * far * math.cos(way) + r.uniform(-14, 14), 0, mine[2] + far * math.sin(way) + r.uniform(-14, 14))
            m.write(s.stats[p] + 4784, m.read(s.ask(WAY_END, s.data[p]), 12))
        least = r.choice((2, 2, 21))
        for p in range(MEN * (1 - side), MEN * (1 - side) + MEN): put(s.data[p] + 1372, '3f', mine[0] + up * r.uniform(least, least + r.choice((10, 40, 80))), 0, r.uniform(-32, 32))
        put(s.stats[me] + 4, 'B', 0), put(kept + 155676, 'i', me)
        put(s.action[me] + 8, 'B', IN_HANDS), put(s.action[me] + 1, 'B', r.choice((2, 3, 3, 3, 3, 3, 3, 56, 65, 66, 68))), put(s.action[me] + 64, 'B', r.choice((1, 1, 2, 3))), put(s.data[me] + 1456, 'i', s.get(s.action[me] + 64, 'B'))
        caught = r.choice((r.randint(0, 60), r.randint(50, 250), r.randint(200, 330)))
        put(touch, 'i', HANDLED), put(touch + 4, 'Q', named), put(touch + 16, 'i', now - caught), put(self.counted(context), 'i', caught + 1)
        put(s.info + 4456, '2i', 1, 1 if r.random() < 0.9 else 2), put(s.info + 5492, 'i', 0)
        put(s.team[side] + 46826, 'B', r.random() < 0.25), put(s.team[side] + 47266, 'B', r.random() < 0.15), put(s.team[side] + 41632, 'i', 0)
        skills = s.get(s.live[me] + 64, 'Q') & ~(1 << 18 | 1 << 20) | (r.random() < 0.4) << 18 | (r.random() < 0.4) << 20
        put(s.live[me] + 64, 'Q', skills)
        planned = r.choice((0, 0, 0, 1, 2))
        for n in range(planned): put(plans + 4 * n, 'i', r.choice((NOBODY, *range(MEN * side + 1, MEN * side + MEN)))), put(plans + 0x28 + 4 * n, 'i', r.choice((0, 1, 1, 2)))
        put(plans + 0x5B, 'B', planned)
        put(at + 16, 'i', r.choice((0, 0, 0, 0, 0, 0, 64, 65, 66))), put(request + 5017, '2B', r.randint(0, 1), r.randint(0, 1)), put(request + 5028, 'i', r.choice((NOBODY, MEN * side + 4)))
        # How far everybody is from everybody, and the ways from him.
        places = [s.get(s.data[p] + 1372, '3f') for p in range(2 * MEN)]
        for p in range(2 * MEN):
            for team in range(2):
                order = sorted((((places[p][0] - places[q][0]) ** 2 + (places[p][2] - places[q][2]) ** 2, q) for q in range(MEN * team, MEN * team + MEN) if q != p))
                rows = [(q, far) for far, q in order] + [(NOBODY, 1e6)] * (MEN - len(order))
                m.write(kept + 142924 + 200 * p + 88 * team, b''.join(struct.pack('<if', *row) for row in rows))
                for n, (q, _) in enumerate(rows):
                    if q != NOBODY: put(kept + 142924 + 200 * p + 0xB2 + q, 'B', n)
            put(kept + 147324 + 88 * me + 4 * p, 'f', math.degrees(math.atan2(places[p][0] - mine[0], places[p][2] - mine[2])) % 360)

    def one(self, name: str, at: int, asked: int, request: int, context: int, me: int, side: int) -> None:
        m, s, g = self.m, self.s, self.s.get
        team, messages, first = s.team[side], m.pointer(context + 224), MEN * side
        touch = s.ask(TOUCH, messages, 0)
        if s.whom(0x140A627E0, context, 0) != me or not g(s.action[me] + 8, 'B') & IN_HANDS:
            self.seen[name + ': not now'] += 1
            return
        if g(team + 19456, 'i') != 0 or s.ask(IS_OUTFIELD, context, side) & 0xFF or g(team + 41632, 'i') == 124: self.seen[name + ': something else'] += 1; return
        if g(touch, 'i') != HANDLED or s.whom(0x140A62EA0, context, g(touch + 4, 'Q')) != me: self.seen[name + ': not caught by himself'] += 1; return
        if g(s.info + 4504, 'i') - g(touch + 16, 'i') + 1 != s.ask(SINCE, messages, 0) & 0xFFFFFFFF: self.seen[name + ': ANOTHER TIME'] += 1
        given, plans = self.given(context, side), s.ask(PLANS, team, me)
        before = struct.pack('<4i', g(at + 16, 'i'), g(request + 5028, 'i'), *g(request + 5017, '2B'))
        skills, count = g(s.live[me] + 64, 'Q'), g(plans + 0x5B, 'B')
        question = struct.pack('<5i', me, s.ask(SINCE, messages, 0) & 0xFFFFFFFF, skills >> 20 & 1, skills >> 18 & 1, g(team + 46826, 'B') != 0)
        question += struct.pack('<11i', *(g(s.live[first + n] + 49, 'B') for n in range(MEN))) + struct.pack('<11i', *(g(s.stats[first + n] + 4, 'B') != 0 for n in range(MEN))) + before
        question += struct.pack('<i', count) + b''.join(struct.pack('<2i', g(plans + 0x28 + 4 * n, 'i'), g(plans + 4 * n, 'i')) for n in range(count))
        kept = m.read(at + 8, 12), m.read(request + 5016, 16)
        s.ask(GIVES, at, asked, request)
        want = struct.pack('<5i', g(at + 8, 'i'), g(at + 16, 'i'), g(request + 5028, 'i'), *g(request + 5017, '2B'))
        m.write(at + 8, kept[0]), m.write(request + 5016, kept[1])
        blocks = [*given, question, bytes(20), *self.sections]
        out = call(self.port, b'hands', blocks)[7]
        if out == want: self.calls.append([(b, want if n == 7 else b) for n, b in enumerate(blocks)])
        work, then, to, low, high = struct.unpack('<5i', want)
        self.seen[f'  {name}: work {work}, then {then}{" to somebody" if then and to != NOBODY else ""}{" low" if then and low else ""}{" high" if then and high else ""}'] += 1
        self.compare(name, me, want, out)


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    nobody_at_a_pad(play)
    check = HandsCheck(play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1)))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key if isinstance(key, str) else ': '.join(key), count)
    if 'store' in options: write_calls(options['store'], {'hands': check.calls[:int(options.get('stored', 60))]})
    return any('ANOTHER' in str(k) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
