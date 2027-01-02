#!/usr/bin/env python3
"""Who looks after whom (marking.h) against the original in a recorded match: each time a team settles it, the port does, too.

usage: marking_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [questions=<n>] [pad=1] [store=<file> [stored=<n>]]
The recorded match has a user; his pad is taken away, unless pad=1. questions=n: in the middle of it also n times each of the single questions, about men and opponents at random.
made_up=n: each time also n times with the situation changed at random, and then the single questions, too. store=file: the first calls with equal answers, for match_port_test. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import collections
import ctypes
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP, UC_X86_REG_XMM3

import port_check
from command_check import write_calls
from holder_live import nobody_at_a_pad
from shape_live import MEN, NOBODY, SHAPE, Play, call
from walk_live import Walks

MARKS, FINDS = 0x140534A20, 0x140532F70                                          # all of it; and its last step, when everything else has been settled
KNOWS, CORNER, OFFSIDE, LEFT_OUT, PLAN_MARK, STYLE, KICK_OFF = 0x140A61F40, 0x14062C400, 0x14052D350, 0x14052A190, 0x1408C50A0, 0x1405C0F00, 0x140A74EC0
SIZE, TEAM = 8104, 49456
# The single questions: whom they are about (m a man, o an opponent, n nobody or a man, x another man), and the original's function with its arguments
QUESTIONS = {
    'danger': ('o', 0x140529490), 'limit': ('', 0x14062ACF0), 'open_angle': ('mo', 0x140526430), 'left_out': ('o', 0x140528070), 'is_free': ('o', 0x14052BDA0), 'left_offside': ('o', OFFSIDE),
    'alone': ('no', 0x140622490), 'crosses': ('mox', 0x14052A080), 'in_way': ('mox', 0x1405276C0), 'allowed': ('mo', 0x140527E10), 'may_follow': ('mob', 0x140528380), 'helper': ('mobb', 0x140527140),
    'covers_box': ('mo', 0x14052C2A0), 'outruns': ('moo', 0x14052E310), 'nearer': ('moo', 0x14052DD90), 'better': ('mxo', 0x14052A820), 'hands_over': ('moo', 0x14052EAB0), 'takes_over': ('moon', 0x140526890),
    'outranks': ('mtt', 0x140A40000)}


def flat(a, b) -> float: return (a[0] - b[0]) ** 2 + (a[2] - b[2]) ** 2
def bearing(a, b) -> float: return math.degrees(math.atan2(b[0] - a[0], b[2] - a[2])) % 360


class MarkCheck:
    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int, questions: int) -> None:
        self.play, self.port, self.prints, self.made_up, self.questions, self.m, self.s, self.r = play, port, prints, made_up, questions, play.m, None, random.Random(seed)
        self.seen: collections.Counter = collections.Counter()
        self.calls: dict = collections.defaultdict(list)
        self.invented: dict[str, object] | None = None                         # of a made-up situation: what comes out of records that are not changed
        self.line: int | None = None
        play.stop_at(MARKS, self.marks)
        if questions: play.stop_at(FINDS, self.asked)

    def begin(self) -> None:
        m = self.m
        self.s = Walks(m)
        file = m.pointer(m.pointer(m.pointer(m.pointer(port_check.TUNING)) + 8 * 188) + 8)
        self.section = m.read(file + 8, 320)
        self.room = m.synthetic('a question', 256)
        m.define(self.room, bytes(256), 'a question', 'a question')
        def instead(function: int, value) -> None:
            def answer(e) -> None:
                if self.invented is None or (result := value(self.invented)) is None: return
                sp = m.reg('rsp')
                m.reg('rax', result), m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
            m.on(function, answer)
        second = lambda: m.reg('rdx') & 0xFFFFFFFF
        instead(KNOWS, lambda x: x['knows'][second()])
        instead(CORNER, lambda x: x['after a corner'][second()])
        instead(LEFT_OUT, lambda x: x['left out'][second()])
        instead(PLAN_MARK, lambda x: x['marks of the plan'][second()] if m.reg('rcx') == x['plan'] else None)
        instead(STYLE, lambda x: x['style 10'][second()] if m.reg('r8') & 0xFFFFFFFF == 58 else None)
        instead(KICK_OFF, lambda x: x['since the kick-off'])
        def middle(e) -> None:                                                   # of a made-up situation: everything is settled but the search
            if self.invented is not None: self.middle = m.read(m.reg('rcx'), SIZE), m.reg('r9') & 0xFF
        m.on(FINDS, middle)
        m.on(OFFSIDE, lambda e: self.line is not None and m.mu.reg_write(UC_X86_REG_XMM3, self.line))
        m.mu.ctl_flush_tb()

    # What the port gets

    def sight(self, at: int, asked: int, new: int, context: int, side: int, stop: int, begins: bool) -> bytes:
        """MarkSight and MarkMemory. `new`: what the team works at, a copy of what it has published. begins: not in the middle of it, when whom they followed has been cleared there."""
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        team, other, info, kept, first, second = s.team[side], s.team[1 - side], s.info, m.pointer(context + 24), MEN * side, MEN * (1 - side)
        byte = lambda *a: ask(*a) & 0xFF
        register, touch, now, restart, up = m.pointer(s.registry + 384), ask(0x140A3E190, m.pointer(context + 224), 0), g(info + 4504, 'i'), g(info + 5460, 'i'), g(team + 596, 'b')
        given = [struct.pack('<3i', now, g(new + 597, 'B') != 0, restart)]
        for name, where, size in (('kinds', 46920, 44), ('press', 47244, 22), ('bits', 47292, 4), ('freely', 46860, 1), ('tasks', 41632, 44), ('follows', 1368, 44)):
            if (name != 'follows' or begins) and m.read(team + where, size) != m.read(new + where, size): self.seen[f'published otherwise: {name}'] += 1
        for p in range(2 * MEN):
            a, flags = s.action[p], g(s.action[p] + 8, 'I')
            given.append(struct.pack('<6if2i', *g(a + 26, '2H'), g(a + 34, 'h'), flags >> 9 & 1, flags >> 22 & 1, flags >> 30 & 1, g(a + 292, 'f'), g(s.stats[p] + 32, 'i'), min(g(s.stats[p] + 28, 'I'), NOBODY)))
        for n in range(MEN):
            p = first + n
            tied = restart == 2 and g(team + 19216, 'i') == p or restart == 5 and ((up * g(info + 5468, 'f') <= 0 and byte(0x140A41CC0, team + 3144, context, p)) or g(team + 19260, 'i') == p)
            planned = ask(0x1408C50A0, team + 36360, n, 3) & 0xFFFFFFFF
            given.append(struct.pack('<9i', g(new + 41632 + 4 * n, 'i'), byte(0x140A3C9B0, info, p), tied, byte(0x14052A190, asked, p), g(team + 47244 + 2 * n, 'H'), g(team + 47292, 'I') >> n & 1, planned if planned < MEN else NOBODY, self.known(context, p), byte(0x1405C0F00, context, p, 58)))
        for n in range(MEN):
            given.append(struct.pack('<if2i', byte(CORNER, context, second + n), g(other + 620 + 64 * n, 'f'), g(other + 35893 + n, 'B') != 0, byte(0x140A580A0, s.stats[second + n]) in (6, 7)))
        ask(0x140A3E900, m.pointer(context + 224), s.buffer)
        kick_for = s.whom(0x140A62EA0, context, g(s.buffer, 'Q'))
        leader = ask(0x140A3B320, s.roster[side], ask(0x1408C5020, team + 36360) & 0xFFFFFFFF) & 0xFFFFFFFF
        given.append(m.read(team + 3144 + 15796, 132) + struct.pack('<5i', kick_for, g(touch + 4, 'i'), s.whom(0x140A62EA0, context, g(touch + 4, 'Q')), g(touch + 16, 'i'), g(touch + 64, 'i')) + m.read(ask(0x140A6CF70, s.ball, 8), 12))
        given.append(struct.pack('<11i', g(s.ball + 10136, 'I') >> 12 & 1, min(g(team + 1756, 'I'), NOBODY), byte(0x140A55D40, register, side, 3), self.known(context, leader) if leader < 22 and g(info + 5960 + leader, 'B') else -1,
                                 *(min(v, NOBODY) for v in g(info + 5948, '2I')), g(team + 42300, 'B') != 0, g(team + 42308, 'i'), min(g(kept + 72 + 20 * side, 'I'), NOBODY), byte(0x140A533A0, context, 0), g(m.pointer(s.registry + 704) + 22, 'B') == 1 or stop))
        return b''.join(given) + self.kept(at, new if begins else team)

    def known(self, context: int, p: int) -> int:
        return self.s.ask(KNOWS, context, p) & 0xFF

    def kept(self, at: int, team: int) -> bytes:
        """MarkMemory."""
        g = self.s.get
        number = lambda v: v if 0 <= v < 22 else NOBODY
        return (struct.pack('<11i', *(number(v) for v in g(team + 1368, '11i'))) + struct.pack('<i', number(g(at + 6988, 'i'))) + self.m.read(at + 7848, 88) + struct.pack('<11i', *g(at + 7936, '11h')) + struct.pack('<11i', *(number(v) for v in g(at + 7972, '11i'))))

    def orders(self, team: int) -> bytes:
        """TeamOrders."""
        read = self.m.read
        return b''.join(read(team + 41632 + 4 * n, 4) + read(team + 41676 + 52 * n, 52) + read(team + 620 + 64 * n, 28) + struct.pack('<i', read(team + 648 + 64 * n, 1)[0]) + read(team + 652 + 64 * n, 32) for n in range(MEN))

    def given(self, at: int, asked: int, new: int, context: int, side: int, stop: int, begins: bool = True) -> list[bytes]:
        s = self.s
        return [s.sight(context, side, 0, 0.0, 0.0, 0.0, 0.0, 0), s.section, self.m.read(s.team[side] + 3144, SHAPE), s.walk(context, side), s.view(context), s.kept(context), self.sight(at, asked, new, context, side, stop, begins), self.section]

    def settled(self, at: int, first: int, second: int) -> bytes:
        """What has been settled so far, as the port keeps it."""
        g, off = self.s.get, lambda values, base: [v - base if v < 22 else NOBODY for v in values]
        return (struct.pack('<22i', *off(g(at, '11I'), first), *off(g(at + 44, '11I'), second)) + self.m.read(at + 132, 88) + struct.pack('<11i', *g(at + 264, '11B')) + struct.pack('<11i', *(v != 0 for v in g(at + 7476, '11f')))
                + self.m.read(at + 88, 44) + struct.pack('<11i', *off(g(at + 276, '11I'), first)))

    # The original's questions

    def asked(self) -> None:
        m = self.m
        at, asked, team, count = m.reg('rcx'), m.reg('rdx'), m.reg('r8'), m.reg('r9') & 0xFF
        if self.s is None: return
        self.play.at_rest(lambda: self.ask(at, asked, team, count, 'real'))

    def steps(self, where: str, side: int, settled: bytes, line: bytes, count: int, men: int, given: list[bytes]) -> bytes:
        tail = settled + struct.pack('<i', count) + line + struct.pack('<i', men)
        out, want = call(self.port, b'marking', [b'steps', *given, tail, bytes(320)])[10], settled[:308] + tail[-12:]
        for n, name in enumerate(('before', 'old', 'owner', 'owns', 'can', 'fixed', 'list')): self.compare(f'{where} step {name}', side, want[44 * n:44 * n + 44], out[44 * n:44 * n + 44], 'i')
        self.compare(f'{where} step line', side, want[308:], out[308:], 'ifi')
        return tail

    def ask(self, at: int, asked: int, team: int, count: int, where: str) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        first, second, room = MEN * side, MEN * (1 - side), self.room
        given = self.given(at, asked, team, context, side, 0, False)
        settled, old = self.settled(at, first, second), m.read(at, SIZE)
        up, line, men = g(team + 596, 'B'), m.read(at + 7832, 4), g(at + 7828, 'B')
        tail = self.steps(where, side, settled, line, count, men, given)
        for name, (who, function) in QUESTIONS.items():
            for _ in range(self.questions):
                a = [{'m': lambda: r.randrange(MEN), 'x': lambda: r.randrange(MEN), 'o': lambda: r.randrange(MEN), 'n': lambda: r.choice((NOBODY, *range(MEN))), 'b': lambda: r.randint(0, 1), 't': lambda: r.choice((0, 1, 34, 50, 51, 52, 54, 58, 60, r.randrange(110)))}[c]() for c in who]
                if name in ('better', 'crosses', 'in_way') and a[0] == a[1 if name == 'better' else 2]: continue
                if name in ('outruns', 'nearer', 'hands_over') and a[1] == a[2] or name == 'takes_over' and a[1] == a[2]: continue
                caches = bytes(b'\xff' * 1331 + b'\0' * 2 + bytes(4 * 1331) + struct.pack('<f', -1) * 121)
                m.write(at + 331, caches[:1331]), m.write(at + 1664, bytes(5324)), m.write(at + 6992, struct.pack('<121f', *(-1,) * 121))
                place = lambda p: s.data[p] + 1372
                o = lambda n: second + a[n]
                me = first + a[0] if a else 0
                reach = lambda p, whom: (s.ask(0x140533BC0, room, asked, p, whom), room)[1]
                form = 'i'
                if name == 'danger': s.ask(function, context, o(0)); form = 'f'
                elif name == 'limit': s.ask(function, context, side); form = 'f'
                elif name == 'open_angle': s.ask(function, asked, place(me), place(o(1)), up, 0); form = 'f'
                elif name == 'left_out': got = s.ask(function, at, asked, 0, o(0))
                elif name == 'is_free': got = s.ask(function, context, o(0), place(o(0)))
                elif name == 'left_offside': got = self.with_line(function, line, asked, o(0), place(o(0)), 0, at)
                elif name == 'alone': got = s.ask(function, asked, a[0] + first if a[0] < MEN else NOBODY, o(1))
                elif name == 'crosses': got = s.ask(function, at, asked, me, o(1), first + a[2])
                elif name == 'in_way': got = s.ask(function, asked, me, o(1), first + a[2])
                elif name == 'allowed': got = s.ask(function, at, asked, team, o(1), me, NOBODY, 0, s.ask(0x14052C440, asked, o(1)) & 0xFF)
                elif name == 'may_follow': got = s.ask(function, at, asked, o(1), me, a[2], reach(me, o(1)))
                elif name == 'helper': got = s.ask(function, at, asked, me, o(1), a[2], a[3])
                elif name == 'covers_box': got = s.ask(function, asked, me, o(1))
                elif name in ('outruns', 'nearer'): got = s.ask(function, at, asked, me, o(1), o(2))
                elif name == 'better': got = s.ask(function, at, asked, me, first + a[1], o(2))
                elif name == 'hands_over': got = s.ask(function, at, asked, me, o(1), o(2), g(at + 7936 + 2 * a[0], 'H'), at + 7958 + a[0])
                elif name == 'takes_over':
                    m.write(room, struct.pack('<I', first + a[3] if a[3] < MEN else NOBODY))
                    got = s.ask(function, at, asked, a[1], me, o(2), room)
                elif name == 'outranks':
                    if a[2] != g(team + 41632 + 4 * a[0], 'i'): a[2] = g(team + 41632 + 4 * a[0], 'i')
                    got = s.ask(function, a[2], a[1], me, team)
                if form == 'f': want = struct.pack('<f', s.xmm0)
                elif name == 'helper': want = struct.pack('<i', (got & 0xFFFFFFFF) - first if got & 0xFFFFFFFF < 22 else NOBODY)
                else: want = struct.pack('<i', got & 0xFF)
                m.write(at, old)
                out = call(self.port, b'marking', [name.encode(), *given, tail + struct.pack('<4i', *(a + [0] * 4)[:4]), bytes(4)])[10]
                self.compare(f'{where} {name}', a, want, out, form)
                if form == 'i': self.seen[f'  {where} {name}: {"something" if want != bytes(4) and name != "helper" or name == "helper" and want != struct.pack("<i", NOBODY) else "nothing"}'] += 1

    def with_line(self, function: int, line: bytes, *arguments: int) -> int:
        """The mean line is the fourth argument of this one, in a register for numbers."""
        self.line = int.from_bytes(line, 'little')
        got = self.s.ask(function, *arguments)
        self.line = None
        return got

    # A whole frame

    def marks(self) -> None:
        m = self.m
        if self.s is None: self.play.at_rest(self.begin)
        at, asked, team, stop = m.reg('rcx'), m.reg('rdx'), m.reg('r8'), m.reg('r9') & 0xFF
        self.play.at_rest(lambda: self.one('real', at, asked, team, stop))
        if self.s.get(self.s.info + 4460, 'i') != 1: return
        s = self.s
        context, side, touch = m.pointer(asked), s.get(asked + 16, 'i'), self.play.at_rest(lambda: s.ask(0x140A3E190, m.pointer(m.pointer(asked) + 224), 0))
        regions = [(s.team[0], TEAM), (s.team[1], TEAM), (team, TEAM), (at, SIZE), (m.pointer(context + 24), 160000), (s.ball, 10640), (s.info, 6400), (touch, 96), (m.pointer(s.registry + 384), 4424), *((d, 1600) for d in s.data), *((x, 320) for x in s.action), *((x, 4800) for x in s.stats)]
        for _ in range(self.made_up):
            saved = [(where, m.read(where, size)) for where, size in regions]
            def other() -> None:
                self.change(at, team, context, side, touch)
                self.middle = None
                self.one('made up', at, asked, team, stop)
                if self.middle and self.questions:
                    m.write(at, self.middle[0]), m.write(team + 1368, struct.pack('<11i', *(NOBODY,) * MEN))
                    self.ask(at, asked, team, self.middle[1], 'made up')
                self.invented = None
            self.play.at_rest(other)
            for where, old in saved: m.write(where, old)

    def rank(self, kept: int) -> None:
        """Who is how near to whom, to the ball and to the goals: the lists of the frame, out of where everybody is now."""
        m, s, g = self.m, self.s, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        places, ball, real, line = [g(d + 1372, '3f') for d in s.data[:22]], g(kept + 149548, '3f'), g(s.ball + 136, '3f'), g(s.pitch, 'f')
        def ranked(where: int, far, missing: int = -1) -> None:                  # one list of eleven per team, and where everybody is in it
            for t in range(2):
                order = sorted((far(q), q) for q in range(MEN * t, MEN * t + MEN) if q != missing)
                for n in range(MEN): put(where + 88 * t + 8 * n, 'if', order[n][1] if n < len(order) else NOBODY, order[n][0] if n < len(order) else 0)
                for n, (_, q) in enumerate(order): put(where + 178 + q, 'B', n)
            if missing >= 0: put(where + 178 + missing, 'B', MEN - 1)           # himself: last in his own list, with nothing in it
        for p in range(22):
            ranked(kept + 142924 + 200 * p, lambda q: flat(places[p], places[q]), p)
            for q in range(22): put(kept + 147324 + 88 * p + 4 * q, 'f', bearing(places[p], places[q]))
            put(kept + 149460 + 4 * p, 'f', bearing(ball, places[p]))
        ranked(kept + 149260, lambda q: flat(ball, places[q])), ranked(kept + 149568, lambda q: flat(real, places[q]))
        for which, x in ((141548, -line), (142036, line)):
            ranked(kept + which, lambda q: flat(places[q], (x, 0, 0))), ranked(kept + which + 200, lambda q: abs(places[q][0] - x))
            for p in range(22): put(kept + which + 400 + 4 * p, 'f', bearing(places[p], (x, 0, 0)))
        for n, x in ((0, -line), (1, line)): put(kept + 141524 + 4 * n, 'f', bearing(ball, (x, 0, 0)))

    def change(self, at: int, new: int, context: int, side: int, touch: int) -> None:
        """Another situation: the others come at the men who have to look after them, everybody busy with something else, and the team wants something else."""
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        kept, team, other, first, second, info = m.pointer(context + 24), s.team[side], s.team[1 - side], MEN * side, MEN * (1 - side), s.info
        def both(where: int, form: str, *v) -> None: put(team + where, form, *v), put(new + where, form, *v)
        up, now, (line, half) = g(team + 596, 'b'), g(info + 4504, 'i'), g(s.pitch, '2f')
        theirs = lambda often: r.randrange(second, second + MEN) if r.random() < often else NOBODY
        own = lambda often: r.randrange(first, first + MEN) if r.random() < often else NOBODY
        inside = lambda x, z: (max(-line, min(line, x)), 0.0, max(-half, min(half, z)))
        # The team stands in its rows, the others come through them.
        back = r.choice((r.uniform(-line + 4, -20), r.uniform(-35, 5)))
        rows = [r.choice((0, 0, 0, 1, 1, 2)) if n else 0 for n in range(MEN)] if r.random() < 0.5 else [0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 2]
        depth = back, back + r.uniform(6, 16), back + r.uniform(18, 40)
        places = {}
        for n in range(MEN): places[first + n] = inside(up * (depth[rows[n]] + r.gauss(0, 2.5)) if n else -up * (line - r.uniform(0.5, 12)), r.uniform(-half, half) * r.choice((1, 0.6)) if n else r.uniform(-5, 5))
        for n in range(MEN):
            mate = places[first + r.randrange(1, MEN)]
            places[second + n] = inside(mate[0] + r.gauss(0, 7), mate[2] + r.gauss(0, 7)) if n and r.random() < 0.75 else inside(up * r.uniform(back - 8, line), r.uniform(-half, half))
        if r.random() < 0.3:                                                     # before the own goal
            for p in r.sample(range(22), 12): places[p] = inside(-up * (line - r.uniform(1, 25)), r.uniform(-24, 24))
        holder = r.choice((second + r.randrange(1, MEN), second + r.randrange(1, MEN), second + r.randrange(MEN), NOBODY, NOBODY, own(1)))
        at_it = holder if holder != NOBODY else theirs(1)
        ball = inside(places[at_it][0] + r.uniform(-1, 1), places[at_it][2] + r.uniform(-1, 1)) if r.random() < 0.7 else inside(r.uniform(-line, line), r.uniform(-half, half))
        real = inside(ball[0] + r.uniform(-1, 1), ball[2] + r.uniform(-1, 1)) if r.random() < 0.7 else inside(ball[0] + r.uniform(-25, 25), ball[2] + r.uniform(-25, 25))
        if r.random() < 0.4:                                                     # somebody goes at whoever has it
            p = first + r.randrange(1, MEN)
            places[p] = inside(places[at_it][0] - up * r.uniform(0.5, 8), places[at_it][2] + r.uniform(-4, 4))
        busy = (2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 7, 8, 9, 10, 16, 17, 20, 27, 28, 29, 44, 45, 65, 66, 80, 82, 87)
        for p in range(22):
            d, a, t = s.data[p], s.action[p], s.stats[p]
            way, step = r.uniform(0, 360), r.choice((0, 3, 12, 18, 26)) / 3.6 / 54
            if r.random() < 0.5: way = (270 if up == 1 else 90) + r.gauss(0, 30)
            put(d + 1372, '3f', *places[p]), put(d + 1364, 'f', way % 360), put(d + 1396, '3f', step * math.sin(math.radians(way)), 0, step * math.cos(math.radians(way)))
            put(d + 8, '3f', *inside(places[p][0] + r.gauss(0, 8), places[p][2] + r.gauss(0, 8))), put(d + 1488, 'i', r.choice((1, 1, 1, 5, 17, 29, 30, 39, 50, 51, 52, 54, 54, 58, 89)))
            put(a + 1, 'B', r.choice(busy)), put(a + 26, '2Hi'[:2], *(r.randint(0, 30), r.randint(0, 30))), put(a + 34, 'h', r.choice((0, 0, r.randint(1, 60)))), put(a + 292, 'f', (way + r.gauss(0, 20)) % 360)
            put(a + 8, 'I', r.choice((0, 0, 0, 1 << 9, 1 << 22, 1 << 30, 1 << 5)))
            put(t + 28, '2i', r.choice((NOBODY, r.randrange(22))), r.choice((0, 0, 0, 18, 19, 20, 22, 24, 25, 27))), put(t + 4772, 'B', r.randint(0, 4))
            put(info + 5960 + p, 'B', r.random() < 0.95)
        # Where the ball is, was and will be.
        was, lift = g(s.ball + 136, '3f'), r.choice((0.1, 0.1, 0.1, 1.2, 3.5, 7))
        for n in range(250):
            x, y, z = g(s.ball + 136 + 40 * n, '3f')
            put(s.ball + 136 + 40 * n, '3f', x - was[0] + real[0], max(0.1, y - was[1] + lift), z - was[2] + real[2])
        put(kept + 149548, '3f', ball[0], lift if r.random() < 0.6 else 0.1, ball[2]), put(s.ask(0x140A57720, s.ball), '3f', *(r.uniform(-16, 16) * r.choice((0, 0.1, 1)) for _ in range(3))), put(s.ball + 10136, 'I', r.choice((0, 0, 1 << 12, 1 << 10, 1 << 5)))
        self.rank(kept)
        put(kept + 155676, 'i', holder), put(kept + 149564, 'i', r.choice((NOBODY, NOBODY, r.randrange(22))))
        last = min(range(first + 1, first + MEN), key=lambda p: up * places[p][0])
        off = up * places[last][0] if r.random() < 0.8 else back + r.uniform(-6, 6)
        put(kept + 56 + 20 * side, '4fi', *(up * (x + r.uniform(-2, 2)) for x in reversed(depth)), up * off, last)
        nearest = [min(range(MEN * t, MEN * t + MEN), key=lambda p: flat(ball, places[p])) for t in range(2)]
        put(team + 120, 'i', r.choice((nearest[side],) * 4 + (NOBODY,))), put(other + 120, 'i', r.choice((nearest[1 - side],) * 4 + (NOBODY,)))
        both(120, 'i', g(team + 120, 'i'))
        # The shape of the frame before; the one of this frame must not matter.
        for n in range(MEN):
            x, _, z = places[first + n]
            put(team + 19276 + 12 * n, '3f', *inside(x + r.gauss(0, 4), z + r.gauss(0, 4))), put(team + 18940 + 12 * n, '3f', *inside(x + r.gauss(0, 5), z + r.gauss(0, 5)))
            put(team + 19412 + 4 * n, 'i', r.choice((1, 1, 2, 2, 3, 4, 5, 7, 8, 9)) if n else 0), put(team + 19456 + 4 * n, 'i', r.choice((1, 1, 2, 2, 3, 4, 5, 7, 8, 9)) if n else 0), put(other + 19456 + 4 * n, 'i', r.choice((1, 2, 3, 5, 9)) if n else 0)
            for phase in (0, 1): put(team + 34768 + 88 * phase + 8 * n, 'ib', rows[n], rows[:n].count(rows[n]))
            put(team + 35240 + 4 * n, 'i', rows[n] if r.random() < 0.8 else r.randrange(3))
        for phase in (0, 1):
            for row in range(3): put(team + 34648 + 60 * phase + 20 * row, '4fB', depth[row] + 2, depth[row] - r.uniform(0, 3), -20.0, 20.0, rows.count(row))
        put(team + 35232, '2f', up * (back + r.uniform(0, 3)), up * (depth[1] + r.uniform(-3, 3)))
        put(team + 19264, 'i', own(0.15)), put(team + 19272, 'i', own(0.3))
        # What the team wants: orders, tasks, whom they looked after so far.
        for n in range(4): put(kept + 154872 + 16 * side + 4 * n, 'i', r.choice((0, 0, 3, 11, 13, 14, 15))), put(kept + 154936 + 16 * side + 4 * n, 'i', r.choice((NOBODY, r.randrange(22))))
        for n in range(21): both(36360 + 0x13 + n, 'B', r.randint(0, 1))
        for where, often in ((42300, .25), (46860, .1), (47266, .2), (47267, .25), (49450, .25)): both(where, 'B', r.random() < often)
        both(42308, 'i', r.choice((0, 50, 300))), both(47268, 'i', r.choice((0, 1, 2, 2, 2, 2, 3, 4))), both(47312, 'i', theirs(0.2)), both(1756, 'i', theirs(0.15)), both(47292, 'I', r.choice((0, 0, 0, 1 << r.randrange(MEN))))
        followed = list(range(second, second + MEN)) + [NOBODY] * 5
        r.shuffle(followed)
        for n in range(MEN):
            close = sorted(range(second, second + MEN), key=lambda q: flat(places[first + n], places[q]))[:3]
            if followed[n] != NOBODY and r.random() < 0.6 and (near := [q for q in close if q not in followed[:n]]): followed[n] = near[0]
        if r.random() < 0.9: followed = [p if p not in followed[:n] else NOBODY for n, p in enumerate(followed[:MEN])]
        for n in range(MEN):
            for k in range(4): both(41676 + 52 * n + 12 * k, '3i', r.choice((0, 0, 1, 54, 58, 50, 34, 29)), *(now - r.choice((0, 1, 30)),) * 2)
            both(41676 + 52 * n + 48, 'i', r.randrange(4)), both(648 + 64 * n, 'B', r.randint(0, 1))
        tasks = 0, 0, 0, 54, 54, 54, 58, 34, 50, 51, 52, 60, 39, 109
        for n in range(MEN):
            both(1368 + 4 * n, 'i', followed[n]), both(41632 + 4 * n, 'i', r.choice(tasks))
            if r.random() < 0.2: put(new + 41632 + 4 * n, 'i', r.choice(tasks))
            both(620 + 64 * n, '3f', *inside(places[first + n][0] + r.gauss(0, 8), 0)), both(632 + 64 * n, 'i', r.choice((0, 0, 0, 50))), both(636 + 64 * n, '3f', *inside(places[first + n][0] + r.gauss(0, 8), 0))
            both(656 + 64 * n, 'B', r.random() < 0.3), both(668 + 64 * n, 'B', r.random() < 0.3), both(47244 + 2 * n, 'H', r.choice((0, 0, 0, 0, 0, 1, 2, 5))), both(47300 + n, 'B', r.random() < 0.3), both(46920 + 4 * n, 'i', r.choice((0, 48, 48, 48, 36)))
            put(other + 41632 + 4 * n, 'i', r.choice((0, 0, 29, 30, 35, 36, 39, 47))), put(other + 620 + 64 * n, '3f', r.uniform(-line, line), 0, 0), put(other + 35893 + n, 'B', r.random() < 0.15), put(s.stats[second + n] + 4772, 'B', r.randint(0, 4))
        # What is kept of the frames before.
        put(at + 6988, 'i', own(0.3))
        for n in range(MEN):
            put(at + 7848 + 4 * n, 'i', r.choice((NOBODY, r.randrange(second, second + MEN)))), put(at + 7892 + 4 * n, 'i', now - r.choice((0, 5, 30, 60, 90)))
            stays = r.random() < 0.15
            put(at + 7936 + 2 * n, 'h', r.randint(1, 6) if stays else 0), put(at + 7972 + 4 * n, 'i', r.choice((first + n, own(1))) if stays else NOBODY)
        # The last touch, the restart, the clock.
        put(touch + 56, 'Q', s.ask(0x140A62FE0, context, r.randrange(22)))
        put(touch, 'i', r.choice((1, 2, 3, 3, 3, 3, 5, 9, 14, 16))), put(touch + 4, '2i', r.choice((1 - side, 1 - side, side)), g(touch + 8, 'i')), put(touch + 16, 'i', now - r.choice((0, 2, 5, 40, 300))), put(touch + 28, 'i', r.choice((0, 0, 1, 3, 4, 5))), put(touch + 64, 'i', r.choice((0, 0, 3, 4, 5)))
        put(info + 5460, 'i', r.choice((0, 0, 0, 0, 1, 2, 2, 3, 4, 5, 5, 6))), put(info + 5492, 'i', r.choice((0, 0, 1))), put(info + 4512, 'i', r.choice((20, 200, 260, 3000))), put(info + 4508, 'i', r.choice((20, 200, 3000))), put(info + 5468, 'f', r.uniform(-line, line))
        put(info + 5948, '2i', theirs(0.3), theirs(0.1)), put(team + 19216, 'i', own(0.2)), put(team + 19260, 'i', own(0.2))
        # The users: none, or one or two of this team.
        pads = m.pointer(s.registry + 384)
        for n in range(24): put(pads + 116 * n + 32, 'i', NOBODY)
        for n in range(r.choice((0, 0, 1, 1, 2))): put(pads + 116 * n + 6, 'B', 0), put(pads + 116 * n + 13, 'B', 0), put(pads + 116 * n + 32, 'i', own(1) if r.random() < 0.4 else nearest[side]), put(pads + 4328 + 4 * n, 'i', r.choice((0, 2, 3, 5)))
        few = lambda often: [r.random() < often for _ in range(22)]
        expert = r.random() < 0.6
        self.invented = {'knows': [r.randint(70, 99) if expert else r.randint(5, 99) for _ in range(22)], 'after a corner': few(0.02), 'left out': few(0.04), 'style 10': few(0.3), 'plan': team + 36360,
                         'marks of the plan': [r.randrange(MEN) if r.random() < 0.06 else NOBODY for _ in range(MEN)], 'since the kick-off': r.choice((0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 20, 150, 300, 350, 3000))}

    def one(self, name: str, at: int, asked: int, team: int, stop: int) -> None:
        m, s, g = self.m, self.s, self.s.get
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        if g(s.info + 4460, 'i') != 1:
            self.seen[name + ': no play'] += 1
            return
        given = self.given(at, asked, team, context, side, stop)
        if g(s.team[1 - side] + 592, 'f') != (270.0 if g(team + 596, 'b') == 1 else 90.0): self.seen['THEIR ATTACK POINTS ELSEWHERE'] += 1
        old, orders = (m.read(at, SIZE), m.read(team, TEAM)), self.orders(team)
        s.ask(MARKS, at, asked, team, stop)
        want = self.kept(at, team) + self.orders(team)
        m.write(at, old[0]), m.write(team, old[1])
        if self.invented is not None and self.middle:
            middle, count = self.middle
            m.write(at, middle)
            settled = self.settled(at, MEN * side, MEN * (1 - side))
            kept = self.kept(at, team)                                           # the frames for which a man stays have been counted down by now
            m.write(at, old[0])
            self.steps(name, side, settled, middle[7832:7836], count, middle[7828], [*given[:6], given[6][:-len(kept)] + kept, given[7]])
        blocks = [b'assign', *given, orders, bytes(len(want))]
        out = call(self.port, b'marking', blocks)[10]
        has = g(team + 597, 'B')
        self.seen[f'  {name}: side {side}, ' + ('has the ball' if has else f'{sum(v < 22 for v in struct.unpack("<11i", want[:44]))} followed')] += 1
        if out == want: self.calls['marking'].append([(b, want if n == 10 else b) for n, b in enumerate(blocks)])
        what = ' with the ball' if has else ''
        self.compare(f'{name} frame' + what, side, want[:224], out[:224], 'i')
        for n in range(MEN): self.compare(f'{name} orders' + what, (side, n, struct.unpack('<30i', orders[120 * n:120 * n + 120])), want[224 + 120 * n:344 + 120 * n], out[224 + 120 * n:344 + 120 * n], 'i')

    def compare(self, name: str, about, want: bytes, out: bytes, form: str) -> None:
        if want == out:
            self.seen[name + ': equal'] += 1
            return
        self.seen[name + ': ANOTHER'] += 1
        if self.seen[name + ': ANOTHER'] <= self.prints:
            form = form if struct.calcsize('<' + form) == len(want) else form * (len(want) // struct.calcsize('<' + form))
            print(name, self.play.m.n if hasattr(self.play.m, 'n') else '', about, 'original', struct.unpack('<' + form, want), 'port', struct.unpack('<' + form, out), flush=True)


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    if 'pad' not in options: nobody_at_a_pad(play)
    check = MarkCheck(play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1)), int(options.get('questions', 0)))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key, count)
    if 'store' in options: write_calls(options['store'], {'marking': check.calls['marking'][:int(options.get('stored', 60))]})
    return any('ANOTHER' in str(k) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
