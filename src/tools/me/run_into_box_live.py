#!/usr/bin/env python3
"""How a man runs into the box before a cross (run_into_box.h, pitch_cells.h) against the original in a recorded match: each time a team thinks, all of its men are asked what they would do in that work.

usage: run_into_box_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. The original's search for a way round the others and the gestures are left out on its side (the shortcuts of run_past.h and run_into_box.h).
Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP, UC_X86_REG_XMM2

from delay_live import CLEARS, ORDERS, main
from follow_live import SECONDS, VIEW_MANNER
from run_past_live import GOES_ROUND, SIZE, RunPastCheck
from shape_live import MEN, NOBODY, call

METHODS, FRAME, EASES, EARLY, LOOKS, STYLE = 0x142630730, 0x14098DF70, 0x14098C1B0, 0x14098D570, 0x1409850E0, 0x140987220
ADDS_CORNER, ENDS_WAY, BENDS = 0x140A75030, 0x140A750A0, 0x1408E34A0             # of a way
GESTURE, SHOWS, FILLS, NUMBER, USUAL = 0x140992EC0, 0x140640890, 0x140459CE0, 0x140A62D90, 0x1405C0150
MEMORY, CELLS = '<14if6f2i10f', 7072
ANSWER = (('stage', 0, 32, 'i' * 8), ('flags', 32, 60, 'i' * 6 + 'f'), ('place kept', 60, 84, 'f' * 6), ('arrives', 128, 132, 'f'), ('place', 132, 144, 'fff'), ('way', 144, 192, 'iii' + 'f' * 9), ('pace', 192, 196, 'i'), ('action', 196, 200, 'i'), ('style', 200, 204, 'i'),
          ('at his ease', 204, 212, 'ii'), ('breaks away', 212, 216, 'i'), ('look', 216, 228, 'fff'), ('cells', 228, 232, 'i'), ('points', 232, 476, 'i' + 'f' * 60))


class RunIntoBoxCheck(RunPastCheck):
    WORK, ANSWER, LEFT_OUT = 'run_into_box', ANSWER, (GOES_ROUND, GESTURE, SHOWS)
    TALLIES = (('stage', 0), ('found', 32), ('goes past', 40), ('goes behind', 44), ('gets free', 48), ('corners', 148), ('pace', 192), ('action', 196), ('style', 200), ('eases', 204), ('breaks away', 212))

    def __init__(self, play, *more) -> None:
        super().__init__(play, *more)
        self.runner = self.filler = self.filled = 0
        self.all = []
        def keep() -> None: self.runner = play.m.pointer(play.m.reg('rdx') + 64)
        play.stop_at(VIEW_MANNER, keep)
        def fills(e) -> None:
            if self.asking or play.m.reg('rcx') == self.filler: return
            m, self.filled = play.m, self.s.get(self.s.info + 4504, 'i')
            if not self.filler:                                                  # what it is asked with lives on the stack of the match's board
                self.filler = m.synthetic('the board that fills the cells', 0x1000)
                board = m.reg('rcx')
                m.define(self.filler, m.read(board, 0x510).ljust(0x800, b'\0') + m.read(m.pointer(board + 8), 0x300).ljust(0x800, b'\0'), 'a question', 'a question')
                m.write(self.filler + 8, struct.pack('<Q', self.filler + 0x800))
        play.m.on(FILLS, fills)

    def begin(self) -> None:
        super().begin()
        m = self.m
        def number(e) -> None:
            if self.invented is None or 'numbers' not in self.invented: return
            sp = m.reg('rsp')
            m.reg('rax', self.invented['numbers'][m.reg('rdx') & 0xFFFFFFFF]), m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
        m.on(NUMBER, number)
        m.mu.ctl_flush_tb()

    def defence(self, context: int, side: int, touch: int) -> None:
        if not self.filler: return
        super().defence(context, side, touch)
        m, r, s, g = self.m, self.r, self.s, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        own, now, first = s.team[side], g(s.info + 4504, 'i'), MEN * side
        self.invented['numbers'] = [r.choice((972, 1624, 5, 5)) for _ in range(23)]
        put(touch + 56, 'i', r.choice((0, 3, 4, 5)))
        for n in range(MEN):
            put(own + 34856 + 8 * n, 'i', r.choice((0, 1, 2, 2))), put(s.stats[first + n] + 5288, 'i', now - r.choice((0, 10, 60, 110, 300)))
            if r.random() < 0.3: put(own + 41632 + 4 * n, 'i', 38)
            if r.random() < 0.6: put(own + 648 + 64 * n, 'B', r.choice((1, 2, 3, 4, 5, 6, 7)))
        runs_in = [n for n in range(MEN) if g(own + 41632 + 4 * n, 'i') == 38]
        for n in r.sample(runs_in, max(0, len(runs_in) - 4)): put(own + 41632 + 4 * n, 'i', 0)      # the original has room for four; more would end it
        for p in range(22):
            x, _, z = g(s.data[p] + 1372, '3f')
            put(s.stats[p] + 5140, '3f', x + r.gauss(0, 5), 0, z + r.gauss(0, 5)), put(s.action[p] + 49, 'B', r.choice((0, 3, 20, 60, 200)))
            if r.random() < 0.5: put(s.data[p] + 1516, '3f', x + r.gauss(0, 12), 0, z + r.gauss(0, 12))

    def beside(self, context: int, side: int, touch: int) -> bytes:
        """What the port gets after the man and what he keeps, without the frames."""
        m, s, g, first = self.m, self.s, self.s.get, MEN * side
        own, kept = s.team[side], m.pointer(context + 24)
        by = s.whom(0x1405969B0, context, side)
        holder = g(kept + 155676, 'I')
        since = g(s.action[holder] + 49, 'B') if holder < 22 else 0
        return (struct.pack('<11i', *(g(own + 34856 + 8 * n, 'i') == 2 for n in range(MEN))) + struct.pack('<11i', *(s.ask(NUMBER, context, first + n, 0) & 0xFFFFFFFF == 972 for n in range(MEN)))
                + struct.pack('<11i', *(g(s.stats[first + n] + 5288, 'i') for n in range(MEN))) + b''.join(m.read(x + 5140, 12) for x in s.stats) + struct.pack('<180i', *m.read(kept + 150634, 180))
                + struct.pack('<i', since) + m.read(kept + 7088 * (1 - side) + 136, CELLS) + m.read(touch + 56, 4) + b''.join(m.read(d + 1516, 12) for d in s.data))

    def memory_for(self, name: str, context: int, p: int) -> bytes:
        """RunIntoBoxMemory."""
        s, g, r = self.s, self.s.get, self.r
        now, (x, _, z), up = g(s.info + 4504, 'i'), g(s.data[p] + 1372, '3f'), g(s.team[p // MEN] + 596, 'b')
        if name == 'real' and r.random() < 0.5: return struct.pack(MEMORY, *(0,) * 6, 3, 2, *(0,) * 5, NOBODY, *(0,) * 7, 0, 0, *(0,) * 9, -1.0)
        stage, began = r.choice((0, 0, 1, 2, 2, 3, 4, 5, 6, 7, 8, 9, 9, 10, 10, 11, 12, 12, 12, 12, 12)), now - r.choice((0, 1, 5, 12, 20, 26, 40, 60, 110, 130, 300))
        marks = next((q for n in range(MEN) if g(s.team[1 - p // MEN] + 1368 + 4 * n, 'I') == p and g(s.info + 5960 + (q := MEN * (1 - p // MEN) + n), 'B')), NOBODY)
        near = lambda far: (x + up * r.uniform(-far / 3, far), 0.0, z + r.gauss(0, far / 2))
        target, gap, flag = near(r.choice((0.5, 3, 12))), near(8), lambda often: r.random() < often
        corners = r.choice((0, 2, 3))
        way = [near(6) for _ in range(corners - 1)] + [target] if corners else []
        return struct.pack(MEMORY, stage, r.choice((0, 2, 4, 6, 7, 12, 9)), r.randrange(8), r.choice((0, now, now - 5, now - 20, now - 50, now - 130)), began, r.choice((0, now - 10, now - 60, now - 100)), r.choice((1, 2, 3, 4)), r.choice((2, 2, 3)),
                           flag(0.5), flag(0.5), flag(0.2), flag(0.2), flag(0.3), marks if flag(0.8) else NOBODY, r.choice((-1.0, 1.0)), *target, *gap, corners, corners == 3 and flag(0.5), *(v for c in way for v in c), *(0.0,) * (9 - 3 * corners), r.uniform(0, 360) if corners == 3 and flag(0.3) else -1.0)

    def original(self, me: int, memory: bytes) -> bytes:
        m, s, g, ask, at, values = self.m, self.s, self.s.get, self.s.ask, self.man, self.values
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        v = struct.unpack(MEMORY, memory)
        m.write(at, struct.pack('<Q', METHODS) + bytes(SIZE - 8)), m.write(self.orders, bytes(ORDERS)), m.write(values, bytes(256)), put(me + 64, 'Q', self.runner)
        put(at + 8, 'i', v[0]), put(at + 360, '3i', *v[:3]), put(at + 1736, 'i', v[3]), put(at + 1744, '4i', *v[4:8]), put(at + 1760, '5B', *v[8:13]), put(at + 1768, 'f', v[14]), put(at + 1772, 'i', v[13]), put(at + 336, '6f', *v[15:21])
        target, pace, action, look, way, kept_way, is_on = values, values + 16, values + 20, values + 32, self.orders + 2268, at + 372, s.data[g(me + 4, 'I')]
        self.asking = True
        ask(CLEARS, way), ask(CLEARS, kept_way)
        for n in range(v[21]):
            put(target, '3f', *v[23 + 3 * n:26 + 3 * n]), m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', v[32] if n + 1 == v[21] else -1.0))[0])
            ask(ADDS_CORNER, kept_way, target, 0, 0)
        if v[21]: ask(BENDS, kept_way, v[22]), ask(ENDS_WAY, kept_way)
        put(target, '3f', *g(is_on + 1372, '3f')), put(pace, '2i', 3, 94)
        ask(FRAME, at, me, self.orders, 0, target, pace, action)
        keeps = g(at + 12, 'B')
        eases, early = (ask(which, at, me, target) & 0xFF for which in (EASES, EARLY))
        ask(LOOKS, at, me, target, look)
        if g(action, 'i') == 94: put(action, 'i', ask(USUAL, me, target, 38) & 0xFFFFFFFF)       # as the common frame 0x1405141F0 does
        style = ask(STYLE, at, me, target, *g(pace, '2i')) & 0xFFFFFFFF
        self.asking = False
        def laid(where: int) -> tuple[int, int, bytes]:
            count = g(where + 1012, 'B')
            return count, g(where, 'B') if count else 0, b''.join(m.read(where + 288 + 36 * k, 12) for k in range(count)).ljust(36, b'\0')
        keeps = keeps or m.read(way, 1016) == m.read(is_on, 1016)               # also where both are empty, see each()
        corners, bends, corner = (0, 0, bytes(36)) if keeps else laid(way)
        old = laid(kept_way)
        if keeps and not g(at + 12, 'B') and old == laid(is_on): old = 0, 0, bytes(36)           # the caller of the port gives it the way that he is on
        count = 0 if keeps else g(way + 4, 'B')
        points = struct.pack('<i', count) + m.read(way + 24, 12 * count).ljust(240, b'\0')
        return (struct.pack('<14if', *g(at + 360, '3i'), g(at + 1736, 'i'), *g(at + 1744, '4i'), *g(at + 1760, '5B'), min(g(at + 1772, 'I'), NOBODY), g(at + 1768, 'f')) + m.read(at + 336, 24) + struct.pack('<2i', *old[:2]) + old[2] + struct.pack('<f', g(at + 372 + 316 + 36 * (old[0] - 1), 'f') if old[0] else -1.0)
                + m.read(target, 12) + struct.pack('<3i', keeps, corners, bends) + corner + m.read(pace, 8) + struct.pack('<4i', style, eases, early, g(self.orders + 3636, 'B')) + m.read(look, 12) + bytes(4) + points)

    def rank(self, kept: int) -> None:
        super().rank(kept)
        if self.filler: self.s.ask(FILLS, self.filler)                                           # goes by these lists

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g = self.m, self.s, self.s.get
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        if not self.runner or not self.filler: return
        kept = [(at_, m.read(team + at_, size)) for at_, size in ((46920, 44), (46860, 1), (41632, 44))]      # as in run_past_live.py
        for at_, data in kept: m.write(team + at_, m.read(s.team[side] + at_, len(data)))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), self.runs(context, side, team)]
        for at_, data in kept: m.write(team + at_, data)
        me, beside = self.room + 128, self.beside(context, side, s.ask(0x140A3E190, m.pointer(context + 224), 0))
        for n in range(MEN):
            p = MEN * side + n
            if not g(s.info + 5960 + p, 'B'): continue
            m.write(me, bytes(4) + struct.pack('<I', p) + bytes(48) + struct.pack('<Q', context))
            memory = self.memory_for(name, context, p)
            want, frames = self.original(me, memory), []
            for pace in (1, 2, 3, 4):
                m.write(self.values, want[132:144] + struct.pack('<5i', 0, pace, 0, 2, 0))
                frames.append(s.ask(SECONDS, self.runner, s.data[p], self.values, self.values + 16, self.values + 20, self.values + 24, 0, 0, 1, 0) & 0xFFFFFFFF)
            blocks = [*given, struct.pack('<i', n) + memory + beside + struct.pack('<4I', *frames), bytes(len(want))]
            out = call(self.port, b'run_into_box', blocks)[13]
            differ = struct.unpack_from('<i', out, 228)[0]                                       # cells, and 10,000 for each open way
            if name == 'real' and n == 0: print('   cells: frame', g(s.info + 4504, 'i'), 'filled', self.filled, 'others', differ)
            if name != 'real': differ -= differ % 10000                                          # the original's ways are still those of the real situation
            elif self.filled != g(s.info + 4504, 'i'): differ %= 10000                           # it fills its cells only in every fourth frame
            else: differ = 0
            want = want[:228] + struct.pack('<i', differ) + want[232:]
            if not g(s.data[p] + 1012, 'B') and want[144:192] == struct.pack('<i', 1) + bytes(44) and out[144:192] == bytes(48): want = want[:144] + out[144:192] + want[192:]      # he is on no way, and is sent on none
            if out == want: self.calls[self.WORK].append([(b, want if k == 13 else b) for k, b in enumerate(blocks)])
            self.all.append((blocks, want, name))
            was, post = struct.unpack_from('<i', memory)[0], g(s.team[side] + 648 + 64 * n, 'B')
            about = side, n, 'kept', struct.unpack(MEMORY, memory)[:15], 'post', post, 'from stage', was, 'to', struct.unpack_from('<i', want)[0], 'pace', struct.unpack_from('<i', want, 188)[0]
            if out != want: self.seen[f'    {name} other: from stage {was} to {struct.unpack_from("<i", want)[0]}'] += 1
            for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
            self.seen[f'  {name} way of the last order: {"equal" if want[84:132] == out[84:132] else "ANOTHER"}'] += 1
            self.seen[f'  {name} from stage {was} to {struct.unpack_from("<i", want)[0]}'] += 1
            for what, k in self.TALLIES: self.seen[f"  {name} {what}: {struct.unpack_from('<i', want, k)[0]}"] += 1


if __name__ == '__main__':
    import atexit, pickle
    made = []
    class Kept(RunIntoBoxCheck):
        def __init__(self, *more): super().__init__(*more); made.append(self)
    keep = [a[5:] for a in sys.argv if a.startswith('keep=')]
    if keep: atexit.register(lambda: pickle.dump(made[0].all, open(keep[0], 'wb'), 4))
    sys.exit(main(*[a for a in sys.argv[1:] if not a.startswith('keep=')], kind=Kept))
