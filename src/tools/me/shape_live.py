#!/usr/bin/env python3
"""A team's shape (shape_frame.h) against the original's in a recorded match: the match runs in the original, and each time a team works out its shape the port does it too.

usage: shape_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>]
Where the original has its view of the situation (0x1405FA7C0, the first step of 0x1405EC600) it is stopped. Its own readers say what the port has to know; then
it goes on to the end, and the places, the rows and the duties are compared. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import collections
import ctypes
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP, UC_X86_REG_XMM0

from command_check import Block, MatchFrames   # finds the emulator, too
import pesemu
from pesemu import RET_GUARD, STACK, STACK_SIZE

REGISTRY, SHAPE_BEGINS, VIEW_READY, SUPPORT = 0x1436F3DC8, 0x1405EC600, 0x1405FA7C0, 0x1405DB800
MEN, NOBODY, SHAPE, DUTIES = 11, 255, 33792, 464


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
        given = [struct.pack('<9f', *(g(self.pitch + 4 * n, 'f') for n in (0, 1, 4, 5, 6, 7, 8, 17, 2))), struct.pack('<if', side, up),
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
            given.append(struct.pack('<4iI3fifif3f2if2i2f', g(info + 5960 + p, 'B') != 0, g(team + 41632 + 4 * i, 'i'), g(team + 46920 + 4 * i, 'i') == 0, plan_role(i, 2), styles, *g(self.data[p] + 1372, '3f'),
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
        given.append(struct.pack('<2i3f2if11i', target, g(self.action[at_ball] + 64, 'B') not in (1, 5), g(self.action[at_ball] + 292, 'f'), self.xmm0, g(self.ball + 10564, 'f'),
                                 ask(0x140A50250, context, side, 1) & 0xFF, g(team + 46824, 'B'), g(info + 5476, 'f'), *(plan_role(i, 1) for i in range(MEN))))
        for p in range(first, first + MEN): given.append(bytes([*(g(self.live[p] + n, 'B') for n in (29, 44, 49)), *(g(self.listed[p] + n, 'B') for n in (37, 52, 57))]))
        forwards = [ask(0x1408C5060, team + 36360, n) & 0xFFFFFFFF for n in range(3)]
        places = [ask(0x140A3B000, self.roster[side], name) & 0xFFFFFFFF if name != NOBODY else MEN for name in forwards]
        given.append(struct.pack('<3i', *(p if p < MEN else -1 for p in places)))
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


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    check = ShapeCheck(play, port, int(options.get('print', 5)))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key if isinstance(key, str) else ': '.join(key), count)
    if odd := getattr(check.s, 'odd', 0): print('men whose next point is not written down the usual way', odd)
    return any(isinstance(k, tuple) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
