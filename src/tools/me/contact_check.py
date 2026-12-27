#!/usr/bin/env python3
"""Two players in contact: the port (body_push.h) against the original's functions, with made-up pairs inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: contact_check.py stances <library> <exe> <ucrtbase.img> <calls to write or -> <frames> <image[@message]>...
       contact_check.py shares|pushes <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
stances: how each player stands and how much room he takes (0x1406F6CE0), in running frames. message: type:degrees:strength of the first user
shares: who gives way (0x140A6D670)
pushes: how far one to three trunk contacts move a player (0x1408C31C0); needs a state in which a player touches another one
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import REGISTRY, MatchFrames, compare, into_a_frame, pesemu
from match_frames import PLAYERS

SHARE, PUSH, STANCE = 0x140A6D670, 0x1408C31C0, 0x1406F6CE0
ACTIONS = (2, 2, 4, 4, 7, 9, 13, 15, 16, 17, 21, 72, 52)
BODY = '10i5f'


class Bodies:
    """What the match keeps of its players, to be overwritten with made-up values. Call it while a frame runs."""

    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        self.m, self.r, self.registry, self.shared = m, r, m.pointer(REGISTRY), m.pointer(m.pointer(PLAYERS) + 2016)
        self.holder, self.teams = m.pointer(self.shared + 24) + 155676, [m.pointer(self.registry + 40 * (161 + team)) for team in (0, 1)]
        self.rate = 54.0                         # frames a second, of every image so far
        self.owner, self.near = 255, [255, 255]

    def put(self, at: int, kind: str, *values) -> None: self.m.write(at, struct.pack('<' + kind, *values))

    def ball(self, among: list[int]) -> None:
        self.owner, self.near = self.r.choice((among[0], among[1], 255, 255)), [self.r.choice((*among[:2], 255, 255, 255)) for _ in 'ab']
        self.put(self.holder, 'i', self.owner), [self.put(team + 120, 'i', near) for team, near in zip(self.teams, self.near)]

    def body(self, p: int, facing: float, copy: int = 0) -> bytes:
        """copy: the player object's own copy of his data"""
        r, put, of = self.r, self.put, lambda table: self.m.pointer(self.registry + table + 40 * p)
        footing, kind, touch, frame, strength = r.choice((0, 0, 0, 4, 4, 5, 6, 6, 1, 2, 3)), r.choice(ACTIONS), r.random() < 0.3, r.randrange(45), r.randint(40, 99)
        marked, moved, radius = r.random() < 0.2, r.random() < 0.5, struct.unpack('<f', struct.pack('<f', r.choice((0.25, 0.25, 0.405, r.uniform(0.2, 0.4)))))[0]
        step, shift = [r.uniform(-0.16, 0.16) for _ in 'xz'], [r.uniform(-0.05, 0.05) for _ in 'xz']
        act = of(6600)
        put(act + 1, 'B', kind), put(act + 8, 'Q', 0x2000 * marked), put(act + 28, 'i', frame), put(act + 60, 'B', touch), put(act + 63, 'B', footing), put(act + 92, 'f', radius), put(of(40 * 0xF3) + 0x70 + 40, 'B', strength)
        heading, place = (facing + r.uniform(-60, 60)) % 360, (r.uniform(-1, 1), 0, r.uniform(-1, 1))
        for his in (of(40 * 0xBF), copy):
            if his: put(his + 1364, 'f', heading), put(his + 1372, '3f', *place), put(his + 1396, '3f', step[0], 0, step[1]), put(his + 1456, 'i', 0), put(his + 1612, '3f', shift[0], 0, shift[1]), put(his + 1633, 'B', moved)
        return struct.pack('<' + BODY, footing, p // 11, strength, frame, touch, marked or kind in (15, 16, 17), kind == 21 and self.owner != p, kind == 52, self.owner == p or self.near[p // 11] == p, self.owner == p,
                           radius, *step, *(x * moved for x in shift))


def shares(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    for _ in range(int(count)):
        a, b = r.sample([p for p in range(22) if p % 11], 2)
        if r.random() < 0.6: b = (b % 11) + (0 if a > 10 else 11)
        bodies.ball([a, b])
        facing = r.uniform(0, 360)
        given = bodies.body(a, facing) + bodies.body(b, facing) + struct.pack('<f', bodies.rate)
        done = m.call(SHARE, bodies.shared, a, b)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        share = struct.pack('<I', done.xmm0 & 0xFFFFFFFF)
        frames.append((given, share))
        seen[round(struct.unpack('<f', share)[0], 1)] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'shares', [frames], '<' + 2 * BODY + 'f', '<f', store)


def pushes(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    trunk = []                                   # head of the list of his trunk's contacts
    def touches() -> bool:
        shapes = m.pointer(m.reg('rcx') + 2040)
        if not shapes: return False
        shape = m.pointer(m.pointer(m.pointer(shapes + 8) + 16))
        if not shape or not m.pointer(shape + 32): return False
        trunk[:] = [m.reg('rcx'), shape + 32]
        return True
    into_a_frame(m, PUSH, touches)
    pesemu.STACK_SIZE //= 2
    player, head = trunk
    own = struct.unpack('<i', m.read(player + 24, 4))[0]
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    records, out, about, flag = (m.synthetic(name, 512) for name in ('contacts', 'push', 'deepest contact', 'gives way'))
    for at in (records, out, about, flag): m.define(at, bytes(512), 'made-up contacts', 'made-up contacts of his trunk and the room for the result')
    match = m.pointer(bodies.registry + 624)
    others = [p for p in range(22) if p % 11 and p != own]
    for _ in range(int(count)):
        n, met = r.choice((1, 1, 2, 3)), r.sample(others, 3)
        if r.random() < 0.7: met[0] = met[0] % 11 + (0 if own > 10 else 11)
        if len(set(met)) < 3: continue
        phase, time = r.choice((1, 2, 3)), r.choice((40, 269, 270, 4000))
        bodies.put(match + 4460, 'i', phase), bodies.put(match + 4508, 'i', time)
        bodies.ball([own, met[0]])
        facing = r.uniform(0, 360)
        given = bodies.body(own, facing, player + 200) + struct.pack('<2if', n, phase == 3 or time < 5 * bodies.rate, bodies.rate)
        for i, p in enumerate(met):
            way, up, depth = r.uniform(0, 2 * math.pi), r.uniform(-0.3, 0.3), r.uniform(0, 0.8)
            away = (math.sin(way) * math.cos(up), math.sin(up), math.cos(way) * math.cos(up))
            given += bodies.body(p, facing) + struct.pack('<4f', depth, *away)
            node, record = records + 128 * i, records + 128 * i + 32
            m.write(node, struct.pack('<QQQ', record, 0, node + 128 if i + 1 < n else 0))
            m.write(record, struct.pack('<hh4Bf3f3f', own, p, 5, 7, 0, 0, depth, 0, 1, 0, *away))
        m.write(head, struct.pack('<Q', records)), m.write(out, bytes(12)), m.write(about, bytes(96)), m.write(flag, bytes(1))
        done = m.call(PUSH, player, out, about, flag)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        frames.append((given, m.read(out, 12)))
        seen['no push' if frames[-1][1] == bytes(12) else 'push'] += 1
    print(dict(seen))
    return compare(library, 'pushes', [frames], '<' + BODY + '2if' + 3 * (BODY + '4f'), '<3f', store)


def stances(library: str, exe: str, crt: str, store: str, count: str, *images: str) -> int:
    sequences, seen = [], collections.Counter()
    for image in images:
        image, _, message = image.partition('@')
        m, frames, now = MatchFrames(exe, image, crt), [], {}
        i32, flt, byte = (lambda at: struct.unpack('<i', m.read(at, 4))[0]), (lambda at: struct.unpack('<f', m.read(at, 4))[0]), (lambda at: m.read(at, 1)[0])
        eax = lambda e: struct.unpack('<i', struct.pack('<I', m.reg('rax') & 0xFFFFFFFF))[0]
        players = {}
        def begins(e) -> None:
            a = m.reg('rcx')
            if not players: players.update({m.pointer(m.pointer(PLAYERS + 8 * p) + 2008): p for p in range(22) if m.pointer(PLAYERS + 8 * p)})
            now.clear(), now.update(a=a, player=players.get(a, 255), before=flt(a + 2852), last=-1, by=255, jump=-1, lands=-1)
        def ends(e) -> None:
            a, p = now['a'], now['player']
            if p > 21: return
            registry, shared = m.pointer(REGISTRY), m.pointer(m.pointer(PLAYERS + 8 * p) + 2016)
            his, info, touch = m.pointer(registry + 40 * 0xBF + 40 * p), m.pointer(registry + 624), m.pointer(shared + 224) + 1574552
            if flt(m.pointer(shared + 184) + 4 * p) <= 0: return    # without a body
            half_line, half_area = flt(m.pointer(registry + 10920)), flt(m.pointer(registry + 10920) + 20)
            wrestles = lambda state: byte(state + 1) == 20 or byte(state + 1) == 21 and 5 <= byte(state + 57) <= 10
            state, by = (lambda q: m.pointer(registry + 6600 + 40 * q)), i32(his + 1552)
            team = m.pointer(registry + 40 * (161 + p // 11))
            keeper = next((q for q in range(11) if byte(info + 5960 + 11 * (p // 11) + q) and not i32(team + 19456 + 4 * q)), 255)
            given = (byte(a + 2761), struct.unpack('<h', m.read(a + 2786, 2))[0], now['last'], now['jump'], now['lands'], byte(a + 10263), i32(info + 4504) - i32(touch + 16), i32(his + 1488), i32(info + 4460), now['by'] == p,
                     now.get('kind', 0) == 15, i32(m.pointer(shared + 24) + 155676) == p, bool(i32(a + 9312) & 0x800), keeper == p % 11, (1 if p < 11 else -1) * flt(a + 8) > half_line and abs(flt(a + 16)) < half_area,
                     bool(i32(a + 9312) & 0x60), wrestles(state(p)), bool(byte(his + 1633)) and by < 22 and by >= 0 and wrestles(state(by)), byte(a + 2828), byte(a + 10215) in (3, 4, 8, 9), now['before'], 54.0)
            frames.append((struct.pack('<20i2f', *given), struct.pack('<if', byte(a + 2823), flt(a + 2852))))
            seen[byte(a + 2823), round(flt(a + 2852), 3)] += 1
        m.on(STANCE, begins), m.on(0x1406F7E0E, ends)
        for at, name in ((0x1406F777F, 'last'), (0x1406F7853, 'last'), (0x1406F7943, 'by'), (0x1406F7CF9, 'jump'), (0x1406F7D1E, 'lands')): m.on(at, lambda e, name=name: now.update({name: eax(e)}))
        m.mu.ctl_flush_tb()
        for _ in range(int(count)):
            if message:
                kind, degrees, strength = message.split(':')
                m.messages[0] = struct.pack('<4BI8x', int(kind, 16), 0, 0, 0, int(degrees) | int(strength) << 9)
            if (end := m.frame()) != 'returned': sys.exit(f'{image}: {end}')
        sequences.append(frames)
    print(dict(sorted(seen.items())))
    return compare(library, 'stances', sequences, '<20i2f', '<if', None if store == '-' else store)


if __name__ == '__main__':
    if len(sys.argv) < 8: sys.exit(__doc__)
    sys.exit({'shares': shares, 'pushes': pushes, 'stances': stances}[sys.argv[1]](*sys.argv[2:]))
