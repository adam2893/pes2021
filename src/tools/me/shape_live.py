#!/usr/bin/env python3
"""A team's shape (shape_frame.h) against the original's in a recorded match: the match runs in the original, and each time a team works out its shape the port does it too.

usage: shape_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [check=shape|team] [made_up=<n>]
Where the original has its view of the situation (0x1405FA7C0, the first step of 0x1405EC600) it is stopped. Its own readers say what the port has to know; then
it goes on to the end, and the places, the rows and the duties are compared. check=team: the same one level higher, for the shares of a turnover (0x1404FEDC0)
and for all that a team does with its shape in a frame (0x1404F9DC0); made_up=n: n times in each
frame also with the ball, the men around it and the last turnover changed at random. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import collections
import ctypes
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP, UC_X86_REG_XMM0, UC_X86_REG_XMM2

from command_check import Block, MatchFrames   # finds the emulator, too
import pesemu
from pesemu import RET_GUARD, STACK, STACK_SIZE

REGISTRY, SHAPE_BEGINS, VIEW_READY, SUPPORT = 0x1436F3DC8, 0x1405EC600, 0x1405FA7C0, 0x1405DB800
TURNOVER, TEAM_SHAPE = 0x1404FEDC0, 0x1404F9DC0
MEN, NOBODY, SHAPE, DUTIES = 11, 255, 33792, 464


f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]


class Situation:
    """The sight of shape_check.py, from the memory of a match."""

    def __init__(self, m: MatchFrames) -> None:
        self.m, self.registry = m, m.pointer(REGISTRY)
        self.buffer = m.synthetic('answers', 64)
        m.define(self.buffer, bytes(64), 'answers', 'answers')
        self.info, self.pitch, self.ball = (m.pointer(self.registry + at) for at in (624, 10920, 64))
        self.team = [m.call(0x140A48A30, self.registry, t).rax for t in (0, 1)]
        self.data = [m.call(0x140A48A10, self.registry, p).rax for p in range(22)]
        self.action = [m.call(0x140A48910, self.registry, p).rax for p in range(22)]
        self.roster = [m.call(0x140A489D0, self.registry, t).rax for t in (0, 1)]
        self.listed = [m.call(0x141B59E20, m.call(0x140A3AF90, self.roster[p // MEN], p).rax).rax for p in range(22)]
        self.live = [m.call(0x14124DAD0, m.call(0x140A489F0, self.registry, p).rax).rax for p in range(22)]

    def get(self, at: int, form: str):
        values = struct.unpack('<' + form, self.m.read(at, struct.calcsize('<' + form)))
        return values[0] if len(values) == 1 else values

    def ask(self, function: int, *arguments: int) -> int:
        done = self.m.call(function, *arguments)
        if not done.ok: raise RuntimeError('%#x: %s' % (function, done.stop))
        self.xmm0 = struct.unpack('<f', struct.pack('<I', self.m.mu.reg_read(UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
        return done.rax

    def whom(self, function: int, *arguments: int) -> int:
        player = self.ask(function, *arguments) & 0xFFFFFFFF
        return player if player < 22 else NOBODY

    def sight(self, context: int, side: int, phase: int, along: float, ball_side: float, across: float, line_way: float, line_moves: int) -> bytes:
        m, g, ask, team, other, info = self.m, self.get, self.ask, self.team[side], self.team[1 - side], self.info
        kept, messages, first = m.pointer(context + 24), m.pointer(context + 224), MEN * side
        up, has_ball, now, kind = float(g(team + 596, 'b')), g(team + 597, 'B') != 0, g(info + 4504, 'i'), g(info + 4460, 'i')
        small = lambda player: player if 0 <= player < 22 else NOBODY
        plan_role = lambda man, which: ask(0x1408C51F0, team + 36360, man, which, 3) & 0xFFFFFFFF
        ask(0x140A3E7D0, messages, self.buffer, 0)
        record = g(self.buffer, 'Q')
        last_touch = self.whom(0x140A62E40, self.roster[side], record)
        toucher = self.whom(0x140A62E40, self.roster[record & 1], record) if ask(0x140A60530, self.buffer) & 0xFF else NOBODY
        nearest = small(g(team + 120, 'i'))
        at_ball = last_touch if last_touch < 22 else nearest if nearest < 22 else first
        ask(0x14063FDC0, self.buffer, context)
        soon = g(self.buffer, '3f')
        touch = ask(0x140A3E190, messages, 0)
        plan, restart = g(team + 36360, 'i'), 4 if ask(0x140A533A0, context, 0) & 0xFF else g(info + 5460, 'i')
        m.write(self.buffer, struct.pack('<i', NOBODY))
        in_hands = ask(0x140A53F90, context, self.buffer) & 0xFF
        target = self.whom(0x140A62440, context, side, 0)
        given = [struct.pack('<10f', *(g(self.pitch + 4 * n, 'f') for n in (0, 1, 4, 5, 6, 7, 8, 17, 2, 3))), struct.pack('<if', side, up),
                 struct.pack('<13i', phase, has_ball, kind == 1, restart, g(info + 5316, 'i'), ask(0x140A63880, context) & 0xFF, g(team + 47266, 'B'), g(team + 47268, 'i'), nearest, last_touch,
                             small(g(kept + 149564, 'i')), in_hands, target < 22),
                 struct.pack('<9f', *g(ask(0x140A57800, self.ball), '3f'), *g(kept + 149548, '3f'), along, ball_side, across), m.read(kept + 56, 16), m.read(kept + 76, 16),
                 struct.pack('<12i', *(ask(0x140A62180, context, side, n) & 0xFF for n in range(7)), *g(team + 36360 + 4 + 5 * plan, '5B')), m.read(kept + 154872 + 16 * side, 16), m.read(kept + 154936 + 16 * side, 16)]
        waits: dict[int, int] = {}
        register = m.pointer(self.registry + 384)
        for n in range(24):
            if (player := g(register + 116 * n + 32, 'i')) < 22 and player >= 0 and player not in waits: waits[player] = g(register + 116 * n + 13, 'B')
        ends = 141748 if up == 1 else 142236, 141548 if up == 1 else 142036     # of the order from the line, and from the goal
        for i in range(MEN):
            p, slot = first + i, g(team + 41676 + 52 * i + 48, 'i')
            began, ended = g(team + 41676 + 52 * i + 12 * slot + 4, '2i') if 0 <= slot < 4 else (0, 0)
            follows, apart = small(g(team + 1368 + 4 * i, 'i')), 0.0
            if follows < 22:
                at = kept + 142924 + 200 * p
                apart = g(at + 4 + 8 * (g(at + 178 + follows, 'B') + 11 * (follows > 10)), 'f')
            ranks = [g(kept + start + 178 + p, 'B') for start in ends]
            values = [g(kept + start + 8 * (rank + first) + 4, 'f') if rank < MEN else 0.0 for start, rank in zip(ends, ranks)]
            styles = sum(1 << n for n in range(20) if ask(0x140A64030, p, n, self.roster[side], team) & 0xFF)
            if m.read(self.data[p] + 4, 1)[0]: self.odd = getattr(self, 'odd', 0) + 1
            given.append(struct.pack('<3iI3fifif3f2if2i2f', g(info + 5960 + p, 'B') != 0, g(team + 41632 + 4 * i, 'i'), g(team + 46920 + 4 * i, 'i') == 0, styles, *g(self.data[p] + 1372, '3f'),
                                     waits.get(p) == 0, g(team + 620 + 64 * i, 'f'), *g(team + 632 + 64 * i, 'if'), *g(self.data[p] + 8, '3f'), ended - began, follows, apart, *ranks, *values))
        given += [bytes(44), bytes(80)]                                         # the roles and the extents come from the shape
        since = ask(0x140A74EC0, messages, info) & 0xFFFFFFFF
        tier = 0 if g(team + 41628, 'B') else g(team + 41620, 'i') // 100
        follows_ball = (g(team + 42300, 'B') != 0 and now - g(team + 42304, 'i') >= 54) or 0 <= g(team + 42348, 'i') < 22
        given.append(struct.pack('<fififiiiiiiIif2i3f22f', 54, line_moves, line_way, g(team + 320, 'B') == 1, g(team + 316, 'f'), g(team + 41624, 'i') == 3, tier, g(team + 47267, 'B'), follows_ball,
                                 g(team + 36360 + 0x1469 + plan, 'B'), g(touch, 'i') == 3 and g(touch + 28, 'i') == 3, since, g(info + 4564, 'i'), up * g(info + 5468, 'f'),
                                 small(g(kept + 155676, 'i')), small(g(other + 120, 'i')), *g(ask(0x140A57720, self.ball), '3f'), *(g(self.data[p] + 1364, 'f') for p in range(22))))
        for i in range(MEN):
            p = MEN * (1 - side) + i
            given.append(struct.pack('<i3fi', g(info + 5960 + p, 'B') != 0, *g(self.data[p] + 1372, '3f'), g(other + 41632 + 4 * i, 'i')))
        given.append(struct.pack('<11i3i2if3i', *g(other + 19456, '11i'), g(team + 46864, 'B'), ask(0x141F9C3B0, m.pointer(self.registry + 1024)) & 0xFF, g(kept + 104 + 4 * side, 'i') == 2, now - g(touch + 16, 'i'), toucher,
                                 g(kept + 149572 + 88 * (1 - side), 'f'), kind, g(info + 4516, 'i'), g(info + 4528, 'B')))
        given.append(struct.pack('<3f6i', *soon, g(info + 5464, 'i'), not (g(team + 46858, 'B') or g(team + 46861, 'B')), g(team + 46859, 'B'), g(team + 49450, 'B'), g(team + 46863, 'B'), g(team + 42252, 'i')))
        ask(0x140458740, self.data[at_ball])
        given.append(struct.pack('<2i3f2if', target, g(self.action[at_ball] + 64, 'B') not in (1, 5), g(self.action[at_ball] + 292, 'f'), self.xmm0, g(self.ball + 10564, 'f'),
                                 ask(0x140A50250, context, side, 1) & 0xFF, g(team + 46824, 'B'), g(info + 5476, 'f')))
        for p in range(first, first + MEN): given.append(bytes([*(g(self.live[p] + n, 'B') for n in (29, 44, 49)), *(g(self.listed[p] + n, 'B') for n in (37, 52, 57))]))
        forwards = [ask(0x1408C5060, team + 36360, n) & 0xFFFFFFFF for n in range(3)]
        places = [ask(0x140A3B000, self.roster[side], name) & 0xFFFFFFFF if name != NOBODY else MEN for name in forwards]
        given.append(struct.pack('<3i', *(p if p < MEN else -1 for p in places)))
        for which in range(3):
            given += [struct.pack('<11i', *(plan_role(i, which) for i in range(MEN))), *(m.read(ask(0x1408C50E0, team + 36360, i, which, 3), 12) for i in range(MEN))]
        for i in range(MEN):
            p, sent = first + i, team + 652 + 64 * i
            condition = ask(0x140A58550, ask(0x140A489F0, self.registry, p)) & 0xFF
            given.append(struct.pack('<i3f4i', g(sent, 'i') == 1, g(sent + 8, 'f'), 0, g(sent + 12, 'f'), g(sent + 17, 'B') != 0, g(self.live[p] + 21, 'B'), g(self.live[p] + 64, 'I') >> 23 & 1, condition))
        for who, near in ((side, nearest), (1 - side, small(g(other + 120, 'i')))):
            to_ball = kept + 149568
            given.append(struct.pack('<f', g(to_ball + 8 * (g(to_ball + 178 + near, 'B') + MEN * (near >= MEN)) + 4, 'f') if near < 22 else g(to_ball + 88 * who + 4, 'f')))
        holder = small(g(kept + 155676, 'i'))
        m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', f32(f32(0.69444442) / 54)))[0])
        given.append(m.read(ask(0x140A6C6D0, self.data[holder], self.buffer), 12) if holder < 22 else bytes(12))
        given.append(struct.pack('<if', g(ask(0x140A3E190, messages, 0), 'i') == 5 and g(team + 1767, 'B') == 0, g(self.ball + 4, 'f')))
        return b''.join(given)


class Play:
    """Runs the match and stops it at addresses; `stops`: address -> what happens there, called with the match standing still. It may ask the original's functions."""

    def __init__(self, exe: str, image: str, crt: str) -> None:
        self.m = m = MatchFrames(exe, image, crt)
        self.stops: dict[int, object] = {}
        self.held = False

    def stop_at(self, address: int, what) -> None:
        self.stops[address] = what
        def reached(e) -> None:
            if not self.held and self.passed != address: self.held = True; self.m.mu.emu_stop()
            self.passed = 0
        self.passed = 0
        self.m.on(address, reached)
        self.m.mu.ctl_flush_tb()

    def at_rest(self, work):
        """Something asked of the original while the match stands still; the match does not notice."""
        m = self.m
        context, stack = m.mu.context_save(), m.read(STACK, STACK_SIZE)
        pesemu.STACK_SIZE = STACK_SIZE // 2                                      # calls start further down than the match's own
        try: return work()
        finally:
            pesemu.STACK_SIZE = STACK_SIZE
            m.write(STACK, stack)
            m.mu.context_restore(context)
            m._stop = None

    def go_on(self, until: int) -> None: self.m.mu.emu_start(self.m.mu.reg_read(UC_X86_REG_RIP), until, count=100_000_000)

    def frame(self) -> str:
        m = self.m
        end = m.frame()
        while self.held:
            at = m.mu.reg_read(UC_X86_REG_RIP)
            self.stops[at]()                                                     # may have let it go on to another address
            self.held, self.passed = False, m.mu.reg_read(UC_X86_REG_RIP)
            if self.passed not in self.stops: self.passed = 0
            m._stop = None
            self.go_on(RET_GUARD)
            end = m._stop or ('returned' if m.mu.reg_read(UC_X86_REG_RIP) == RET_GUARD else 'stopped at %#x' % m.mu.reg_read(UC_X86_REG_RIP))
        return end


def call(port, name: bytes, blocks: list[bytes]) -> list[bytes]:
    parts = [ctypes.create_string_buffer(x, len(x)) for x in blocks]
    if bad := port.match_port_call(name, (Block * len(parts))(*(Block(ctypes.addressof(p), len(p)) for p in parts)), len(parts)): raise RuntimeError(bad.decode())
    return [p.raw for p in parts]


class ShapeCheck:
    def __init__(self, play: Play, port, prints: int) -> None:
        self.play, self.port, self.prints, self.m, self.s = play, port, prints, play.m, None
        self.seen: collections.Counter = collections.Counter()
        play.m.on(SHAPE_BEGINS, lambda e: setattr(self, 'asked', (self.m.reg('rcx'), self.m.reg('rdx') & 0xFFFFFFFF, self.m.reg('r8'), self.m.pointer(self.m.reg('rsp')))))
        play.stop_at(VIEW_READY, self.view_ready)
        play.m.replace(SUPPORT, lambda e: self.m.reg('rax', 0))                  # the men who offer themselves for a pass: not in the port yet, so the original goes without them, too
        play.m.mu.ctl_flush_tb()

    def view_ready(self) -> None:
        m, play = self.m, self.play
        owner, slot, params, back = self.asked
        view = m.reg('rcx')
        if self.s is None: self.s = play.at_rest(lambda: Situation(m))
        s, side = self.s, m.read(owner, 1)[0]
        context, shape = m.pointer(owner + 2968), m.pointer(owner + 2984)
        phase = m.read(view + 268, 1)[0]
        given = play.at_rest(lambda: s.sight(context, side, phase, *s.get(view + 256, '3f'), s.get(view + 308, 'f'), m.read(view + 312, 1)[0]))
        before, then, duties, section = m.read(s.team[side] + 3144, SHAPE), m.read(shape, SHAPE), m.read(owner + 80, DUTIES), m.read(params + 8, 864)
        m.mu.ctl_remove_cache(back, back + 1)
        play.go_on(back)
        if m.mu.reg_read(UC_X86_REG_RIP) != back: raise RuntimeError('the shape did not come to its end: %s' % m._stop)
        want, want_duties = m.read(shape, SHAPE), m.read(owner + 80, DUTIES)
        out = call(self.port, b'shape', [b'frame', given, section, before, then, bytes(132), bytes(312), bytes(80), duties])
        got, got_duties = out[4], out[8]
        kind = 'slot %d %s' % (slot, 'attack' if phase else 'defence')
        self.seen[kind] += 1
        places = lambda x: struct.unpack_from('<33f', x, 15268 + 132 * slot)
        wrong = [n for n in range(33) if places(want)[n] != places(got)[n]]
        rest = [n for n in range(15004, SHAPE, 4) if want[n:n + 4] != got[n:n + 4] and not 15268 <= n < 15532]
        if want_duties != got_duties: self.seen[kind, 'duties differ'] += 1
        if rest: self.seen[kind, 'the rest differs'] += 1
        if wrong: self.seen[kind, 'PLACES DIFFER'] += 1
        if (wrong or rest or want_duties != got_duties) and self.prints > 0:
            self.prints -= 1
            print(kind, 'side', side, 'frame', s.get(s.info + 4504, 'i'), *(f'{n // 3}{"xyz"[n % 3]} {places(then)[n]:.3f} {places(want)[n]:.3f} {places(got)[n]:.3f};' for n in wrong[:12]),
                  'rest', rest[:12], 'duties', [n for n in range(0, DUTIES, 4) if want_duties[n:n + 4] != got_duties[n:n + 4]][:8])


def pick_height(r: random.Random) -> float: return r.choice((0.11, 0.11, r.uniform(0.11, 4)))


class TeamCheck:
    """The same for a whole frame of a team's shape."""

    def __init__(self, play: Play, port, prints: int, made_up: int) -> None:
        self.play, self.port, self.prints, self.m, self.s, self.made_up, self.r = play, port, prints, play.m, None, made_up, random.Random(made_up)
        self.seen: collections.Counter = collections.Counter()
        self.section = None
        play.m.on(SHAPE_BEGINS, lambda e: setattr(self, 'section', self.m.read(self.m.reg('r8') + 8, 864)))
        play.m.replace(SUPPORT, lambda e: self.m.reg('rax', 0))
        play.stop_at(TURNOVER, lambda: self.compare('turnover'))
        play.stop_at(TEAM_SHAPE, lambda: self.compare('team'))

    def change(self, team: int, side: int) -> None:
        """The ball somewhere else, men of both sides around it, and a turnover some frames ago."""
        m, s, r = self.m, self.s, self.r
        put = lambda at, form, *v: m.write(at, struct.pack('<' + form, *v))
        kept, data = m.pointer(m.pointer(team + 27976) + 24), (m.pointer(team + 27984), s.team[side])
        line, half = s.get(s.pitch, '2f')
        ball = [r.uniform(-line, line), pick_height(r), r.uniform(-half, half) if r.random() < 0.6 else r.choice((-1, 1)) * r.uniform(24, half)]
        put(s.ask(0x140A57800, s.ball), '3f', *ball), put(s.ball + 4, 'f', ball[1]), put(s.ask(0x140A57720, s.ball) + 4, 'f', r.uniform(-0.1, 0.1))
        seen = [v + r.choice((0, 0, r.uniform(-1, 1))) for v in ball]
        put(kept + 149548, '3f', *seen)
        places = [s.get(s.data[p] + 1372, '3f') for p in range(22)]
        for p in range(22):
            if r.random() < 0.45:
                way, far = r.uniform(0, 2 * math.pi), r.choice((r.uniform(0.5, 4), r.uniform(4, 20)))
                places[p] = (f32(seen[0] + far * math.sin(way)), 0.0, f32(seen[2] + far * math.cos(way)))
                put(s.data[p] + 1372, '3f', *places[p])
            put(s.data[p] + 1364, 'f', r.uniform(0, 359))
        seen = s.get(kept + 149548, '3f')
        for t in (0, 1):                                                         # the men in the order of their distance from the ball, and where he is from there
            men = range(MEN * t, MEN * t + MEN)
            far = {p: f32(f32(f32(places[p][2] - seen[2]) ** 2) + f32(f32(places[p][0] - seen[0]) ** 2)) for p in men}
            for rank, p in enumerate(sorted(men, key=far.get)): put(kept + 149260 + 88 * t + 8 * rank, 'if', p, far[p]), put(kept + 149438 + p, 'B', rank)
            for rank in range(MEN): put(kept + 149568 + 88 * t + 8 * rank + 4, 'f', r.uniform(0, 200))
        for p in range(22):
            m.write(s.buffer, struct.pack('<6f', *places[p], *seen))
            s.ask(0x140439EF0, s.buffer + 12, s.buffer)                          # the direction from the first to the second argument
            put(kept + 149460 + 4 * p, 'f', s.xmm0)
        put(kept + 155676, 'i', r.choice((NOBODY, r.randrange(22), r.randrange(MEN * (1 - side), MEN * (1 - side) + MEN))))
        has, shares = r.random() < 0.4, [r.choice((0.0, 1.0, r.random())) for _ in range(MEN)]
        frames, level = r.choice((0, 1, r.randrange(90))), r.randrange(5)
        for d in data: put(d + 597, 'B', has), put(d + 536, 'I', frames), put(d + 548, '11f', *shares), put(d + 47268, 'i', level)
        put(team + 27844, '11f', *(r.choice((-1, 1)) * r.random() for _ in range(MEN))), put(team + 27892, 'i', r.choice((-1, 5)))
        for p in range(22): put(s.live[p] + 21, 'B', r.randrange(40, 100))

    def compare(self, step: str) -> None:
        m, play = self.m, self.play
        arguments = m.reg('rcx'), m.reg('rdx') & 0xFF, m.reg('r8') & 0xFF
        team, side = arguments[0], m.read(arguments[0] + 8, 1)[0]
        if self.s is None: self.s = play.at_rest(lambda: Situation(m))
        s = self.s
        kept = m.pointer(m.pointer(team + 27976) + 24)
        regions = [(team, 28000), (m.pointer(team + 27984), 49600), (s.team[side], 49600), (kept, 160000), (s.ball, 10600), *((d, 1600) for d in s.data), *((x, 80) for x in s.live)]
        for _ in range(self.made_up):
            saved = [(at, m.read(at, size)) for at, size in regions]
            def once() -> None:
                self.change(team, side)
                self.one(step + ', made up', team, side, int(step == 'team' or self.r.random() < 0.97), int(self.r.random() < 0.15), lambda mixes, changed: s.ask(TURNOVER if step == 'turnover' else TEAM_SHAPE, team, mixes, changed))
            play.at_rest(once)
            for at, old in saved: m.write(at, old)
        back = m.pointer(m.reg('rsp'))
        def on(mixes: int, changed: int) -> None:
            m.mu.ctl_remove_cache(back, back + 1)
            play.go_on(back)
            if m.mu.reg_read(UC_X86_REG_RIP) != back: raise RuntimeError('%s did not come to its end: %s' % (step, m._stop))
        self.one(step, team, side, *arguments[1:], on)

    def one(self, name: str, team: int, side: int, mixes: int, changed: int, run) -> None:
        m, play, s, step = self.m, self.play, self.s, name.split(',')[0]
        data, shape, published, number = m.pointer(team + 27984), m.pointer(team + 3000), s.team[side], s.get(s.info + 4504, 'i')
        given = play.at_rest(lambda: s.sight(m.pointer(team + 27976), side, 0, 0.0, 0.0, 0.0, 0.0, 0))
        numbers = lambda: (m.read(data + 548, 44) + m.read(team + 27844, 44) + m.read(data + 536, 4) + m.read(team + 27892, 4)
                           + m.read(shape + 15796, 132) + m.read(shape + 15532, 132))
        before, then, duties, kept = m.read(published + 3144, SHAPE), m.read(shape, SHAPE), m.read(team + 96, DUTIES), numbers()
        if step == 'turnover' and m.read(published + 548, 44) != kept[:44]: self.seen[step, 'the published shares are others'] += 1
        run(mixes, changed)
        want, want_duties, want_kept = m.read(shape, SHAPE), m.read(team + 96, DUTIES), numbers()
        out = call(self.port, b'shape', [step.encode(), given, self.section or bytes(864), before, then, bytes(132), bytes(312), bytes(80), duties, struct.pack('<3i', mixes, changed, number), kept])
        got, got_duties, got_kept = out[4], out[8], out[10]
        self.seen[name] += 1
        if step == 'turnover' and want_kept[92:96] == struct.pack('<i', number): self.seen['shut in'] += 1
        if name == 'turnover' and (changed or struct.unpack('<11f', want_kept[:44]) != (1.0,) * 11): self.seen['turnover under way'] += 1
        wrong = [n for n in range(0, len(kept), 4) if want_kept[n:n + 4] != got_kept[n:n + 4]]
        rest = [n for n in range(15004, SHAPE, 4) if want[n:n + 4] != got[n:n + 4] and not 15532 <= n < 16060] if step == 'team' else []
        if want_duties != got_duties: self.seen[name, 'duties differ'] += 1
        if rest: self.seen[name, 'the shape differs'] += 1
        if wrong: self.seen[name, 'the numbers differ'] += 1
        if (wrong or rest or want_duties != got_duties) and self.prints > 0:
            self.prints -= 1
            show = lambda a, b, c, n: '%d %.4f %.4f %.4f;' % (n, *(struct.unpack_from('<f', x, n)[0] for x in (a, b, c)))
            print(name, 'side', side, 'frame', number, 'ball' if m.read(data + 597, 1)[0] else 'no ball', 'mixes', mixes, 'changed', changed, *(show(kept, want_kept, got_kept, n) for n in wrong[:12]), 'shape', *(show(then, want, got, n) for n in rest[:12]))


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    prints = int(options.get('print', 5))
    check = TeamCheck(play, port, prints, int(options.get('made_up', 0))) if options.get('check') == 'team' else ShapeCheck(play, port, prints)
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key if isinstance(key, str) else ': '.join(key), count)
    if odd := getattr(check.s, 'odd', 0): print('men whose next point is not written down the usual way', odd)
    return any(isinstance(k, tuple) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
