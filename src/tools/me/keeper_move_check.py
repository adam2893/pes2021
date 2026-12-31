#!/usr/bin/env python3
"""The port of a goalkeeper's own way of moving against the original function, with made-up situations in memory images of matches. Research tool.

As move_check.py, for the goalkeepers: the whole frame of movement (0x1406B8340) runs, which asks 0x140708750 whether he moves like this and then calls
0x140714AD0. Compared are what he keeps, random numbers included, and what the frame asks of the body. The step of his clip and the places of his feet are made
up. The planting of the feet (0x1407132D0) is not ported and left out.

usage: keeper_move_check.py <library> <exe> <image> <ucrtbase.img> <cases> [seed] [case to print] [addresses to watch, hexadecimal, with commas] [store=<file>]
"""
from __future__ import annotations

import collections
import ctypes
import math
import os
import re
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2, UC_X86_REG_XMM3

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from move_check import CONSTANTS, FRAME, GENERATOR, KEPT, MatchFrames, OBJECT, ORDER, PATH, PLAYERS, CBlock, Case, Makers, get, into_a_frame, write_calls  # noqa: E402

PITCH, NONE = 72, 4389
KEEPS = ((13220, 'i', 'phase'), (13224, 'i', 'last frame'), (13228, 'i', 'began'), (13232, 'i', 'hold'), (13240, 'B', 'turns'), (13244, 'f', 'turn goal'), (13248, 'f', 'way to'), (13256, 'f', 'kmh'),
         (13260, 'B', 'turned'), (13261, 'B', 'linked'), (13264, 'i', 'fits until'), (13268, 'h', 'k clip'), (13270, 'h', 'k clip before'), (13272, 'f', 'seconds'), (13276, 'f', 'seconds before'),
         (13280, 'h', 'direction'), (13282, 'h', 'direction before'), (13284, 'h', 'gait'), (13286, 'h', 'gait before'), (13288, 'i', 'changed'), (13292, 'B', 'ahead only'), (13296, 'i', 'waited'),
         (13300, 'f', 'drift x'), (13304, 'f', 'drift y'), (13308, 'f', 'drift z'), (13312, 'B', 'paced'), (13336, 'h', 'idle clip'), (13356, 'B', 'moves'), (13496, 'h', 'link kind'))
RESULTS = (('moves', 'i'), ('has speed class', 'i'), ('speed class', 'i'), ('has clip', 'i'), ('clip', 'i'), ('mirrored', 'i'), ('fade', 'f'), ('speed', 'f'), ('from', 'f'), ('has facing', 'i'), ('facing', 'f'),
           ('has spin', 'i'), ('spin to', 'f'), ('spin frames', 'i'), ('with clip', 'i'), ('ends', 'i'), ('has step', 'i'), ('x', 'f'), ('y', 'f'), ('z', 'f'), ('has clip speed', 'i'), ('clip speed', 'f'),
           ('asked clip', 'i'), ('asked seconds', 'f'), ('lean', 'f'), ('lean 2', 'f'))
TABLES = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../game/match/keeper_move_tables.cpp')


def number(bits: int) -> float: return struct.unpack('<f', struct.pack('<I', bits & 0xffffffff))[0]


class KeeperCase(Case):
    def record(self) -> None:
        m = self.m
        asked: dict[str, object] = {}
        self.asked, self.feet, self.step = asked, {}, (0.0, 0.0, 0.0)
        x = lambda register: number(m.mu.reg_read(register))
        stack = lambda n, kind: get(m.read(m.reg('rsp') + 8 + 8 * n, 4), 0, kind)
        short = lambda v: struct.unpack('<h', struct.pack('<H', v & 0xffff))[0]
        def clip(e) -> None:       # (P, clip, start, mirrored, speed, fade, how)
            asked['clip'] = short(m.reg('rdx')), int(bool(m.reg('r9') & 0xff)), stack(5, 'f'), stack(4, 'f'), x(UC_X86_REG_XMM2)
            m.write(m.reg('rcx') + 2784, struct.pack('<H', m.reg('rdx') & 0xffff))
            m.write(m.reg('rcx') + 9330, bytes([m.reg('r9') & 0xff]))
            m.write(m.reg('rcx') + 9320, struct.pack('<f', stack(4, 'f')))
        def spin(e) -> None: asked['spin'] = x(UC_X86_REG_XMM2), m.reg('r9') & 0xffffffff, stack(4, 'i') & 0xff
        def face(e) -> None:
            asked['facing'], asked['spin'] = x(UC_X86_REG_XMM1), (x(UC_X86_REG_XMM1), 1, 0)
            m.write(m.reg('rcx') + 32, struct.pack('<f', x(UC_X86_REG_XMM1)))
        def glide(e) -> None:
            to, at = struct.unpack('<3f', self.vector(m.reg('rdx'))), struct.unpack('<3f', self.vector(m.reg('rcx') + 8))
            asked['step'] = to, at
        def own_step(e) -> None:
            asked['asked'] = short(stack(4, 'i')), stack(5, 'f')
            m.write(m.reg('rdx'), struct.pack('<3f', *self.step))
            e.reg('rax', m.reg('rdx'))
        def joint(e) -> None:
            place = self.feet.get(m.reg('r8') & 0xffffffff, (0.0, 1.0, 0.0))
            m.write(m.reg('rdx'), struct.pack('<3f', *place))
            e.reg('rax', m.reg('rdx'))
        recorders = {0x1406F0F70: clip, 0x141EB35A0: spin, 0x141EB5760: face, 0x141EB5B30: glide, 0x141AFDF10: own_step, 0x141EB51A0: joint,
                     0x1406F4E60: lambda e: asked.update(speed=x(UC_X86_REG_XMM1)), 0x141EB33C0: lambda e: asked.update(ends=1), 0x1406FAE50: lambda e: e.reg('rax', self.made['led']),
                     0x1406FB4C0: lambda e: asked.update(lean=x(UC_X86_REG_XMM1)), 0x1406FB820: lambda e: asked.update(lean_2=x(UC_X86_REG_XMM1))}
        for address in (0x141EB3AE0, 0x1406CBB40, 0x1406D1760, 0x1406F0AA0, 0x1406E5F70, 0x1407132D0): recorders[address] = lambda e: None
        for address, call in recorders.items(): m.replace(address, call)
        m.mu.ctl_flush_tb()

    def more(self, i: int, a: int) -> bytes:
        w24, touch = (self.m.pointer(self.m.pointer(a + 2744 + 0x3008) + at) for at in (24, 224))
        touch += 1574552
        team, info = 1 if 10 < i < 22 else 0, self.info
        taker = self.i(info + 5948)
        his = self.action(taker) if 0 <= taker < 22 else 0
        half = lambda at: struct.unpack('<H', self.m.read(at, 2))[0]
        out = struct.pack('<i3f', self.call(0x140A62690, self.world, team)[0] & 0xffffffff == i, self.f(w24 + 149572 + (0 if team else 88)), self.call(0x14044E0D0, w24, i)[1], self.f(w24 + 149460 + 4 * i) + 180.0)
        out += struct.pack('<8i', self.i(touch + 28), self.b(touch + 45) != 0, self.i(info + 4520) == 0, self.i(info + 4508), taker, *((self.b(his + 1), half(his + 26), half(his + 28)) if his else (0, 0, 0)))
        out += struct.pack('<3i3f', self.call(0x140A6E6B0, self.player_data(i))[0] & 0xff != 0, self.made['led'], self.b(a + 2824), *self.step)
        clips = [(get(self.m.read(a + 852 + 20 * n, 2), 0, 'h'), self.b(a + 856 + 20 * n) != 0, self.f(a + 860 + 20 * n)) for n in range(self.i(a + 1056))]
        return out + struct.pack('<i', len(clips)) + b''.join(struct.pack('<iif', *c) for c in clips)


class KeeperMakers(Makers):
    TASKS = (0, 2, 5, 5, 5, 17, 52, 62, 62, 63, 77, 77, 85)

    def __init__(self, c: KeeperCase, seed: int) -> None:
        super().__init__(c, seed)
        text = open(TABLES).read()
        rows = text[text.index('constexpr Steps kUpright'):text.index('kLinks[]')]
        self.rows = sorted({int(x) for x in re.findall(r'\b\d{2,4}\b', rows)} - {NONE})
        self.links = [(int(x), float(turn), float(kmh), float(way)) for x, turn, kmh, way in
                      re.findall(r'^    \{(\d+), \d+, \d+, \d+, [-\d.]+f, [-\d.]+f, ([-\d.]+)f, ([-\d.]+)f, [-\d.]+f, ([-\d.]+)f', text, re.M)]
        self.special = [1780, 1781, 1858, 1859, 3009, 3054, 3106, 1747, 1779, 1834, 1838, 1864, 2265, 2849, 2850, 2851, 2852, 2871, 3264, 3265, 1861, 1863, 1888, 3044, 3658, 1060, 1860, 1842, 3079, 3173, 3989, 3990]

    def clip(self) -> tuple[int, float, float]:
        """With the km/h and the way it goes, for a link."""
        what = self.r.random()
        if what < 0.45: return self.some(*self.rows), -1.0, 0.0
        if what < 0.85:
            clip, _, kmh, way = self.some(*self.links)
            return clip, kmh, way
        return self.some(*self.special), -1.0, 0.0

    def keeper(self, i: int) -> None:
        c, r, a = self.c, self.r, self.a
        now = c.i(c.info + 4504)
        c.made['led'] = int(r.random() < 0.2)
        shared = c.m.pointer(a + 2744 + 0x3008)
        w24, touch = c.m.pointer(shared + 24), c.m.pointer(shared + 224) + 1574552
        team = 1 if i > 10 else 0
        self.put(w24 + 149572 + (0 if team else 88), 'f', self.some(5.0, 17.9, 18.0, 40.0, 500.0))
        near = self.some(r.uniform(1, 12), r.uniform(12, 25), r.uniform(20, 90))
        ranked = lambda ranks: 8 * (c.b(w24 + ranks + i) + 11 * team)     # tables of a team by rank
        self.put(w24 + 0x24710 + ranked(0x247BE), 'f', near * near)
        c.made['team_frames'] = self.some(0, 10, 20, 40, 70, 100, 200)
        self.put(w24 + 0x24844 + ranked(0x248F2), 'f', float(c.made['team_frames']))
        self.put(w24 + 149460 + 4 * i, 'f', r.uniform(0, 360))
        restart = self.some(0, 0, 1, 5, 5, 6)     # that the touch was: the only writer (0x140A17B30) gives a kind only together with the mark
        self.put(touch + 28, 'i', restart), self.put(touch + 45, 'B', restart != 0)
        self.put(c.info + 4520, 'i', self.some(0, 0, 0, 1, 2))
        self.put(c.info + 4508, 'i', self.some(0, 3, 100, 4000))
        self.put(c.info + 5460, 'i', self.some(0, 0, 0, 1, 5, 5, 6 if r.random() < 0.1 else 2))
        taker = self.some(255, r.randrange(22))
        self.put(c.info + 5948, 'i', taker)
        if taker < 22:
            self.put(c.action(taker) + 1, 'B', self.some(54, 54, 3, 8))
            begun = r.randrange(0, 40)
            self.put(c.action(taker) + 26, 'HH', begun, self.some(0, begun + r.randrange(0, 120)))
        data = c.player_data(i)
        self.put(data + 4, 'B', self.some(0, 0, 1, 2))
        self.put(a + 2824, 'i', self.some(0, 1, 1, 3, 3, 3, 4, 5, 2))
        self.put(a + 2760, 'BBBB', *(self.some(3, 3, 3, 3, 3, 2, 74),) * 2, *(self.some(3, 3, 5, 2, 21, 56, 60, 69, 74),) * 2)

        # where he is and how he goes
        clip, clip_kmh, clip_way = self.clip()
        facing, side = c.f(a + 32), -1 if r.random() < 0.5 else 1
        place = [side * self.some(r.uniform(46, 53.5), r.uniform(20, 52.5)), 0.0, self.some(r.uniform(-4, 4), r.uniform(-25, 25))]
        kmh = self.some(0.0, r.uniform(0, 5), r.uniform(4, 9), r.uniform(8, 15), r.uniform(12, 33)) if clip_kmh < 0 or r.random() < 0.3 else clip_kmh * r.uniform(0.8, 1.3)
        mirrored = r.randrange(2)
        way = r.uniform(0, 360) if clip_kmh < 0 and r.random() < 0.5 else facing + self.angle(-clip_way if mirrored else clip_way, self.some(5, 40))
        length, faster = kmh * 1000 / 3600 / c.rate, self.some(1.0, r.uniform(0.7, 1.4))
        step = length * math.sin(math.radians(way)), 0.0, length * math.cos(math.radians(way))
        self.put(a + 8, '3f', *place)
        self.put(a + 20, '3f', *(p - s for p, s in zip(place, step)))
        self.put(a + 764, '3f', *(s * faster for s in step))
        turn = math.radians(facing)
        for joint, x in ((3, 0.12), (6, -0.12)):
            x, y, z = x + r.gauss(0, 0.15), self.some(0.08, 0.1, r.uniform(0.05, 0.5)), r.gauss(0, 0.2)
            c.feet[joint] = tuple(get(struct.pack('<f', v), 0, 'f') for v in (place[0] + x * math.cos(turn) + z * math.sin(turn), y, place[2] - x * math.sin(turn) + z * math.cos(turn)))
            self.put(a + (1300 if joint == 3 else 1312), '3f', *c.feet[joint])
        c.step = tuple(get(struct.pack('<f', v), 0, 'f') for v in ((lambda k, w: (k * math.sin(w), 0.0, k * math.cos(w)))(self.some(0.0, 0.02, r.uniform(0, 0.15)), r.uniform(0, 6.28))))
        self.put(a + 2784, 'h', clip)
        self.put(a + 9330, 'B', mirrored)
        seconds = c.made['elapsed'] / c.rate if r.random() < 0.9 else 0.0
        clips = [(clip, mirrored, seconds)] * (r.random() < 0.9) + [(self.clip()[0], r.randrange(2), r.uniform(0, 1.5)) for _ in range(r.randrange(3))]
        for n, (what, side_of_it, at) in enumerate(clips): self.put(a + 852 + 20 * n, 'hhBBBBf', what, 0, side_of_it, 0, 0, 0, at)
        self.put(a + 1056, 'i', len(clips))

        # what he keeps
        known = r.random() < 0.8
        k_clip, before = clip if known else NONE, self.some(NONE, clip, self.clip()[0], self.clip()[0])
        self.put(a + 13220, 'iiii', self.some(0, 1, 1, 1, 2, 2), now - self.some(0, 1, 1, 1, 1, 1, 1, 1, 2, 3, 10, 13, 14, 100), now - self.some(5, 26, 27, 300), self.some(0, 0, 1, 2, 4, 6, 11, 20))
        self.put(a + 13240, 'B', r.randrange(2))
        self.put(a + 13244, 'fff', r.uniform(0, 360), r.uniform(0, 360), 0.2)
        self.put(a + 13256, 'f', kmh * r.uniform(0.8, 1.2))
        self.put(a + 13260, 'BB', r.random() < 0.3, r.random() < 0.3)
        self.put(a + 13264, 'i', self.some(0, 0, 0, 1, 5))
        self.put(a + 13268, 'hhff', k_clip, before, r.uniform(0, 0.6), r.uniform(0, 0.6))
        self.put(a + 13280, 'hhhh', self.some(-1, *range(8)), self.some(-1, *range(8)), self.some(-1, 0, 1, 2, 3), self.some(-1, 0, 1, 2, 3))
        self.put(a + 13288, 'i', now - self.some(1, 1, 2, 3, 9, 30))
        self.put(a + 13292, 'B', r.random() < 0.2)
        self.put(a + 13296, 'i', self.some(0, 0, 1, 4, 5, 11, 40, -1))
        drift, off = min(1.0, kmh / 28.0), math.radians(way + r.gauss(0, 15))
        self.put(a + 13300, '3f', drift * math.sin(off), 0.0, drift * math.cos(off))
        self.put(a + 13312, 'B', r.random() < 0.7)
        self.put(a + 13336, 'h', self.some(NONE, NONE, 2850, 3264))
        self.put(a + 13356, 'B', r.random() < 0.8)
        self.put(a + 13496, 'h', self.some(-1, 0, 1, 5))
        self.place, self.way = place, way
        self.sprints = False

    def order(self) -> bytes:
        r, out = self.r, bytearray(super().order())
        put = lambda at, kind, *v: struct.pack_into('<' + kind, out, at, *v)
        put(0, 'i', self.some(*self.TASKS))
        put(88, 'ii', self.some(0, 0, 1, 1, 2, 2, 3, 3, 3, 4, 4, 5, 5, 6, 6, r.randrange(9)), self.some(0, 1, 2, 3, 4, 4, 5))
        put(1513, 'B', r.random() < 0.1)
        if r.random() < 0.5:
            way, far = r.uniform(0, 6.283), self.some(0.1, 0.3, 0.45, 0.7, 1.2, 1.8, 3.0, 4.5)
            put(32, '3f', self.place[0] + far * math.sin(way), 0.0, self.place[2] + far * math.cos(way))
        target = struct.unpack_from('<3f', out, 32)
        ends = self.some(0.0, 0.0, 0.5, 3.0)
        data = self.c.player_data(self.i)
        self.put(data + (12 * (self.c.b(data + 4) + 1) if self.c.b(data + 4) else 8), '3f', target[0] + r.uniform(-ends, ends), 0.0, target[2] + r.uniform(-ends, ends))
        return bytes(out)


def theirs(c: KeeperCase, moves: bool) -> dict[str, object]:
    """What the recorders got, in the form of RESULTS."""
    a, out = c.asked, dict.fromkeys(name for name, _ in RESULTS)
    clip, spin, step = a.get('clip'), a.get('spin'), a.get('step')
    out.update({'moves': int(moves), 'has clip': int(clip is not None), 'has facing': int('facing' in a), 'has spin': int(spin is not None), 'ends': a.get('ends', 0), 'has step': int(step is not None),
                'has clip speed': int('speed' in a), 'facing': a.get('facing'), 'clip speed': a.get('speed'), 'lean': a.get('lean'), 'lean 2': a.get('lean_2')})
    if clip: out.update(zip(('clip', 'mirrored', 'fade', 'speed', 'from'), clip))
    if spin: out.update(zip(('spin to', 'spin frames', 'with clip'), spin))
    if step: out.update(zip('xyz', zip(*step)))
    if 'asked' in a: out.update(zip(('asked clip', 'asked seconds'), a['asked']))
    return out


def same(name: str, x: object, y: object) -> bool:
    if x is None or x == y: return True
    if isinstance(x, tuple): return abs(x[0] - (x[1] + y)) <= 4e-6   # the original gives the place, which is rounded once more
    return isinstance(x, float) and x != x and y != y


def main() -> None:
    library, exe, image, crt, cases = sys.argv[1:6]
    seed, shown = int(sys.argv[6]) if len(sys.argv) > 6 else 1, int(sys.argv[7]) if len(sys.argv) > 7 else -1
    watched = [int(x, 16) for x in sys.argv[8].split(',')] if len(sys.argv) > 8 and '=' not in sys.argv[8] else []
    store = next((x[6:] for x in sys.argv[8:] if x.startswith('store=')), '')
    stored: list[tuple[list[bytes], list[bytes]]] = []
    port = ctypes.CDLL(os.path.abspath(library)).match_port_call
    port.restype = ctypes.c_char_p
    m = MatchFrames(exe, image, crt)
    into_a_frame(m)
    c = KeeperCase(m)
    c.record()
    make = KeeperMakers(c, seed)
    request, talks = m.synthetic('request', 4096), [False]
    m.define(request, bytes(4096), 'request', 'made up here')
    for address in watched:
        m.on(address, lambda e, address=address: talks[0] and print('  at %#x: next %d %d from %.6g latest %.6g; %s xmm %s' % (address, *struct.unpack('<ifff', m.read(make.a + 13316, 16))[:1], m.read(make.a + 13313, 1)[0], c.f(make.a + 13320), c.f(make.a + 13328), ' '.join('%s=%x' % (n, m.reg(n)) for n in ('rax', 'rcx', 'rdx', 'r8', 'r9')),
                                                                                           ' '.join('%.7g' % number(m.mu.reg_read(x)) for x in (UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2, UC_X86_REG_XMM3)))))
    if watched: m.mu.ctl_flush_tb()
    counts, wrong, examples = collections.Counter(), collections.Counter(), {}
    clips: collections.Counter[int] = collections.Counter()
    for n in range(int(cases)):
        i = make.i = make.r.choice((0, 11)) if make.r.random() < 0.97 else make.r.randrange(1, 11)
        make.a = a = m.pointer(m.pointer(PLAYERS + 8 * i) + 2008)
        kept = m.read(a, OBJECT)
        try:
            make.surroundings(i)
            make.player(i, 3)
            make.keeper(i)
            order = make.order()
            m.write(request, order)
            c.put(request + 2152, 'Q', c.player_data(i))   # his planned way
            given = m.read(a, OBJECT)
            blocks = [given, order, c.facts(i, c.neighbours()), m.read(c.path, PATH), given[GENERATOR:GENERATOR + 4], bytes(4 * len(RESULTS)), CONSTANTS, c.more(i, a), m.read(m.pointer(c.registry + 10920), PITCH)]
            buffers = [ctypes.create_string_buffer(b, len(b)) for b in blocks]
            error = port(b'keeper_move', (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
            if error: raise RuntimeError('port: ' + error.decode())
            c.asked.clear()
            talks[0] = n == shown
            r = m.call(FRAME, a, request, max_insns=5_000_000)
            talks[0] = False
            if not r.ok:
                counts['not run: ' + r.stop[:80]] += 1
                continue
            after, ours, kept_by_us = m.read(a, OBJECT), dict(zip((name for name, _ in RESULTS), struct.unpack('<' + ''.join(kind for _, kind in RESULTS), buffers[5].raw))), buffers[0].raw
            moves = after[13356] != 0
            values = [(name, get(after, at, kind), get(kept_by_us, at, kind)) for at, kind, name in KEEPS]
            if moves:
                values += [(name, get(after, at, kind), get(kept_by_us, at, kind)) for at, kind, name in KEPT]
                values += [(name, x, ours[name]) for name, x in theirs(c, moves).items()] + [('random', m.read(a + GENERATOR, 4), buffers[4].raw)]
            else:
                values += [('moves here', 0, ours['moves']), ('speed class', get(after, 9306, 'b'), ours['speed class'] if ours['has speed class'] else get(given, 9306, 'b'))]
            differ = [name for name, x, y in values if not same(name, x, y)]
            if n == shown:
                print('player', i, 'made', c.made, 'order', struct.unpack_from('<i', order), struct.unpack_from('<4i', order, 84), 'action', given[2761], given[2763], 'clip', get(given, 2784, 'h'), given[9330],
                      'kept', [get(given, at, kind) for at, kind, _ in KEEPS])
                print('\n'.join('%-16s %r %r%s' % (*v, '' if same(*v) else '   <--') for v in values))
            if differ:
                wrong[', '.join(differ[:4])] += 1
                examples.setdefault(', '.join(differ[:4]), 'case %d: %s' % (n, '; '.join('%s %.12r/%.12r' % v for v in values if not same(*v))[:170]))
            else:
                counts['equal, he moves like this' if moves else 'equal, he moves like the others'] += 1
                if moves and 'clip' in c.asked: counts['a new clip'] += 1; clips[c.asked['clip'][0]] += 1
                if store: stored.append((blocks, [x.raw for x in buffers]))
        finally:
            make.restore()
            m.write(a, kept)
    if store: write_calls(store, {'keeper_move': [list(zip(*one)) for one in stored]})
    print(', '.join('%s: %d' % x for x in sorted(counts.items())), '; different clips:', len(clips), '; different:', wrong.total())
    for text, count in wrong.most_common(14): print('%5d  %s | %s' % (count, text, examples[text]))
    sys.exit(bool(wrong))


if __name__ == '__main__':
    main()
