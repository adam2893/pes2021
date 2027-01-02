#!/usr/bin/env python3
"""How a man waits until he can react (wait_to_react.h) against the original in a recorded match: each time a team thinks, its men are asked what they would do in that work, several frames in a row; and
wherever a man of the recorded match is at it himself, his own frame is compared.

usage: wait_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [men=<n>] [turns=<n>] [store=<file> [stored=<n>]]
The options are those of get_ball_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import ctypes
import math
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM2

from command_check import write_calls
from delay_live import DelayCheck
from get_ball_live import EXPECTED, PLAYERS, SINCE, WAY_END, GetBallCheck
from holder_live import nobody_at_a_pad
from shape_live import MEN, NOBODY, Play, call, f32

OBJECT_AT, SIZE, METHODS = 105808, 104, 0x142631A30
FRAME, RESET, WHERE, COVERED, RUN_BEFORE, NUMBER_TO_PLAYER = 0x1409CBF30, 0x140921B00, 0x1409CCFD0, 0x14062BF40, 0x140A3E7D0, 0x140A62EA0
# WaitMemory: name, where the original has it, how.
MEMORY = (('phase', 8, 'i'), ('began', 48, '3f'), ('action', 60, 'i'), ('pace', 64, 'i'), ('way', 68, 'f'), ('look', 72, '3f'), ('frames', 84, 'i'), ('facing', 88, 'f'), ('stepped', 92, 'f'), ('keeps eyes', 96, 'B'), ('slows in', 100, 'i'))
FORM = ''.join(form.replace('B', 'i') for _, _, form in MEMORY)
ANSWER = (('target', '3f'), ('looks_at', '3f'), ('pace asked', 'i'), ('action asked', 'i'))
TASKS = (0, 1, 50, 52, 53, 54, 57, 58, 60, 61, 34, 29)


def memory_of(his: bytes) -> bytes:
    values = []
    for _, at, form in MEMORY: values += struct.unpack_from('<' + form, his, at)
    return struct.pack('<' + FORM, *values)


class WaitCheck(GetBallCheck):
    WORK = 'wait_to_react'

    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int, men: int = 4, turns: int = 8) -> None:
        DelayCheck.__init__(self, play, port, prints, made_up, seed)
        self.some, self.turns, self.asked_to, self.asked_ahead = men, turns, {}, {}
        play.stop_at(FRAME, self.own)

    def waits_in(self, me: int, view: int, context: int) -> list[bytes]:
        m, s, g, ask, info = self.m, self.s, self.s.get, self.s.ask, self.s.info
        d, a, b, team, messages, kept, out = s.data[me], s.action[me], s.stats[me], s.team[me // MEN], m.pointer(context + 224), m.pointer(context + 24), self.values + 240
        whom = lambda number: s.whom(NUMBER_TO_PLAYER, context, number)
        m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', f32(f32(0.69444442) / 54)))[0])
        expected = m.read(ask(EXPECTED, d, out), 12)
        end = m.read(b + 4784, 12)
        self.seen['  the end of his way as the board has it' if end == m.read(ask(WAY_END, d), 12) else '  another end of his way'] += 1
        given = [struct.pack('<i', me), m.read(d + 1372, 12), m.read(d + 1396, 12), expected, end, m.read(d + 1516, 12), m.read(b + 5140, 12),
                 struct.pack('<2f2i', g(d + 1364, 'f'), g(a + 292, 'f'), g(d + 1456, 'i'), g(a + 1, 'B'))]
        first = ask(0x140A3E190, messages, 0)
        before = whom(g(ask(RUN_BEFORE, messages, out, 1), 'Q'))
        owner, receiver = g(kept + 155676, 'i'), whom(g(first + 56, 'Q'))
        covers = m.read(ask(COVERED, out, view), 12)
        man = me % MEN
        given.append(struct.pack('<9i', g(info + 4504, 'i'), owner if 0 <= owner < 22 else NOBODY, struct.unpack('<i', struct.pack('<I', ask(SINCE, context) & 0xFFFFFFFF))[0], before, receiver, g(a + 8, 'B') & 1,
                                 g(team + 41632 + 4 * man, 'i'), g(team + 632 + 64 * man, 'i'), g(d + 1720, 'i')))
        given.append(covers + struct.pack('<i', g(ask(0x141E5D4C0, 0, 15) + 56, 'B')))
        for n in range(8):
            touch = ask(0x140A3E190, messages, n)
            given.append(struct.pack('<3i', g(touch, 'i'), whom(g(touch + 4, 'Q')), g(touch + 16, 'i')))
        given.append(self.way_of(d))
        return [m.read(s.ball, 10640), s.kept(context), b''.join(given)]

    def one(self, name: str, about: tuple, me: int, his: int, view: int, orders: int, context: int) -> None:
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        given, before = self.waits_in(me, view, context), memory_of(m.read(his, SIZE))
        self.asking = True
        ask(FRAME, his, view, orders, 0)                                          # without the part that all decisions share,
        self.asking = False
        at = self.values + 64
        m.write(at, struct.pack('<4i', 17, 3, 3, 0) + m.read(s.data[me] + 1372, 12))
        ask(WHERE, his, view, orders, at, at + 16, at + 4, at + 8)                # and this is what that calls
        after = m.read(his, SIZE)
        want = memory_of(after) + m.read(at + 16, 12) + after[72:84] + m.read(at + 4, 8)
        blocks = [*given, before, bytes(len(want))]
        out = call(self.port, b'wait_to_react', blocks)[4]
        self.seen[f'{name}: frames'] += 1
        for what, k in (('phase', 0), ('pace', 5)): self.seen[f'  {name} {what}: {struct.unpack_from("<i", want, 4 * k)[0]}'] += 1
        if out == want:
            self.seen[f'{name}: equal'] += 1
            self.calls[self.WORK].append([(b, want if k == 4 else b) for k, b in enumerate(blocks)])
            return
        self.seen[f'{name}: ANOTHER'] += 1
        place, differs = 0, []
        for what, form in (*((n, form.replace('B', 'i')) for n, _, form in MEMORY), *ANSWER):
            size = struct.calcsize('<' + form)
            a, b = want[place:place + size], out[place:place + size]
            if a != b: differs.append((what, struct.unpack('<' + form, a), struct.unpack('<' + form, b)))
            place += size
        self.seen[f'  {name}: first other {differs[0][0]}'] += 1
        if self.seen[f'{name}: ANOTHER'] <= self.prints: print(name, about, 'frame', g(s.info + 4504, 'i'), struct.unpack('<' + FORM, before), *(f'{w}: original {a} port {b};' for w, a, b in differs), flush=True)

    def own(self) -> None:
        m = self.m
        if self.s is None: self.play.at_rest(self.begin)
        s, his, view, orders = self.s, m.reg('rcx'), m.reg('rdx'), m.reg('r8')
        me, context = s.get(view + 4, 'i'), m.pointer(view + 56)
        if self.asking: return
        regions = (his, SIZE), (orders, 8192)
        old = [(at, m.read(at, size)) for at, size in regions]
        if s.get(view + 40, 'Q'): self.seen['a user sends him'] += 1
        elif me % MEN == 0: self.seen['a goalkeeper waits'] += 1
        else: self.play.at_rest(lambda: self.one('his own', (me,), me, his, view, orders, context))
        for at, data in old: m.write(at, data)

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        men = [p for p in range(MEN * side + 1, MEN * side + MEN) if g(s.info + 5960 + p, 'B')]
        if name != 'real': men = r.sample(men, min(self.some, len(men)))
        for me in men:
            player = m.pointer(PLAYERS + 8 * me)
            his, view = player + OBJECT_AT, self.room + 128
            if g(his, 'Q') != METHODS: raise RuntimeError('his object is somewhere else')
            old = m.read(his, SIZE)
            m.write(view, struct.pack('<iI3f', g(s.info + 4504, 'i'), me, *g(s.data[me] + 1372, '3f')) + bytes(4) + struct.pack('<f', -1) + bytes(28) + struct.pack('<2Q2i', context, m.pointer(player + 2008), 0x100, 0x100))
            m.write(self.orders, bytes(8192))
            if name != 'real': self.his(me, context)
            s.ask(RESET, his)
            m.write(his + 8, struct.pack('<i', 0))
            if name != 'real' and r.random() < 0.3:                               # somewhere on the way
                x, _, z = g(s.data[me] + 1372, '3f')
                m.write(his + 8, struct.pack('<i', r.choice((1, 2, 2, 2, 3))))
                m.write(his + 48, struct.pack('<3f2if3fi2f', x + r.gauss(0, 3), 0, z + r.gauss(0, 3), r.choice((2, 3, 3, 0, 8)), r.choice((0, 1, 2, 3, 4)), r.uniform(0, 360), x, 0, z + 5, r.choice((1, 5, 20)), r.uniform(0, 360), r.uniform(0, 360)))
                m.write(his + 96, struct.pack('<B3xi', r.random() < 0.7, r.choice((0, 1, 2, 9))))
            for turn in range(1 if name == 'real' else self.turns):
                if turn: self.goes_on(me, context), self.surprises(me, context, 0.15)
                self.one(name, (me, turn), me, his, view, self.orders, context)
            m.write(his, old)

    def his(self, me: int, context: int) -> None:
        super().his(me, context)
        self.surprises(me, context, 1.0)

    def surprises(self, me: int, context: int, often: float) -> None:
        """What only he who waits asks for."""
        m, s, r, g = self.m, self.s, self.r, self.s.get
        def put(where, form, *v):
            if r.random() < often: m.write(where, struct.pack('<' + form, *v))
        d, a, b, team, man, messages, info = s.data[me], s.action[me], s.stats[me], s.team[me // MEN], me % MEN, m.pointer(context + 224), s.info
        x, _, z = g(d + 1372, '3f')
        put(team + 41632 + 4 * man, 'i', r.choice(TASKS)), put(team + 632 + 64 * man, 'i', r.choice((0, 50, 50, 1)))
        put(d + 1516, '3f', x + r.gauss(0, 9), r.choice((0, 1.5)), z + r.gauss(0, 9)), put(d + 1720, 'i', r.choice((0, 5, 10, 11, 12, 30)))
        put(a + 1, 'B', r.choice((0, 2, 2, 2, 3, 3, 3, 4, 7, 8, 13, 16, 17, 18, 20))), put(a + 8, 'I', r.choice((0, 0, 1)))
        if r.random() < often:
            gait = r.choice((1, 2, 3, 3, 4, 5))
            m.write(d + 1456, struct.pack('<i', gait)), m.write(a + 64, struct.pack('<B', gait))
        end = g(s.ask(WAY_END, d), '3f')
        put(b + 4784, '3f', *(end if r.random() < 0.7 else (x + r.gauss(0, 1), 0, z + r.gauss(0, 1))))
        frame, put_id = g(info + 4504, 'i'), lambda where, p: put(where, 'Q', s.ask(0x140A62FE0, context, p))
        for n in range(8):
            touch = s.ask(0x140A3E190, messages, n)
            put(touch, 'i', r.choice((1, 2, 3, 16, 6, 7, 9, 11, 13, 14))), put_id(touch + 4, r.choice((me, MEN * (me // MEN) + r.randrange(MEN), r.randrange(22)))), put(touch + 16, 'i', frame - r.choice((0, 1, 2, 9)) - n * r.choice((1, 3, 12)))
            if n == 0: put_id(touch + 56, r.choice((me, me, r.randrange(22))))
        kept = m.pointer(context + 24)
        put(kept + 155676, 'i', r.choice((-1, -1, NOBODY, me, r.randrange(22))))
        newest = g(messages + 12812, 'i')
        for n in (0, 1): put_id(messages + 6408 + 800 * ((newest - n) % 8) + 28, r.choice((me, me, r.randrange(22))))


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    if 'pad' not in options: nobody_at_a_pad(play)
    number = lambda name, default: int(options.get(name, default))
    check = WaitCheck(play, port, number('print', 5), number('made_up', 0), number('seed', 1), number('men', 4), number('turns', 8))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key, count)
    if 'store' in options: write_calls(options['store'], {'wait_to_react': check.calls['wait_to_react'][::max(1, len(check.calls['wait_to_react']) // number('stored', 60))][:number('stored', 60)]})
    return any('ANOTHER' in str(k) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
