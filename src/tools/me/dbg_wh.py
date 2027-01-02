#!/usr/bin/env python3
"""How a man goes to his place, with the wait before the offside line (walk_to_place.h with hold_before_line.h), against the original in a recorded match: in every frame asked for each of the men.

usage: walk_hold_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
Walking alone, with more changed at random, is the work of walk_live.py; there the wait is left out, because it needs to know what the team reads when it chooses its runs. Left out on both sides: the way
around other men (ME-D4) and the way back into the field after a corner. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from delay_live import CLEARS, ORDERS, main
from follow_live import SECONDS, VIEW_MANNER
from run_past_live import RunPastCheck
from shape_live import MEN, NOBODY, call
from walk_live import KEEP_WAY, MANNER, NOT_YET, PLACE, STEPS, WAITS, WAY

BEHAVIOUR = 1600
TR, HK = [], []
ANSWER = (('place', 0, 12, '3f'), ('way', 12, 52, 'i9f'), ('pace', 52, 56, 'i'), ('action', 56, 60, 'i'), ('along the line', 60, 64, 'i'), ('drops off', 64, 68, 'i'), ('joins', 68, 72, 'i'))


class WalkHoldCheck(RunPastCheck):
    WORK, ANSWER, LEFT_OUT = 'walk_and_hold', ANSWER, NOT_YET
    TALLIES = (('corners', 12), ('pace', 52), ('action', 56), ('along the line', 60), ('drops off', 64), ('joins', 68))

    def __init__(self, play, *more) -> None:
        super().__init__(play, *more)
        self.runner = self.held = self.methods = 0
        def keep() -> None: self.runner = play.m.pointer(play.m.reg('rdx') + 64)
        play.stop_at(VIEW_MANNER, keep)
        def learn() -> None: self.methods = play.m.pointer(play.m.reg('rcx'))
        play.stop_at(STEPS['go'], learn)

    def begin(self) -> None:
        super().begin()
        self.m.on(WAITS, lambda e: setattr(self, 'held', self.held + bool(self.asking)))
        self.m.mu.ctl_flush_tb()

    def original(self, me: int, joined: int) -> bytes:
        m, s, g, ask, at = self.m, self.s, self.s.get, self.s.ask, self.man
        target, pace, way = self.values, self.values + 16, self.orders + 2268
        m.write(at, struct.pack('<Q', self.methods) + bytes(BEHAVIOUR - 8)), m.write(self.orders, bytes(ORDERS)), m.write(self.values, bytes(256)), m.write(at + 1460, bytes([joined])), m.write(pace, struct.pack('<2i', 0, 2))
        self.asking = True
        TR.clear()
        if not HK:
            import unicorn
            from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_EAX
            def hook(mu, a, size, data):
                TR.append('%x' % (a & 0xffffff))
                if a == 0x1409514aa or a == 0x14095156e or (a & 0xfff) in (0x49a, 0x56e): TR.append('(%r %r)' % (struct.unpack('<f', mu.reg_read(UC_X86_REG_XMM0).to_bytes(16, 'little')[:4])[0], mu.reg_read(UC_X86_REG_EAX)))
            HK.append(m.mu.hook_add(unicorn.UC_HOOK_BLOCK, hook, None, 0x140957680, 0x140958600)); m.mu.ctl_flush_tb()
        ask(CLEARS, way), ask(PLACE, at, target, me, self.orders), ask(WAY, at, me, self.orders, target), ask(KEEP_WAY, at + 48, way)
        ask(MANNER, at, me, self.orders, target, pace, pace + 4)
        self.asking = False
        corners = g(way + 1012, 'B')
        return m.read(target, 12) + struct.pack('<i', corners) + b''.join(m.read(way + 288 + 36 * k, 12) for k in range(corners)).ljust(36, b'\0') + m.read(pace, 8) + struct.pack('<3i', *(g(at + n, 'B') for n in (1504, 1481, 1460)))

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        if not self.runner or not self.methods: return
        kept = [(at_, m.read(team + at_, size)) for at_, size in ((46920, 44), (46860, 1), (41632, 44))]      # as in run_past_live.py
        for at_, data in kept: m.write(team + at_, m.read(s.team[side] + at_, len(data)))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        for at_, data in kept: m.write(team + at_, data)
        own, kept_block = s.team[side], m.pointer(context + 24)
        told = struct.pack('<6i', g(kept_block + 72 + 20 * (1 - side), 'i'), g(own + 46860, 'B') != 0, g(own + 320, 'B') == 2, g(own + 42352, 'B') != 0, g(own + 46839, 'B') != 0, min(g(own + 47312, 'I'), NOBODY))
        me, touch = self.room + 128, m.read(s.ask(0x140A3E190, m.pointer(context + 224), 0) + 56, 4)
        for n in range(MEN):
            p = MEN * side + n
            if not g(s.info + 5960 + p, 'B'): continue
            m.write(me, bytes(4) + struct.pack('<I', p) + m.read(s.team[side] + 3144 + 16132 + 12 * n, 12) + bytes(36) + struct.pack('<2Q', context, self.runner))
            joined, before = int(r.random() < 0.5), self.held
            want, frames = self.original(me, joined), []
            self.seen[f'  {name} asked whether he holds back: {self.held - before}'] += 1
            for pace in (1, 2, 3, 4):
                m.write(self.values, want[:12] + struct.pack('<5i', 0, pace, 0, 2, 0))
                frames.append(s.ask(SECONDS, self.runner, s.data[p], self.values, self.values + 16, self.values + 20, self.values + 24, 0, 0, 1, 0) & 0xFFFFFFFF)
            blocks = [*given, touch + struct.pack('<2i4I', n, joined, *frames) + told, bytes(len(want))]
            out = call(self.port, b'walk_and_hold', blocks)[13]
            if out == want: self.calls[self.WORK].append([(b, want if k == 13 else b) for k, b in enumerate(blocks)])
            if out[60:64] != want[60:64]:
                print('DBG', side, n, ' '.join(TR), 'from', g(s.data[p] + 1372, '3f'), 'want', struct.unpack('<3f', want[:12]), 'port', struct.unpack('<3f', out[:12]), struct.unpack('<9f', out[16:52]), 'ball', g(s.ball + 0, '3f'))
            about = side, n, 'joined', joined, 'from', *('%.2f' % v for v in g(s.data[p] + 1372, '3f'))
            for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
            for what, k in self.TALLIES: self.seen[f"  {name} {what}: {struct.unpack_from('<i', want, k)[0]}"] += 1


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=WalkHoldCheck))
