#!/usr/bin/env python3
"""How a man delays the one with the ball (delay.h) against the original in a recorded match: each time a team thinks, all of its men are asked what they would do in that work.

usage: delay_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import ctypes
import math
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP

from command_check import write_calls
from duel_check import path
from first_defender_live import DefenderCheck
from holder_live import nobody_at_a_pad
from shape_live import MEN, NOBODY, Play, call

METHODS, FRAME, COMMON_FRAME, WAY, MANNER, LOOKS, STYLE, CONDITION, CLEARS = 0x142634B38, 0x140964390, 0x1405141F0, 0x140965CE0, 0x1409677C0, 0x140964DB0, 0x140965AB0, 0x140A58550, 0x140A76270
OBJECT, ORDERS = 256, 8192
ANSWER = (('memory', 0, 32, 'iiffiiff'), ('place', 32, 44, '3f'), ('corner', 44, 60, 'ifff'), ('pace', 60, 64, 'i'), ('action', 64, 68, 'i'), ('look', 72, 84, '3f'), ('style', 68, 72, 'i'))


class DelayCheck(DefenderCheck):
    WORK, ANSWER = 'delay', ANSWER
    TALLIES = (('corners', 44), ('pace', 60), ('action', 64), ('style', 68), ('rushes', 20), ('in line', 16))   # of the answer: what to count

    def begin(self) -> None:
        super().begin()
        m = self.m
        self.object, self.orders, self.values = (m.synthetic(name, size) for name, size in (('a man who delays', OBJECT), ('his orders', ORDERS), ('what he answers', 256)))
        for at, size in ((self.object, OBJECT), (self.orders, ORDERS), (self.values, 256)): m.define(at, bytes(size), 'a question', 'a question')
        self.asking = False
        def leave(result: int) -> None:
            sp = m.reg('rsp')
            m.reg('rax', result), m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
        m.on(COMMON_FRAME, lambda e: self.asking and leave(0))
        m.on(CONDITION, lambda e: self.invented is not None and leave(self.invented['condition'][m.reg('rcx')]))
        m.mu.ctl_flush_tb()

    def closer(self, at: int, asked: int, team: int, context: int, side: int) -> bytes:
        """CloserSight."""
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        own, kept, register, first = s.team[side], m.pointer(context + 24), m.pointer(s.registry + 384), MEN * side
        whom = lambda v: v if v < 22 else NOBODY
        given = [struct.pack('<f3i', g(s.action[p] + 284, 'f'), g(s.data[p], 'B'), ask(0x140A75BE0, s.data[p]) & 0xFFFFFFFF, g(s.live[p] + 31, 'B')) for p in range(22)]
        given.append(struct.pack('<22i', *(whom(v) for v in g(own + 1568, '11I')), *(g(s.stats[first + n] + 80, 'i') for n in range(MEN))) + m.read(own + 42332, 16))
        help_ = next((n for n in range(8) if ask(0x140A55D40, register, side, n) & 0xFF), NOBODY)
        rules = ask(0x141E5D4C0, 0, 15)
        given.append(struct.pack('<3if', s.whom(0x140A62EA0, context, g(ask(0x140A3E880, m.pointer(context + 224)), 'Q')), g(own + 1767, 'B'), g(rules + 56, 'B'), g(rules + 60, 'f')))
        given.append(struct.pack('<2if3i', any(g(own + n, 'B') for n in (241, 46866, 46869)), help_, g(s.ball + 10564, 'f'), *(whom(g(kept + 149260 + 88 * (1 - side) + 8 * n, 'I')) for n in range(3))))
        for p in range(22):
            given.append(struct.pack('<6i', g(s.live[p] + 39, 'B'), ask(0x140479470, register, p) & 0xFF, ask(0x140A64260, context, p) & 0xFF, g(s.action[p] + 8, 'I') >> 3 & 1, ask(0x140A64030, p, 0, s.roster[p // MEN], s.team[p // MEN]) & 0xFF,
                                     min(g(s.data[p] + 1544, 'I'), 8)))
        given += [m.read(own + 636 + 64 * n, 12) for n in range(MEN)]
        given.append(struct.pack('<2i', min(g(own + 1772, 'I'), 3), g(kept + 104 + 4 * side, 'i') == 2))
        return b''.join(given)

    def defence(self, context: int, side: int, touch: int) -> None:
        super().defence(context, side, touch)
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        team, other, kept, first, second = s.team[side], s.team[1 - side], m.pointer(context + 24), MEN * side, MEN * (1 - side)
        up, rate = g(team + 596, 'b'), 54
        anybody = lambda often, of: r.randrange(of, of + MEN) if r.random() < often else NOBODY
        self.invented['condition'] = {x: r.choice((100, 90, 75, r.randrange(10, 101))) for x in s.stats}
        if r.random() < 0.6:                                                     # a ball that goes somewhere
            way, kmh, height = r.choice((r.uniform(0, 360), (270 if up == 1 else 90) + r.gauss(0, 40))) % 360, r.choice((0, 3, 12, 30, 60)), r.choice((0.11, 0.11, 0.11, 2.0))
            points = path(r, g(s.ball + 136, '3f'), way, kmh, height, rate)
            for n, point in enumerate(points): put(s.ball + 136 + 40 * n, '3f', *point)
            put(s.ball + 10564, 'f', way), put(s.ball + 10568, '3f', *((b - a) * rate for a, b in zip(points[0], points[1])))
        else:
            put(s.ball + 10564, 'f', r.uniform(0, 360))
        put(s.ball + 130, 'H', r.choice((0, 0, 4))), put(s.ball + 28, '3f', *((0, -1, 0) if r.random() < 0.8 else (r.uniform(-50, 50), 0.11, 0)))
        for p in range(22):
            d, (x, _, z) = s.data[p], g(s.data[p] + 1372, '3f')
            count, pace = r.choice((0, 0, 2, 2, 3, 7)), r.choice((0, 4, 10, 16, 28))
            put(d, 'B', count > 2 and r.random() < 0.5), put(d + 3, 'B', r.randrange(1, count) if count else 0), put(d + 4, 'B', count), put(d + 264, 'B', 0), put(d + 1012, 'B', count != 0), put(d + 1020, 'f', pace)
            for n in range(count): put(d + 24 + 12 * n, '3f', x + r.gauss(0, 4), 0, z + r.gauss(0, 4))
            put(d + 8, '3f', *(x + r.gauss(0, 4), 0, z + r.gauss(0, 4)) if r.random() < 0.7 else (x, 0, z)), put(d + 20, 'f', 0)
            put(s.action[p] + 284, 'f', r.uniform(0, 360)), put(s.stats[p] + 80, 'I', r.choice((NOBODY, NOBODY, r.randrange(22))))
            put(s.stats[p] + 4772, 'i', r.choice((0, 1, 2, 3, 3, 4, 4)))
            if r.random() < 0.3: put(s.action[p] + 1, 'B', r.choice((4, 5, 6)))
        for n in range(MEN): put(team + 1568 + 4 * n, 'I', anybody(0.3, second))
        put(team + 42332, '4f', *(r.uniform(0, 360) for _ in range(4)))
        for where in (241, 46866, 46869): put(team + where, 'B', r.random() < 0.1)
        put(other + 120, 'I', r.choice((g(other + 120, 'I'), g(kept + 149260 + 88 * (1 - side), 'I'), NOBODY)))
        if r.random() < 0.5: put(team + 47312, 'I', g(team + 1568 + 4 * r.randrange(MEN), 'I'))
        for n in range(MEN):
            if r.random() < 0.2: put(team + 41632 + 4 * n, 'i', 58)
        if r.random() < 0.5: put(s.data[first + r.randrange(MEN)] + 1372, '3f', *(v + r.gauss(0, 2) * (k != 1) for k, v in enumerate(g(kept + 149548, '3f'))))

    def kept_of(self, name: str, whom: int) -> bytes:
        """DelayMemory."""
        r = self.r
        if name == 'real': return struct.pack('<2iffiiff', r.choice((0, 7)), NOBODY, 0, 0, 0, 0, 0, r.choice((90.0, 270.0)))
        frames = r.choice((0, 0, 1, 30))
        return struct.pack('<2iffiiff', frames, r.choice((whom, whom, NOBODY, r.randrange(22))), r.uniform(-50, 50), r.choice((0, 1, -1)), r.random() < 0.5, r.random() < 0.4 and frames > 0, r.choice((0, 0, 2)), r.uniform(0, 360))

    def original(self, me: int, memory: bytes) -> bytes:
        """One frame of it, without what all kinds of work have in common."""
        m, s, g, ask, at, values = self.m, self.s, self.s.get, self.s.ask, self.object, self.values
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        frames, whom, first_x, side, in_line, rushes, room, line_way = struct.unpack('<2iffiiff', memory)
        m.write(at, struct.pack('<Q', METHODS) + bytes(OBJECT - 8)), m.write(self.orders, bytes(ORDERS)), m.write(values, bytes(256))
        put(at + 48, 'i', frames), put(at + 56, 'i', whom), put(at + 200, '2f', first_x, side), put(at + 216, 'B', in_line), put(at + 168, 'B', rushes), put(at + 164, 'f', room), put(at + 84, 'f', line_way)
        put(at + 140, 'f', -1), put(at + 184, 'i', 3)
        self.asking = True
        ask(FRAME, at, me, self.orders, 0)
        self.asking = False
        target, pace, action, look, way = values, values + 16, values + 20, values + 32, self.orders + 2268
        ask(CLEARS, way), m.write(target, m.read(at + 172, 12)), put(pace, '2i', 3, 3), put(at + 48, 'i', frames)     # the frame counts itself when it ends
        ask(WAY, at, me, self.orders, target), ask(MANNER, at, me, self.orders, target, pace, action), ask(LOOKS, at, me, target, look)
        style = ask(STYLE, at, me, target, g(pace, 'i')) & 0xFFFFFFFF
        corners = g(way + 1012, 'B')
        return (struct.pack('<2iffiiff', g(at + 48, 'i') + 1, min(g(at + 56, 'I'), NOBODY), *g(at + 200, '2f'), g(at + 216, 'B'), g(at + 168, 'B'), g(at + 164, 'f'), g(at + 84, 'f')) + m.read(target, 12)
                + struct.pack('<i', corners) + (m.read(way + 288 + 36, 12) if corners == 3 else bytes(12)) + m.read(pace, 8) + struct.pack('<i', style) + m.read(look, 12))

    def beside(self, me: int, want: bytes) -> bytes: return b''        # what the port gets with the man beside what he keeps

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g = self.m, self.s, self.s.get
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640)]
        me, first = self.room + 128, next((n for n, v in enumerate(g(s.team[side] + 41632, '11i')) if v == 58), NOBODY)
        for n in range(MEN):
            if not g(s.info + 5960 + MEN * side + n, 'B'): continue
            m.write(me, bytes(4) + struct.pack('<I', MEN * side + n) + bytes(48) + struct.pack('<Q', context))
            whom = s.ask(0x1409634B0, me) & 0xFFFFFFFF
            if (memory := self.kept_of(name, whom)) is None: continue
            want = self.original(me, memory)
            memory += self.beside(me, want)
            blocks = [*given, struct.pack('<i', n) + memory, bytes(len(want))]
            out = call(self.port, self.WORK.encode(), blocks)[12]
            if out == want: self.calls[self.WORK].append([(b, want if k == 12 else b) for k, b in enumerate(blocks)])
            about = side, n, 'first' if n == first else 'helps', 'held' if g(m.pointer(context + 24) + 155676, 'I') < 22 else 'loose', 'whom', whom, 'frames', struct.unpack_from('<i', memory)[0]
            for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
            for what, k in self.TALLIES: self.seen[f"  {name} {what}: {struct.unpack_from('<i', want, k)[0]}"] += 1


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str, kind=DelayCheck) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    if 'pad' not in options: nobody_at_a_pad(play)
    check = kind(play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1)))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key, count)
    if 'store' in options: write_calls(options['store'], {kind.WORK: check.calls[kind.WORK][::max(1, len(check.calls[kind.WORK]) // int(options.get('stored', 60)))][:int(options.get('stored', 60))]})
    return any('ANOTHER' in str(k) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
