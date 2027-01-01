#!/usr/bin/env python3
"""How a man goes to his place in the shape (walk_sight.h) against the original in a recorded match: each time one of its steps is asked, the port answers, too.

usage: walk_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [steps=<names, comma separated>]
made_up=n: at each of them also n times with the situation around the man changed at random. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import collections
import ctypes
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP, UC_X86_REG_XMM2

from shape_live import MEN, NOBODY, SHAPE, Play, Situation, call, f32, pick_height
from command_check import MatchFrames
import port_check

# name of the port's step: the original's function; all take the behaviour's view (player at +4) and the place, `spared` the pace as the third
STEPS = {'holding': 0x1409589F0, 'spared': 0x1405C0B90, 'go': 0x14095E890}
# The whole of going to his place, in the original's own steps: where to, the way, how. They take the behaviour, its view and its orders
PLACE, WAY, KEEP_WAY, MANNER, JOINING = 0x140956C30, 0x140957630, 0x140414640, 0x14095EB10, 0x140958D00
# What is not in the port yet: a way around others, the way back from a corner. Answered with no in the made-up situations
NOT_YET = 0x140518CD0, 0x14095A770
WAITS = 0x140592120                                                             # whoever would run offside holds back: not in the port either, but counted
STYLE = 0x140A64030
CONDITION = 0x140A58550
# The single rules: they change a pace, which the original keeps in memory. The number: their last argument
RULES = {'start': (0x1405C0630, 0), 'hold_back': (0x1405BCED0, 0), 'hold_back_with_ball': (0x1405BD220, 0), 'until_ball_arrives': (0x1405BD6D0, 0), 'in_time': (0x1405BDCA0, 0), 'walk_forwards': (0x140954960, 0),
         'run_to_side': (0x140954470, 0), 'go_with_ball': (0x1409510D0, 0), 'keep_last_line': (0x140950E20, 0), 'keep_last_line_always': (0x140950E20, 1), 'let_line_wait': (0x140952E10, 0),
         'drop_behind_ball': (0x140954CB0, 0), 'trust_cover': (0x1409533A0, 0), 'trust_cover_in_hands': (0x1409533A0, 1), 'close_strip': (0x140953060, 0), 'stay_near_defence': (0x140954B30, 0),
         'leave_midfield': (0x140954E20, 0), 'by_first_at_ball': (0x140953BF0, 0), 'mind_offside': (0x1405BC950, 0), 'drop_with_last': (0x140951B10, 0), 'push_up_together': (0x140951DD0, 0),
         'follow_up': (0x140952BF0, 0)}


class Walks(Situation):
    def __init__(self, m: MatchFrames) -> None:
        super().__init__(m)
        self.stats = [m.call(0x140A489F0, self.registry, p).rax for p in range(22)]
        file = m.pointer(m.pointer(m.pointer(m.pointer(port_check.TUNING)) + 8 * 183) + 8)
        self.section = m.read(file + 8, 864)

    def walk(self, context: int, side: int) -> bytes:
        m, g, ask, team, info = self.m, self.get, self.ask, self.team[side], self.info
        kept, first, touch = m.pointer(context + 24), MEN * side, ask(0x140A3E190, m.pointer(context + 224), 0)
        up, receiver, keeper = g(team + 596, 'b'), g(kept + 149564, 'i'), self.whom(0x140A62690, context, side)
        ask(0x14044E020, kept + 149568, receiver & 0xFFFFFFFF)
        receiver_to_ball = self.xmm0
        m.write(self.buffer, struct.pack('<i', keeper))
        kicks_out = keeper < 22 and g(self.action[keeper] + 1, 'B') == 65
        in_box = lambda x, _, z: abs(x) > g(self.pitch + 24, 'f') and abs(z) < g(self.pitch + 28, 'f') and not up * x > 0   # the own penalty area, 0x140A72E70
        has_it = keeper < 22 and (0 < ask(0x140A53F90, context, self.buffer) & 0xFF < 128 or g(kept + 155676, 'i') == keeper and in_box(*g(self.data[keeper] + 1372, '3f')))
        strip = ask(0x140A7B2C0, kept + 152440, side, 0)
        holder, action = self.whom(0x140A627E0, context, 0), lambda p: self.action[p]
        about_to_pass = holder < 22 and g(action(holder) + 1, 'B') in (27, 28, 66) and g(action(holder) + 28, 'H') > g(action(holder) + 26, 'H')
        nearest = g(team + 120, 'I')
        given = [struct.pack('<4i2f14i', g(info + 4512, 'i'), g(info + 4508, 'i'), g(touch, 'i'), g(touch + 28, 'i'), g(kept + 149572 + 88 * side, 'f'), receiver_to_ball, g(kept + 72 + 20 * (1 - side), 'i'), g(team + 46860, 'B') != 0,
                             g(team + 320, 'B') == 2, g(team + 42352, 'B') != 0, g(team + 46839, 'B') != 0, min(g(team + 47312, 'I'), NOBODY), kicks_out, has_it, about_to_pass,
                             min(g(self.stats[holder] + 28, 'I'), NOBODY) if holder < 22 and g(action(holder) + 1, 'B') == 66 else NOBODY, nearest < 22 and ask(0x140A6E050, g(action(nearest) + 1, 'B')) & 0xFF,
                             *(ask(0x140A50250, context, side, n) & 0xFFFFFFFF for n in range(3)))]
        at_ball, messages, now, idea = self.whom(0x1405969B0, context, side), m.pointer(context + 224), g(info + 4504, 'i'), g(team + 36072, 'H')
        if at_ball < 22: ask(0x14044E020, kept + 149568, at_ball)
        given.append(struct.pack('<if', at_ball, self.xmm0 if at_ball < 22 else 0))
        played = ask(0x140A3E190, messages, int(self.whom(0x140A62EA0, context, g(touch + 4, 'Q')) == holder))
        given.append(struct.pack('<3f6i', *(v * 0.0625 for v in g(played + 80, '3h')), abs(now - g(played + 16, 'i')), keeper, self.whom(0x140A62690, context, 1 - side), ask(0x140A3E840, messages, 0) & 0xFFFFFFFF, now - g(team + 47296, 'i'), idea))
        given += [m.read(self.team[1 - side] + 1368, 44), m.read(strip, 33)]
        for i in range(MEN):
            p, told, record = first + i, team + 620 + 64 * i, team + 41676 + 52 * i
            given.append(struct.pack('<f3f8i3fi', g(team + 548 + 4 * i, 'f'), *g(told, '3f'), g(team + 46920 + 4 * i, 'i'), *(g(told + n, 'B') != 0 for n in (48, 56)), g(told + 60, 'i') == 1, g(told + 51, 'B') != 0,
                                     g(record + 12 * ((g(record + 48, 'i') - 1) % 4), 'i'), g(team + 47300 + i, 'B') != 0, ask(0x140A534A0, context, p) & 0xFF, *g(self.data[p] + 1516, '3f'), ask(0x140A75BE0, self.data[p]) & 0xFFFFFFFF))
            given.append(struct.pack('<9i', g(told + 36, 'i') == 1, g(team + 35612 + 4 * i, 'i'), *(g(team + n + i, 'B') != 0 for n in (36124, 36164, 35959, 35893, 35840)),
                                     (ask(0x140A63360, context, p, 0) | ask(0x140A63500, context, p, 0)) & 0xFF, min(g(team + 35904 + 4 * i, 'I'), NOBODY)))
        for p in range(22):
            d = self.data[p]
            given += [struct.pack('<7i', g(action(p) + 1, 'B'), ask(0x140A58320, self.stats[p]) & 0xFF, g(d + 1488, 'i'), *((g(action(p) + 8, 'I') >> n & 1) for n in (2, 13)), g(d + 4, 'B'), g(d + 3, 'B')), m.read(d + 24, 240), m.read(ask(0x140A76240, d), 12)]
        return b''.join(given)

    def view(self, context: int) -> bytes:
        """The players as view_port.cpp takes them."""
        m, kept = self.m, m_pointer(self.m, context)
        given = [m.read(d + 1372, 12) + m.read(d + 1396, 12) + m.read(self.stats[p] + 4796, 12) + m.read(d + 1364, 4) + m.read(d + 1456, 4) + bytes([self.get(self.info + 5960 + p, 'B') != 0, 0, 0, self.get(self.stats[p] + 4775, 'B')]) for p, d in enumerate(self.data)]
        return b''.join(given) + b''.join(m.read(kept + 142924 + 200 * p, 176) for p in range(22)) + m.read(kept + 147324, 1936) + bytes(40)

    def kept(self, context: int) -> bytes:
        """KeptDistances."""
        kept = m_pointer(self.m, context)
        def listed(at: int) -> list[float]:
            by = dict(struct.iter_unpack('<if', self.m.read(kept + at, 176)))
            return [by.get(p, 1e6) for p in range(22)]
        values = listed(149260) + list(self.get(kept + 149460, '22f'))
        for n, at in enumerate((141548, 142036)): values += listed(at) + listed(at + 200) + list(self.get(kept + at + 400, '22f')) + [self.get(kept + 141532 + 8 * n, 'f'), self.get(kept + 141524 + 4 * n, 'f')]
        return struct.pack('<180fi', *values, 1)


def m_pointer(m: MatchFrames, context: int) -> int: return m.pointer(context + 24)


class WalkCheck:
    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int, steps: list[str]) -> None:
        self.play, self.port, self.prints, self.made_up, self.m, self.s, self.r = play, port, prints, made_up, play.m, None, random.Random(seed)
        self.seen: collections.Counter = collections.Counter()
        self.condition: dict[int, int] = {}
        self.given, self.making, self.joined, self.no_waiting = None, False, 0, False
        for name in steps: play.stop_at(STEPS[name], lambda name=name: self.compare(name))

    def begin(self) -> None:
        m = self.m
        self.s = s = Walks(m)
        if self.made_up:                                                         # his condition is kept under a check sum
            def answer(e) -> None:                                               # but only for the made-up situations
                if not self.making: return
                leave(self.condition[m.reg('rcx')])
            def leave(result: int) -> None:
                sp = m.reg('rsp')
                m.reg('rax', result), m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
            m.on(CONDITION, answer)
            m.on(STYLE, lambda e: self.making and leave(self.styles >> (m.reg('rdx') & 31) & 1))
            for at in NOT_YET: m.on(at, lambda e: self.making and leave(0))
            m.on(WAITS, lambda e: self.no_waiting and leave(0))
            m.mu.ctl_flush_tb()
        self.at, self.pace = (m.synthetic(n, 64) for n in ('place', 'pace'))
        for at in (self.at, self.pace): m.define(at, bytes(64), 'asked', 'asked')

    def change(self, view: int, context: int, me: int, side: int) -> list[float]:
        """The situation around a man: where the others are, the ball, the lines, and everything that his pace depends on. Returns where he is to go."""
        m, s, r = self.m, self.s, self.r
        put = lambda at, form, *v: m.write(at, struct.pack('<' + form, *v))
        kept, team, info = m.pointer(context + 24), s.team[side], s.info
        up, man, other = s.get(team + 596, 'b'), me % MEN, MEN * (1 - side)
        line, half = s.get(s.pitch, '2f')
        place = [r.uniform(-line, line), 0.0, r.uniform(-half, half)]
        if r.random() < 0.3: place[0] = up * r.uniform(-line, 0)
        put(s.data[me] + 1372, '3f', *place)
        about = lambda at, far: [f32(at[0] + r.uniform(-far, far)), 0.0, f32(at[2] + r.uniform(-far, far))]
        target = about(place, r.choice((1, 4, 10, 20, 40)))
        if r.random() < 0.4: target[r.choice((0, 2))] = f32(place[r.choice((0, 2))] + r.uniform(-3, 3))
        for p in range(22):
            if p != me and r.random() < 0.5: put(s.data[p] + 1372, '3f', *about(r.choice((place, target)), r.choice((6, 15, 30))))
            put(s.data[p] + 1364, 'f', r.uniform(0, 359))
            put(s.stats[p] + 4772, 'B', r.randrange(5))
            put(s.data[p] + 1488, 'i', r.choice((0, 5, 54, 58)))
            put(s.live[p] + 21, 'B', r.randrange(40, 100)), put(s.live[p] + 64, 'I', r.choice((0, 0, 1 << 23)))
            self.condition[s.stats[p]] = r.randrange(10, 101)
        for first, often in ((MEN * side, 0.3), (other, 0.4)):                   # he is the last man of his team, or runs at the last men of the others
            if r.random() >= often: continue
            for p in range(first, first + MEN):
                if p != me: put(s.data[p] + 1372, 'f', place[0] + up * (-30 if first != other and p == first else 30 if p == first else r.uniform(-1, 15) if first != other else r.uniform(-15, 3)))
        ball = about(r.choice((place, target, [r.uniform(-line, line), 0, r.uniform(-half, half)])), r.choice((5, 20, 40)))
        real = about(ball, r.choice((0, 1, 5, 20)))
        put(kept + 149548, '3f', *ball), put(s.ask(0x140A57800, s.ball), '3f', real[0], pick_height(r), real[2])
        speed = r.choice((0.0, 3.0, 12.0, 30.0))
        put(s.ask(0x140A57720, s.ball), '3f', *(r.uniform(-speed, speed) for _ in range(3)))
        for t in (0, 1):
            lines = sorted((r.uniform(-line, line) for _ in range(4)), reverse=True)
            if r.random() < 0.6: lines[3] = place[0] + r.uniform(-4, 4)
            put(kept + 56 + 20 * t, '4fi', *lines, r.choice((NOBODY, *range(MEN * t, MEN * t + MEN))))
            put(kept + 149572 + 88 * t, 'f', r.uniform(0, 150))
        for ranks in (141548, 141748, 142036, 142236):                           # who is how near to the goals and their lines
            order = list(range(MEN * side, MEN * side + MEN))
            r.shuffle(order)
            far = sorted(r.uniform(0, 105) for _ in range(MEN))
            for rank, p in enumerate(order): put(kept + ranks + 8 * (rank + MEN * side), 'if', p, far[rank]), put(kept + ranks + 178 + p, 'B', rank)
        for n, d in enumerate((s.data[me], *s.data[other:other + MEN])): put(kept + 142924 + 200 * me + 88 * side + 4, 'f', r.uniform(0, 80))
        for at in (141524, 141528): put(kept + at, 'f', r.uniform(0, 359))
        put(kept + 155676, 'i', r.choice((NOBODY, NOBODY, r.randrange(22)))), put(kept + 149564, 'i', r.choice((NOBODY, r.randrange(22))))
        for k in range(MEN * 2): put(kept + 149568 + 8 * k + 4, 'f', r.uniform(0, 150))
        put(s.ask(0x140A7B2C0, kept + 152440, side, 0), '33B', *(r.randrange(30) for _ in range(33)))
        for n in range(4): put(kept + 154872 + 16 * side + 4 * n, 'i', r.choice((0, 3, 4, 6, 9, 15))), put(kept + 154936 + 16 * side + 4 * n, 'i', r.choice((me, NOBODY, NOBODY, r.randrange(22))))
        put(team + 597, 'B', r.random() < 0.35), put(team + 548 + 4 * man, 'f', r.choice((0.0, 1.0, r.random())))
        shape = team + 3144
        rows = [r.randrange(3) for _ in range(MEN)]
        for k in range(MEN):
            put(shape + 16312 + 4 * k, 'i', 0 if k == 0 else r.randrange(1, 10))
            for phase in (0, 1): put(shape + 31624 + 8 * (11 * phase + k), 'ib', rows[k] if phase == 0 else r.randrange(3), rows[:k].count(rows[k]))
            put(team + 1368 + 4 * k, 'i', r.choice((NOBODY, r.randrange(other, other + MEN)))), put(team + 47300 + k, 'B', r.random() < 0.5), put(team + 41632 + 4 * k, 'i', r.choice((0, 0, 58, 20)))
        for row in range(3): put(shape + 31504 + 20 * row, '4fB', up * r.uniform(-20, 40), up * r.uniform(-40, 20), r.uniform(0, 30), r.uniform(-30, 0), rows.count(row))
        put(shape + 32088, '2f', up * r.uniform(-45, 20), up * r.uniform(-30, 40)), put(shape + 31824, 'f', r.uniform(0, 100))
        put(shape + 33016, 'i', r.choice((NOBODY, me))), put(shape + 33076, '2i', r.choice((NOBODY, NOBODY, me)), r.choice((NOBODY, NOBODY, me)))
        for at, often in ((46859, .3), (46860, .1), (46864, .5), (47266, .3), (47267, .3), (49450, .6)): put(team + at, 'B', r.random() < often)
        put(team + 47268, 'B', r.randrange(5))
        # What only the place, the way and the manner ask
        self.styles = r.getrandbits(20)
        told = team + 620 + 64 * man
        put(view + 8, '3f', *target), put(shape + 16132 + 12 * man, '3f', *target), put(told, '3f', *about(target, 10)), put(team + 46920 + 4 * man, 'i', r.choice((0, 0, 0, 0, 5, 32, 36, 43, 48, 48)))
        for at, often in ((48, .2), (50, 0), (51, .1), (56, 0 if s.get(team + 46920 + 4 * man, 'i') == 32 else .2)): put(told + at, 'B', r.random() < often)
        put(told + 60, 'i', r.choice((0, 0, 0, 1)))
        record = team + 41676 + 52 * man
        slot, now = s.get(record + 48, 'i'), s.get(info + 4504, 'i')
        put(record + 12 * ((slot - 1) % 4), 'i', r.choice((0, *range(29, 46)))), put(record + 12 * slot, '3i', r.choice((0, 5, 34, 58)), now - r.choice((0, 10, 60, 120, 200)), now)
        put(team + 320, 'B', r.choice((0, 0, 0, 0, 1, 2))), put(team + 42352, 'B', r.random() < .1), put(team + 46839, 'B', r.random() < .3), put(team + 47312, 'i', r.choice((NOBODY, r.randrange(other, other + MEN))))
        for k in range(MEN):
            put(team + 35304 + 4 * k, 'i', r.random() < .2), put(team + 35612 + 4 * k, 'i', r.random() < .1)
            if r.random() < .15: put(team + 41632 + 4 * k, 'i', r.choice((5, 34, 53, 58, 14)))
        for p in range(22):
            put(s.action[p] + 1, 'B', r.choice((2, 2, 3, 3, 27, 28, 66, 1))), put(s.action[p] + 26, '2H', *r.choice(((5, 9), (9, 5), (3, 0))))
            put(s.stats[p] + 28, 'i', r.choice((NOBODY, me, r.randrange(22))))
            put(s.data[p] + 1516, '3f', *(ball if r.random() < .7 else about(place, 20)))
            put(s.listed[p] + 220, '3i', *(r.randrange(3) for _ in range(3)))
        ranks = list(range(MEN * side, MEN * side + MEN))                        # who is how near to the ball
        far = {p: r.uniform(0, 1600) if r.random() < .6 else r.uniform(0, 150) for p in range(22)}
        for t in (0, 1):
            order = sorted(range(MEN * t, MEN * t + MEN), key=far.get)
            for rank, p in enumerate(order): put(kept + 149260 + 88 * t + 8 * rank, 'if', p, far[p]), put(kept + 149438 + p, 'B', rank)
        for p in range(22):
            put(kept + 149460 + 4 * p, 'f', r.uniform(0, 359))
            for at in (141948, 142436): put(kept + at + 4 * p, 'f', r.uniform(0, 359))
            put(kept + 147324 + 88 * p + 4 * me, 'f', r.uniform(0, 359))
        # What only the pace of one who joins the attack asks
        put(told + 36, 'i', r.choice((0, 0, 0, 1))), put(team + 35612 + 4 * man, 'i', r.choice((0, 0, 1, 2))), put(team + 36072, 'H', r.choice((0, 5, 11, 15))), put(team + 35904 + 4 * man, 'i', r.choice((NOBODY, r.randrange(other, other + MEN))))
        for at, often in ((36124, .2), (36164, .1), (35959, .1), (35893, .1), (35840, .8)): put(team + at + man, 'B', r.random() < often)
        put(team + 47296, 'i', now - r.choice((20, 100, 400, 4000)))
        for k in range(MEN): put(s.team[1 - side] + 1368 + 4 * k, 'i', r.choice((NOBODY, NOBODY, me, r.randrange(MEN * side, MEN * side + MEN))))
        for n, frames in ((0, (5, 15, 60, 400)), (1, (30, 100, 300))):
            one = s.ask(0x140A3E190, m.pointer(context + 224), n)
            put(one + 16, 'i', now - r.choice(frames)), put(one + 80, '3h', int(16 * r.uniform(-line, line)), 0, int(16 * r.uniform(-half, half)))
            put(one, 'i', r.choice((1, 3, 5, 9, 14)))
        messages = m.pointer(context + 224)
        holds = messages + 6408 + 800 * (s.get(messages + 12812, 'i') % 8)
        put(messages + 12808, 'i', max(1, s.get(messages + 12808, 'i'))), put(holds, 'i', 1), put(holds + 20, 'i', r.choice((20, 70, 150, 300)))
        for p in range(22):
            if r.random() < .5: put(s.data[p] + 1396, '3f', r.uniform(-.16, .16), 0, r.uniform(-.16, .16)), put(s.data[p] + 8, '3f', *about(place, 30))
            if p != me: put(kept + 142924 + 200 * p + 8 * (s.get(kept + 142924 + 200 * p + 178 + me, 'B') + MEN * side) + 4, 'f', r.choice((10, 30, 50)))
        if r.random() < .3: put(s.ball + 10519, 'B', 1), put(team + 19412, '11i', *(0,) * MEN), put(s.team[1 - side] + 19412, '11i', *(0,) * MEN)
        if r.random() < .6: put(team + 120, 'i', r.randrange(MEN * side, MEN * side + MEN))
        put(s.team[1 - side] + 120, 'i', r.choice((NOBODY, r.randrange(other, other + MEN))))
        touch = s.ask(0x140A3E190, m.pointer(context + 224), 0)
        put(touch, 'i', r.randrange(6)), put(touch + 28, 'i', r.choice((0, 3))), put(touch + 16, 'i', s.get(info + 4504, 'i') - r.choice((5, 30, 60, 400)))
        put(info + 4508, 'i', r.choice((100, 200, 2000))), put(info + 4512, 'i', r.choice((100, 200, 2000)))
        return target

    def compare(self, step: str) -> None:
        m, play = self.m, self.play
        if self.s is None: play.at_rest(self.begin)
        s, view, pace = self.s, m.reg('rcx'), m.reg('r8') & 0xFFFFFFFF
        behaviour, orders = (view, m.reg('r8')) if step == 'go' else (0, 0)
        if behaviour: view, pace = m.reg('rdx'), 0
        target = struct.unpack('<3f', m.read(view + 8 if behaviour else m.reg('rdx'), 12))
        me = s.get(view + 4, 'i')
        context, side = m.pointer(view + 56), int(me >= MEN)
        kept = m.pointer(context + 24)
        touch = play.at_rest(lambda: s.ask(0x140A3E190, m.pointer(context + 224), 0))
        regions = [(s.team[0], 49600), (s.team[1], 49600), (kept, 160000), (s.ball, 10600), (s.info, 6400), (m.pointer(context + 224), 13000), *((d, 1600) for d in s.data), *((x, 80) for x in s.live), *((x, 4800) for x in s.stats), *((x, 32) for x in s.action), *((x, 256) for x in s.listed), (view, 64),
                   *(((behaviour, 1600), (orders, 4096)) if behaviour else ())]
        function = STEPS[step]
        for _ in range(self.made_up):
            saved = [(at, m.read(at, size)) for at, size in regions]
            self.given, self.making = None, True
            def once() -> None:
                to = self.change(view, context, me, side)
                m.write(self.at, struct.pack('<3f', *to))
                chosen = self.r.randrange(5)
                self.one(step + ', made up', view, context, me, side, to, chosen, (lambda: self.go(behaviour, view, orders)) if behaviour else lambda: s.ask(function, view, self.at, chosen) & 0xFFFFFFFF)
                if step == 'holding':
                    for name in RULES: self.one(name + ', alone', view, context, me, side, to, before := self.r.randrange(1, 5), lambda: self.rule(name, view, before))
            play.at_rest(once)
            for at, old in saved: m.write(at, old)
            self.given, self.making = None, False
        play.at_rest(lambda: self.one(step, view, context, me, side, list(target), pace, (lambda: self.go(behaviour, view, orders)) if behaviour else lambda: (m.write(self.at, struct.pack('<3f', *target)), s.ask(function, view, self.at, pace) & 0xFFFFFFFF)[1]))

    def go(self, behaviour: int, view: int, orders: int) -> tuple:
        """Where to, the corners of the way, pace and action, along the line, drops off, joins the attack."""
        m, s = self.m, self.s
        before = [(at, m.read(at, size)) for at, size in ((behaviour, 1600), (orders, 4096))]
        if self.making: m.write(behaviour + 1460, bytes([self.styles & 1]))
        self.joined = s.get(behaviour + 1460, 'B')
        m.write(orders + 2268, bytes(1016))
        s.ask(PLACE, behaviour, self.at, view, orders)
        s.ask(WAY, behaviour, view, orders, self.at)
        s.ask(KEEP_WAY, behaviour + 48, orders + 2268)
        self.joining = s.ask(JOINING, view, self.at, behaviour + 1461, behaviour + 1462, behaviour + 48, 0) & 0xFFFFFFFF
        m.write(self.pace, struct.pack('<2i', 0, 2))
        s.ask(MANNER, behaviour, view, orders, self.at, self.pace, self.pace + 4)
        way = orders + 2268
        count = s.get(way + 1012, 'B')
        corners = [m.read(way + 288 + 36 * k, 12) for k in range(count)]
        answer = (*s.get(self.at, '3f'), count, *(x for c in corners for x in struct.unpack('<3f', c)), *s.get(self.pace, '2i'), *(s.get(behaviour + n, 'B') for n in (1504, 1481, 1460)))
        for at, old in before: m.write(at, old)
        return answer

    def rule(self, name: str, view: int, pace: int) -> int:
        m, s, (function, last) = self.m, self.s, RULES[name]
        m.write(self.pace, struct.pack('<i', pace))
        if name == 'start': return s.ask(function, view, self.at) & 0xFFFFFFFF
        s.ask(function, view, *((self.pace, self.at) if name == 'mind_offside' else (self.at, self.pace)), last)
        return s.get(self.pace, 'I')

    def one(self, name: str, view: int, context: int, me: int, side: int, target: list[float], pace: int, run) -> None:
        m, s, step = self.m, self.s, name.split(',')[0]
        given, rest, frames = self.given or (s.sight(context, side, 0, 0.0, 0.0, 0.0, 0.0, 0), (s.walk(context, side), s.view(context), s.kept(context)), [])
        if step == 'go': want, target, pace = (went := run()), list(went[:3]), self.joining
        if not frames and step in ('holding', 'go'):
            m.write(self.at, struct.pack('<3f', *target))
            for with_pace in (1, 2, 3, 4):
                m.write(self.pace, struct.pack('<4i', with_pace, 0, 2, 0))
                frames.append(s.ask(0x140678950, m.pointer(view + 64), s.data[me], self.at, self.pace, self.pace + 4, self.pace + 8, 0, 0, 1, 0) & 0xFFFFFFFF)
        if name.endswith('made up') or name.endswith('alone'): self.given = given, rest, frames   # the same for all that is asked about one situation
        if step != 'go': want = run()
        question = struct.pack('<i3fi5i', me % MEN, *target, pace, *(frames or (0, 0, 0, 0)), self.joined)
        out = call(self.port, b'walk', [step.encode(), given, s.section, m.read(s.team[side] + 3144, SHAPE), *rest, question, bytes(80)])
        got = struct.unpack_from('<I', out[8])[0]
        if step == 'go':
            count, *manner = struct.unpack_from('<i', out[8], 12)[0], *struct.unpack_from('<5i', out[8], 52)
            got = (*struct.unpack_from('<3f', out[8]), count, *struct.unpack_from('<%df' % (3 * count), out[8], 16), *manner)
        self.seen[name] += 1
        if step == 'go':
            joins = want[-1]
            self.seen[name, 'joins' if joins else 'holds the shape'] += 1
            self.seen[name, '%d corners' % want[3]] += 1
            self.seen[name, 'pace %d action %d' % want[-5:-3]] += 1
            for n, what in ((-3, 'along the line'), (-2, 'drops off')): self.seen[name, what] += want[n]
        elif step in STEPS: self.seen[name, 'answer %d' % want] += 1
        elif want != pace: self.seen[name, 'changes the pace'] += 1
        if got != want and step == 'go':
            self.no_waiting = True
            if run() == got:
                got = want
                self.seen[name, 'differs by the wait for the offside line, which is not in the port'] += 1
            self.no_waiting = False
        if got != want:
            self.seen[name, 'ANOTHER ANSWER'] += 1
            if self.prints > 0:
                self.prints -= 1
                print(name, 'joins' if step == 'go' and joins else '', "has ball" if s.get(s.team[side] + 597, "B") else "", "man", me, 'to', *('%.2f' % v for v in target), 'from pace', pace, 'the original', want, 'the port', got)


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    check = WalkCheck(play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1)), options.get('steps', ','.join(STEPS)).split(','))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key if isinstance(key, str) else ': '.join(key), count)
    return any('ANOTHER' in k[1] for k in check.seen if isinstance(k, tuple))


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
