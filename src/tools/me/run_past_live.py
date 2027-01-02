#!/usr/bin/env python3
"""How a full back goes past the man with the ball (run_past.h) against the original in a recorded match: each time a team thinks, all of its men are asked what they would do in that work.

usage: run_past_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. The original's search for a way round the others is left out on its side (ME-D4).
Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP

from delay_live import CLEARS, ORDERS, main
from runs_live import RunsCheck
from shape_live import MEN, NOBODY, call

METHODS, PLACE, WAY, MANNER, PACE, LOOKS, STYLE = 0x1426369B0, 0x140994090, 0x140994C30, 0x1409959B0, 0x140995400, 0x140993EB0, 0x140994070
GOES_ROUND, HOLDER, SIZE = 0x140518CD0, 0x140A627E0, 4096
ANSWER = (('memory', 0, 12, 'iii'), ('place', 12, 24, '3f'), ('way', 24, 72, 'i' * 3 + 'f' * 9), ('pace', 72, 76, 'i'), ('action', 76, 80, 'i'), ('style', 80, 84, 'i'), ('look', 84, 96, '3f'), ('arrives', 96, 100, 'f'))


class RunPastCheck(RunsCheck):
    WORK, ANSWER = 'run_past', ANSWER
    LEFT_OUT = (GOES_ROUND,)
    TALLIES = (('stage', 0), ('waits', 4), ('keeps his way', 24), ('corners', 28), ('pace', 72), ('action', 76), ('style', 80))

    def begin(self) -> None:
        super().begin()
        m = self.m
        self.man = m.synthetic('a man who goes past', SIZE)
        m.define(self.man, bytes(SIZE), 'a question', 'a question')
        def leave(result: int) -> None:
            sp = m.reg('rsp')
            m.reg('rax', result), m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
        for left_out in self.LEFT_OUT: m.on(left_out, lambda e: self.asking and leave(0))
        m.on(HOLDER, lambda e: self.asking and self.invented is not None and m.reg('rdx') & 0xFFFFFFFF and leave(self.invented['had it last']))
        m.mu.ctl_flush_tb()

    def defence(self, context: int, side: int, touch: int) -> None:
        super().defence(context, side, touch)
        m, r, g = self.m, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        own, kept, first = self.s.team[side], m.pointer(context + 24), MEN * side
        self.invented['had it last'] = r.choice((NOBODY, *range(first, first + MEN)))
        put(own + 46851, 'B', r.random() < 0.04), put(own + 36072, 'H', r.choice((0, 0, 13, 5))), put(own + 36136, '11h', *(r.choice((0, 0, 0, 0, 0, 0, 0, 21)) for _ in range(MEN)))
        put(kept + 150816 + 24, 'B', r.random() < 0.5), put(kept + 150816 + 36, 'i', r.getrandbits(11) & r.getrandbits(11))
        for k in range(2): put(kept + 149792 + 12 * k, 'i', r.choice((NOBODY, NOBODY, first + r.randrange(MEN))))
        m.write(kept + 150634, bytes(r.random() < 0.5 for _ in range(180)))
        for n in range(MEN):
            at = own + 64 * n
            put(at + 648, 'B', r.choice((0, 0, 0, 0, 0, 0, 16, 1, 2, 4, 5, 6, 8, 9, 10))), put(at + 652, 'i', r.choice((0, 0, 0, 0, 1, 18))), put(at + 657, 'B', r.random() < 0.3), put(at + 669, 'B', r.random() < 0.6)

    def past(self, context: int, side: int) -> bytes:
        """RunPastSight."""
        m, g, ask = self.m, self.s.get, self.s.ask
        own, kept = self.s.team[side], m.pointer(context + 24)
        small = lambda v: v if v < 22 else NOBODY
        self.asking = True
        last = next((who for n in range(1, 10) if (who := ask(HOLDER, context, n) & 0xFFFFFFFF) < 22), NOBODY)
        self.asking = False
        return (struct.pack('<3i', last, g(own + 46851, 'B'), g(own + 36072, 'H')) + struct.pack('<11i', *g(own + 36136, '11h'))
                + struct.pack('<3i', g(kept + 150816 + 36, 'i') if g(kept + 150816 + 24, 'B') else 0, *(small(g(kept + 149792 + 12 * k, 'I')) for k in range(2))) + struct.pack('<180i', *m.read(kept + 150634, 180)))

    def original(self, me: int, memory: bytes) -> bytes:
        m, s, g, ask, at, values = self.m, self.s, self.s.get, self.s.ask, self.man, self.values
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        stage, waits, begun = struct.unpack('<3i', memory)
        m.write(at, struct.pack('<Q', METHODS) + bytes(SIZE - 8)), m.write(self.orders, bytes(ORDERS)), m.write(values, bytes(256))
        put(at + 8, 'i', stage), put(at + 0x58C, 'B', waits), put(at + 0x35, 'B', begun)
        target, pace, action, look, way, is_on = values, values + 16, values + 20, values + 32, self.orders + 2268, s.data[g(me + 4, 'I')]
        self.asking = True
        ask(CLEARS, way), ask(PLACE, at, target, me, self.orders), put(pace, '2i', 3, 3), ask(WAY, at, me, self.orders, target)
        keeps = begun and m.read(way, 1012) == m.read(is_on, 1012)
        if not ask(MANNER, at, me, self.orders, target, pace, action) & 0xFF: put(pace, '2I', ask(PACE, at, me, target) & 0xFFFFFFFF, 2)
        ask(LOOKS, at, me, target, look)
        style = ask(STYLE, at, me, target, *g(pace, '2i')) & 0xFFFFFFFF
        self.asking = False
        corners = 0 if keeps else g(way + 1012, 'B')
        return (struct.pack('<3i', g(at + 8, 'i'), g(at + 0x58C, 'B'), g(at + 0x35, 'B')) + m.read(target, 12) + struct.pack('<3i', bool(keeps), corners, 0 if keeps else g(way, 'B'))
                + b''.join(m.read(way + 288 + 36 * k, 12) for k in range(corners)).ljust(36, b'\0') + m.read(pace, 8) + struct.pack('<i', style) + m.read(look, 12) + struct.pack('<f', g(way + 316 + 36 * (corners - 1), 'f') if corners else -1.0))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        # A man thinks before his team does and sees what it published last; the lists below are read from the copy the team works on.
        kept = [(at_, m.read(team + at_, size)) for at_, size in ((46920, 44), (46860, 1), (41632, 44))]
        for at_, data in kept: m.write(team + at_, m.read(s.team[side] + at_, len(data)))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        past, me, touch = self.past(context, side), self.room + 128, m.read(s.ask(0x140A3E190, m.pointer(context + 224), 0) + 56, 4)
        for at_, data in kept: m.write(team + at_, data)
        for n in range(MEN):
            if not g(s.info + 5960 + MEN * side + n, 'B'): continue
            m.write(me, bytes(4) + struct.pack('<I', MEN * side + n) + bytes(48) + struct.pack('<Q', context))
            memory = struct.pack('<3i', 0, 0, 0) if name == 'real' else struct.pack('<3i', r.choice((0, 0, 0, 1, 2)), r.random() < 0.15, r.random() < 0.4)
            want = self.original(me, memory)
            blocks = [*given, touch + struct.pack('<i', n) + memory + past, bytes(len(want))]
            out = call(self.port, b'run_past', blocks)[13]
            if out == want: self.calls[self.WORK].append([(b, want if k == 13 else b) for k, b in enumerate(blocks)])
            about = side, n, 'kept', *struct.unpack('<3i', memory), 'flags', g(s.team[side] + 648 + 64 * n, 'B'), 'holder', s.whom(HOLDER, context, 0), 'next', g(m.pointer(context + 24) + 149564, 'I'), 'stage', struct.unpack_from('<i', want)[0]
            for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
            for what, k in self.TALLIES: self.seen[f"  {name} {what}: {struct.unpack_from('<i', want, k)[0]}"] += 1


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=RunPastCheck))
