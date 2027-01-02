#!/usr/bin/env python3
"""How a man goes with the opponent whom he looks after (follow_opponent.h) against the original in a recorded match: each time a team thinks, all of its men are asked what they would do in that work.

usage: follow_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [the options of delay_live.py]
Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP

from delay_live import CLEARS, OBJECT, ORDERS, DelayCheck, main
from shape_live import MEN, NOBODY

METHODS, PLACE, WAY, MANNER, ACTION, PACE, EARLY, LOOKS, STYLE = 0x142630490, 0x14096C9F0, 0x14096CAB0, 0x14096DFC0, 0x14096C3D0, 0x14096CC90, 0x14096DAF0, 0x14096BD40, 0x14096C750
VIEW_MANNER, SECONDS = 0x14095EB10, 0x140678950         # somebody's view of the match holds what the second one asks
COVERS_TOO = 0x14096DDA0                                # whether his pace is at least that of a man who covers somebody: not in the port yet, so here nobody does
ATTACK_LOOK = 0x14069DF70                               # where he looks when he goes with the attack: not in the port yet, so it is not compared then


class FollowCheck(DelayCheck):
    WORK = 'follow_opponent'
    ANSWER = (('place', 0, 12, '3f'), ('corner', 12, 32, 'ifffi'), ('early', 32, 36, 'i'), ('pace', 36, 40, 'i'), ('action', 40, 44, 'i'), ('style', 44, 48, 'i'), ('look', 48, 60, '3f'))
    TALLIES = (('corners', 12), ('bends', 28), ('early', 32), ('pace', 36), ('action', 40), ('style', 44))

    def __init__(self, play, *more) -> None:
        super().__init__(play, *more)
        self.runner = 0
        def keep() -> None: self.runner = play.m.pointer(play.m.reg('rdx') + 64)
        play.stop_at(VIEW_MANNER, keep)

    def begin(self) -> None:
        super().begin()
        m = self.m
        def nobody(e) -> None:
            if not self.asking: return
            sp = m.reg('rsp')
            self.seen['left out: the pace of a man who covers somebody'] += 1
            m.reg('rax', 0), m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
        m.on(COVERS_TOO, nobody)
        def with_attack(e) -> None: self.with_attack = self.with_attack or self.asking
        m.on(ATTACK_LOOK, with_attack)
        m.mu.ctl_flush_tb()

    def defence(self, context: int, side: int, touch: int) -> None:
        super().defence(context, side, touch)
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        team, other, kept, first, second = s.team[side], s.team[1 - side], m.pointer(context + 24), MEN * side, MEN * (1 - side)
        put(team + 1772, 'i', r.choice((0, 1, 3))), put(kept + 104 + 4 * side, 'i', r.choice((0, 1, 2, 2)))
        put(team + 36360 + 5, 'B', r.choice((0, 1)))
        for n in range(MEN):
            put(team + 46920 + 4 * n, 'i', r.choice((48, 48, 48, 48, 43, 36)))
            x, _, z = g(team + 620 + 64 * n, '3f')
            put(team + 636 + 64 * n, '3f', x + r.gauss(0, 8), 0, z + r.gauss(0, 8))
            if r.random() < 0.4: put(team + 632 + 64 * n, 'i', 50)
            put(team + 47156 + 4 * n, 'f', r.choice((0, 50, 65, 80, 100))), put(team + 47300 + n, 'B', r.random() < 0.5), put(team + 1555 + n, 'B', r.random() < 0.3)
            whom = g(team + 1368 + 4 * n, 'I')
            if r.random() < 0.5 and whom < 22:                                   # near to his opponent, and sent to his side
                there = [v + r.gauss(0, 4) * (k != 1) for k, v in enumerate(g(s.data[whom] + 1372, '3f'))]
                put(s.data[first + n] + 1372, '3f', *(v + r.gauss(0, 4) * (k != 1) for k, v in enumerate(there))), put(team + 620 + 64 * n, '3f', *there)
        for p in range(22):
            put(s.data[p] + 1544, 'i', r.choice((8, 8, 1, 2, 3))), put(s.live[p] + 39, 'B', r.randrange(40, 100))
            if r.random() < 0.3: put(s.data[p] + 1456, 'i', r.choice((1, 2, 3, 4, 5)))
        for n in range(MEN):
            if r.random() < 0.15: put(other + 41632 + 4 * n, 'i', 43)

    def compare(self, name: str, *more) -> None:
        if name.endswith('look') and self.with_attack: self.seen['left out: the look of a man who goes with the attack'] += 1
        else: super().compare(name, *more)

    def kept_of(self, name: str, whom: int) -> bytes | None: return b'' if self.runner else None

    def beside(self, me: int, want: bytes) -> bytes:
        """The frames that he would need to there with each of the four paces."""
        m, s, values = self.m, self.s, self.values
        frames = []
        for pace in (1, 2, 3, 4):
            m.write(values, want[:12] + struct.pack('<5i', 0, pace, 0, 2, 0))
            frames.append(s.ask(SECONDS, self.runner, s.data[s.get(me + 4, 'i')], values, values + 16, values + 20, values + 24, 0, 0, 1, 0) & 0xFFFFFFFF)
        return struct.pack('<4I', *frames)

    def original(self, me: int, memory: bytes) -> bytes:
        m, s, g, ask, at, values = self.m, self.s, self.s.get, self.s.ask, self.object, self.values
        m.write(at, struct.pack('<Q', METHODS) + bytes(OBJECT - 8)), m.write(self.orders, bytes(ORDERS)), m.write(values, bytes(256)), m.write(me + 64, struct.pack('<Q', self.runner))
        target, pace, action, look, way = values, values + 16, values + 20, values + 32, self.orders + 2268
        self.asking, self.with_attack = True, False
        ask(CLEARS, way), ask(PLACE, at, target, me, self.orders), m.write(pace, struct.pack('<2i', 3, 3))
        ask(WAY, at, me, self.orders, target)
        early = ask(EARLY, at, me, self.orders, target) & 0xFF
        if not ask(MANNER, at, me, self.orders, target, pace, action) & 0xFF: m.write(pace, struct.pack('<2I', ask(PACE, at, me, self.orders, target) & 0xFFFFFFFF, ask(ACTION, at, me, self.orders, target) & 0xFFFFFFFF))
        ask(LOOKS, at, me, target, look)
        style = ask(STYLE, at, me, target, *g(pace, '2i')) & 0xFFFFFFFF
        self.asking = False
        corners = g(way + 1012, 'B')
        return (m.read(target, 12) + struct.pack('<i', corners) + (m.read(way + 288 + 36, 12) if corners > 1 else bytes(12)) + struct.pack('<2i', g(way, 'B'), early) + m.read(pace, 8) + struct.pack('<i', style) + m.read(look, 12))


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=FollowCheck))
