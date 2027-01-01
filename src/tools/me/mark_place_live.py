#!/usr/bin/env python3
"""Where a man goes who looks after somebody (mark_place.h) against the original in a recorded match: each time a team works it out, the port does, too.

usage: mark_place_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Of a made-up situation the original first settles who looks after whom. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import ctypes
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP

from command_check import write_calls
from holder_live import nobody_at_a_pad
from marking_live import MARKS, SIZE, TEAM, MarkCheck
from shape_live import MEN, NOBODY, Play, call

PLACES, WAITED, SET_PIECE, STEERED = 0x140628400, 0x140A64260, 0x140A533A0, 0x140479470


class PlaceCheck(MarkCheck):
    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int) -> None:
        super().__init__(play, port, prints, made_up, seed, 0)
        del play.stops[MARKS]
        play.stops[MARKS] = lambda: None
        play.stop_at(PLACES, self.places)

    def begin(self) -> None:
        super().begin()
        m = self.m
        def instead(function: int, value) -> None:
            def answer(e) -> None:
                if self.invented is None or (result := value(self.invented)) is None: return
                sp = m.reg('rsp')
                m.reg('rax', result), m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
            m.on(function, answer)
        instead(WAITED, lambda x: x['waited for'][m.reg('rdx') & 0xFFFFFFFF])
        instead(SET_PIECE, lambda x: x['after a set piece'] if m.reg('rdx') & 0xFF else None)
        m.mu.ctl_flush_tb()

    def memory(self, at: int, team: int) -> bytes:
        """MarkerMemories."""
        g, read = self.s.get, self.m.read
        number = lambda v: v if v < 22 else NOBODY
        return b''.join(read(team + 1412 + 12 * n, 12) + struct.pack('<I', number(g(at + 7520 + 28 * n, 'I'))) + read(at + 7524 + 28 * n, 24) +
                        struct.pack('<3i', *(g(team + where + n, 'B') != 0 for where in (1544, 1555, 47300))) + read(team + 47156 + 4 * n, 4) for n in range(MEN))

    def marker(self, at: int, new: int, context: int, side: int) -> bytes:
        """MarkerSight."""
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        team, info, first, second, register = s.team[side], s.info, MEN * side, MEN * (1 - side), m.pointer(s.registry + 384)
        given = [struct.pack('<f4i', g(s.stats[first + n] + 0x128, 'f'), g(s.live[first + n] + 39, 'B'), g(s.live[first + n] + 64, 'I') >> 22 & 1, g(new + 46920 + 4 * n, 'i'), g(new + 34768 + 8 * n, 'i')) for n in range(MEN)]
        for p in range(second, second + MEN):
            given.append(struct.pack('<4i', g(s.live[p] + 39, 'B'), ask(STEERED, register, p) & 0xFF, ask(WAITED, context, p) & 0xFF, g(s.action[p] + 8, 'I') >> 3 & 1))
            if g(s.action[p] + 64, 'B') != g(s.data[p] + 1456, 'i'): self.seen['his gait is another one'] += 1
            if m.read(s.stats[p] + 4784, 12) != m.read(ask(0x140A76240, s.data[p]), 12): self.seen['the end of his way is another one'] += 1
        given.append(struct.pack('<11i', *(v if v < 22 else NOBODY for v in g(at + 44, '11I'))))
        given.append(struct.pack('<9i', 0 if g(team + 41628, 'B') else g(team + 41620, 'i'), g(team + 536, 'i'), g(new + 47268, 'i'), g(new + 42300, 'B') != 0, g(new + 47267, 'B') != 0, g(new + 42308, 'i'), min(g(new + 47312, 'I'), NOBODY),
                                 ask(SET_PIECE, context, 1) & 0xFF, g(info + 5320 + 4 * (side == 0), 'i') == 1))
        given.append(m.read(ask(0x140A6CF70, s.ball, 5), 12))
        return b''.join(given) + self.memory(at, new) + self.orders(new)

    def places(self) -> None:
        m = self.m
        if self.s is None: self.play.at_rest(self.begin)
        s = self.s
        at, asked, team, period = m.reg('rcx'), m.reg('rdx'), m.reg('r8'), m.reg('r9') & 0xFFFFFFFF
        phase = struct.unpack('<I', m.read(m.reg('rsp') + 40, 4))[0]
        if s.get(s.info + 4460, 'i') != 1 or s.get(team + 597, 'B'):
            self.seen['not in play, or with the ball'] += 1
            return
        self.play.at_rest(lambda: self.place('real', at, asked, team, period, phase))
        context, side = m.pointer(asked), s.get(asked + 16, 'i')
        touch = self.play.at_rest(lambda: s.ask(0x140A3E190, m.pointer(context + 224), 0))
        regions = [(s.team[0], TEAM), (s.team[1], TEAM), (team, TEAM), (at, SIZE), (m.pointer(context + 24), 160000), (s.ball, 10640), (s.info, 6400), (touch, 96), (m.pointer(s.registry + 384), 4424), *((d, 1600) for d in s.data),
                   *((x, 320) for x in s.action), *((x, 4800) for x in s.stats), *((x, 80) for x in s.live)]
        for _ in range(self.made_up):
            saved = [(where, m.read(where, size)) for where, size in regions]
            def other() -> None:
                self.change(at, team, context, side, touch)
                self.middle = None
                self.more(at, team, context, side)
                s.ask(MARKS, at, asked, team, 0)
                self.after(at, team, side)
                self.place('made up', at, asked, team, period, phase)
                self.invented = None
            self.play.at_rest(other)
            for where, old in saved: m.write(where, old)

    def more(self, at: int, new: int, context: int, side: int) -> None:
        """What only the place asks for."""
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        team, info, now = s.team[side], s.info, g(s.info + 4504, 'i')
        put(new + 597, 'B', 0), put(team + 597, 'B', 0)
        for p in range(22):
            put(s.stats[p] + 0x128, 'f', r.choice((60.0, 90.0, 120.0, 180.0))), m.write(s.stats[p] + 4784, m.read(s.ask(0x140A76240, s.data[p]), 12))
            put(s.live[p] + 39, 'B', r.randint(40, 99)), put(s.live[p] + 21, 'B', r.randint(40, 99)), put(s.live[p] + 64, 'I', g(s.live[p] + 64, 'I') & ~(1 << 22) | (r.random() < 0.1) << 22)
            put(s.action[p] + 8, 'I', g(s.action[p] + 8, 'I') | (r.random() < 0.2) << 3)
            gait = r.choice((1, 2, 3, 3, 3, 5))
            put(s.action[p] + 64, 'B', gait), put(s.data[p] + 1456, 'i', gait)               # he publishes it at the end of his frame
        put(team + 41620, 'i', r.choice((0, 100, 150, 200, 275, 300, 380, 400, 450, 500, 500, 560, 600))), put(team + 41628, 'B', r.random() < 0.05), put(team + 536, 'i', r.choice((0, 3, 4, 5, 5000)))
        for where, often in ((47267, .25), (42300, .25)): put(new + where, 'B', r.random() < often)
        put(new + 47268, 'i', r.choice((0, 1, 2, 2, 2, 3, 4))), put(new + 42308, 'i', r.choice((0, 50, 216, 217, 300, 400, 540, 541, 900)))
        put(info + 5316, 'i', r.randint(0, 1)), put(info + 5320, '2i', r.randint(0, 1), r.randint(0, 1)), put(info + 5476, 'f', r.uniform(-34, 34)), put(info + 5464, 'i', r.randint(0, 1))
        put(info + 4504, 'i', now + r.choice((0, 0, *range(60))))
        self.invented |= {'waited for': [r.random() < 0.1 for _ in range(22)], 'after a set piece': r.random() < 0.3}

    def after(self, at: int, new: int, side: int) -> None:
        """What is kept from the frames before, for those who look after somebody now."""
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        for n in range(MEN):
            whom = g(new + 1368 + 4 * n, 'I')
            x, y, z = g(s.data[whom if whom < 22 else 0] + 1372, '3f')
            put(new + 34768 + 8 * n, 'i', g(s.team[side] + 34768 + 8 * n, 'i') if r.random() < 0.9 else r.randrange(3)), put(new + 46920 + 4 * n, 'i', r.choice((48, 48, 48, 48, 48, 36, 43)))
            put(new + 1412 + 12 * n, '3f', x + r.gauss(0, 3), 0, z + r.gauss(0, 3)), put(s.team[side] + 620 + 64 * n, '3f', x + r.gauss(0, 3), 0, z + r.gauss(0, 3))
            if r.random() < 0.9 and whom < 22: put(at + 7520 + 28 * n, 'I6f', whom, r.uniform(-.2, .2), 0, r.uniform(-.2, .2), x + r.gauss(0, 3), 0, z + r.gauss(0, 3))
            if r.random() < 0.95: put(at + 44 + 4 * n, 'I', whom)
            if r.random() < 0.95: put(s.team[side] + 41632 + 4 * n, 'i', g(new + 41632 + 4 * n, 'i'))

    def place(self, name: str, at: int, asked: int, team: int, period: int, phase: int) -> None:
        m, s, g = self.m, self.s, self.s.get
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        if period != 4: self.seen[f'{name}: PERIOD {period}'] += 1
        given = self.given(at, asked, team, context, side, 0)
        question = self.marker(at, team, context, side)
        before, old = self.memory(at, team), (m.read(at, SIZE), m.read(team, TEAM))
        s.ask(PLACES, at, asked, team, period, phase)
        want = self.memory(at, team) + self.orders(team)
        m.write(at, old[0]), m.write(team, old[1])
        blocks = [*given, question, bytes(len(want))]
        out = call(self.port, b'mark_place', blocks)[9]
        if out == want: self.calls['mark_place'].append([(b, want if n == 9 else b) for n, b in enumerate(blocks)])
        follows = g(team + 1368, '11I')
        for n in range(MEN):
            if follows[n] > 21:
                self.compare(f'{name} nobody to follow', (side, n), want[56 * n:56 * n + 56], out[56 * n:56 * n + 56], 'i')
                continue
            a, b, was = want[56 * n:56 * n + 56], out[56 * n:56 * n + 56], before[56 * n:56 * n + 56]
            about = side, n, follows[n], 'sees' if a[40] else 'not'
            for what, first, last, form in (('place', 0, 12, '3f'), ('saw', 12, 16, 'i'), ('went', 16, 28, '3f'), ('stood', 28, 40, '3f'), ('sees', 40, 44, 'i'), ('cuts off', 44, 48, 'i'), ('alone', 48, 52, 'i'), ('matters', 52, 56, 'f')):
                self.compare(f'{name} {what}', about, a[first:last], b[first:last], form)
            self.seen[f'  {name}: ' + ('he sees him' if a[40] else 'by memory' if a[:12] != was[:12] else 'nothing')] += 1
            if a[44]: self.seen[f'  {name}: cuts off'] += 1
        self.compare(f'{name} orders', side, want[616:], out[616:], 'i')

    def compare(self, name: str, about, want: bytes, out: bytes, form: str) -> None:
        super().compare(name, about, want, out, form if form != '3f' else 'fff')


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    if 'pad' not in options: nobody_at_a_pad(play)
    check = PlaceCheck(play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1)))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key, count)
    if 'store' in options: write_calls(options['store'], {'mark_place': check.calls['mark_place'][:int(options.get('stored', 60))]})
    return any('ANOTHER' in str(k) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
