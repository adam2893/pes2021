#!/usr/bin/env python3
"""What the ball touches of the players' bodies (find_body_contacts in ball_collision.h) against the original's physics. Research tool.

usage: body_ball_check.py <library> <exe> <image+state.gz> <ucrtbase.img> <player> <throws> <seed> <rows file>
       body_ball_check.py <library>

A ball is thrown at a part of the player, from a random side and at a random speed, so that it arrives in the frame after the next one; that frame
and one more are compared. The port gets the parts as the original has them before and after the frame and the ball's way; its contacts have to be the
same. The physics keep a ball of their own, which after a contact is not where the game has it; the way starts there. With the library alone the
four recordings of docs/me/slice-c.md in $PES_PRIVATE/me/port-c/body_ball are compared.
"""
from __future__ import annotations

import collections
import ctypes
import math
import os
import pickle
import random
import struct
import sys

from ball_follow import CBlock

PLAYERS = 0x1436F3FC0
BALL_BEGINS, BOUNCES, STEP = 0x140872570, 0x14086D6F0, 0x1418A94F0
NUMBERS = 0x142B45DF0           # of the parts of the finer body
CONTACT = struct.Struct('<hh4B13f')
PHYSICS_RATE = 60
KNOWN = 7                       # throws of the four recordings that differ by a graze of up to 4 mm beside a stronger contact; may only get fewer


def turned(q: tuple, by: list[float]) -> tuple:
    angle = math.hypot(*by)
    x, y, z = (v * (math.sin(angle / 2) / angle if angle else 0) for v in by)
    w, (a, b, c, d) = math.cos(angle / 2), q
    return w * a + x * d + y * c - z * b, w * b - x * c + y * d + z * a, w * c + x * b - y * a + z * d, w * d - x * a - y * b - z * c


class Bodies:
    """The parts of everybody near the ball, each as (kind, part): state, radius, half its length, middle and rotation."""
    def __init__(self, m: MatchFrames):
        self.m, self.before, self.speeds = m, {}, {}
        self.numbers = struct.unpack('<16i', m.read(NUMBERS, 64))

    def read(self, at: int, kind: str) -> tuple: return struct.unpack('<' + kind, self.m.read(at, struct.calcsize('<' + kind)))

    def of(self, player: int) -> dict:
        m = self.m
        P = m.pointer(PLAYERS + 8 * player)
        a, w = m.pointer(P + 2008), m.pointer(m.pointer(P + 2024) + 8)
        shapes, table = m.pointer(w + 16), m.pointer(w + 24)
        fine = self.read(m.pointer(m.pointer(P + 2016) + 184) + 4 * player, 'f')[0] < 1
        parts = {}
        solid = m.read(m.pointer(shapes) + 53, 1)[0]   # only for the four players nearest to the ball
        for i in range(self.read(w + 32, 'i')[0] if solid else 0):
            number, length = self.read(table + 72 * i + 16, 'i')[0], self.read(table + 72 * i + 64, 'f')[0]
            if fine and number != 8: continue
            s = m.pointer(shapes + 8 * i)
            parts[4, number] = self.read(s + 56, 'i')[0], self.read(s + 128, 'f')[0], length / 200, *self.read(s + 60, '3f'), *self.read(s + 84, '4f')
        if fine:
            bodies = m.pointer(m.pointer(m.pointer(m.pointer(a + 2568) + 312) + 24) + 24)
            for i, number in enumerate(self.numbers):
                body = m.pointer(m.pointer(bodies + 8 * i) + 80)
                parts[7, number] = m.read(body + 433, 1)[0] - 1, *self.read(m.pointer(body + 352) + 32, '2f'), *self.read(body + 16, '3f'), *self.read(body + 32, '4f')
                self.speeds[player, number] = self.read(body + 112, '3f'), self.read(body + 128, '3f')
        return parts

    def finer(self) -> dict:
        """Before the physics' step: (player, part) of the finer bodies, as they are and where their speed leads them. A part that is hit yields, so where it is afterwards does not say it."""
        out = {}
        for player in range(22):
            if not self.m.pointer(PLAYERS + 8 * player): continue
            for (kind, number), part in self.of(player).items():
                if kind != 7: continue
                speed, turns = self.speeds[player, number]
                out[player, number] = part, (*part[:3], *(x + v / PHYSICS_RATE for x, v in zip(part[3:6], speed)), *turned(part[6:], [w / PHYSICS_RATE for w in turns]))
        return out

    def moved(self, player: int) -> list:
        """(kind, part, before, now); what was not there before has not moved."""
        now = self.of(player)
        before = self.before.get(player, now)
        self.before[player] = now
        return [(*key, player, before.get(key, now[key]), now[key]) for key in now]


def record(arguments: list[str]) -> list:
    exe, image, crt, player, throws, seed = arguments
    from move_check import MatchFrames
    m, who, r, rows, now = MatchFrames(exe, image, crt), int(player), random.Random(int(seed)), [], {}
    bodies = Bodies(m)
    P = m.pointer(PLAYERS + 8 * who)
    a = m.pointer(P + 2008)

    def throw(_) -> None:
        """At the end of the first frame."""
        ball = m.reg('rcx')
        if now['frame'] != 0: return
        m.write(ball + 100, struct.pack('<6f', *now['from'], *now['velocity'])), m.write(ball + 659, b'\0'), m.write(ball + 660, bytes([m.read(ball + 660, 1)[0] | 1]))

    def step(_) -> None:
        world, now['finer'] = m.reg('rcx'), bodies.finer() if now['frame'] > 1 else {}
        for i in range(bodies.read(world + 24, 'i')[0]):
            body = m.pointer(m.pointer(m.pointer(world + 16)) + 8 * i)
            if m.read(body + 432, 2) == b'\x01\x05': now['start'] = bodies.read(body + 16, '3f')

    def bounces(_) -> None:
        ball = m.reg('rcx')
        place, body = bodies.read(ball + 100, '3f'), m.pointer(ball + 704)
        node, contacts = m.pointer(body + 32) if body else 0, []
        while node:
            c = CONTACT.unpack(m.read(m.pointer(node), CONTACT.size))
            if c[2] in (4, 7): contacts.append(c)
            node = m.pointer(node + 16)
        near = [p for p in range(22) if math.dist(bodies.read(m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) + 8, '3f')[::2], place[::2]) < 4]
        parts = [part if part[0] != 7 else (*part[:3], *now['finer'].get((part[2], part[1]), part[3:])) for p in near for part in bodies.moved(p)]
        limbs = {p: m.read(m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) + 2760 + 220, 64) for p in near}
        if now['frame'] > 1: rows.append({'from': now['start'], 'to': place, 'parts': parts, 'contacts': contacts, 'limbs': limbs})
        now.update(place=place, start=None)

    m.on(BALL_BEGINS, throw), m.on(BOUNCES, bounces), m.on(STEP, step), m.mu.ctl_flush_tb()
    m.checkpoint()
    for n in range(int(throws)):
        bodies.before.clear()
        at = r.choice(list(bodies.of(who).values()))[3:6]
        way, up, speed = r.uniform(0, 2 * math.pi), r.uniform(-0.6, 0.6), r.choice((r.uniform(1, 8), r.uniform(8, 32)))
        ahead = math.cos(up) * math.sin(way), math.sin(up), math.cos(up) * math.cos(way)
        far = 0.15 + speed / 54 * r.uniform(1, 2)   # one step passes before the first frame that counts
        now.update(frame=0, velocity=[speed * x for x in ahead], place=None, start=None)
        now['from'] = [max(p + r.gauss(0, 0.06) - far * x, 0.12 if k == 1 else -99) for k, (p, x) in enumerate(zip(at, ahead))]
        for now['frame'] in range(4):
            if (end := m.frame()) != 'returned': sys.exit('the original stopped: %s' % end)
        m.rewind()
    return rows


def main() -> None:
    library, *arguments = sys.argv[1:]
    recorded = os.path.join(os.environ.get('PES_PRIVATE', 'private-reference'), 'me/port-c/body_ball')
    paths = [os.path.join(recorded, name + '.rows') for name in ('p5', 'p21', 'f5', 'f21')]
    if not arguments and not os.path.exists(paths[0]):
        print('SKIP: no recordings in', recorded)
        sys.exit(77)
    if arguments:
        *arguments, path = arguments
        with open(path, 'wb') as f: pickle.dump(record(arguments), f)
        paths = [path]
    different = 0
    for path in paths:
        with open(path, 'rb') as f: different += compare(library, pickle.load(f))
    print(different, 'throws differ,', KNOWN, 'are known')
    sys.exit(different > KNOWN)


def compare(library: str, rows: list) -> int:
    port = ctypes.CDLL(library).match_port_call
    port.restype = ctypes.c_char_p
    count, off, shown = collections.Counter(), collections.defaultdict(float), 0
    for n, row in enumerate(rows):
        way = struct.pack('<7f', *row['from'], *row['to'], 54.0)
        parts = b''.join(struct.pack('<4i16f', kind, part, player, *now[:3], *before[3:], *now[3:]) for kind, part, player, before, now in row['parts'])
        out = bytearray(4 + CONTACT.size * 64)
        buffers = [ctypes.create_string_buffer(bytes(b), len(b)) for b in (way, parts, out)]
        error = port(b'body_contacts', (CBlock * 3)(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(3))
        if error: sys.exit(error.decode())
        raw = buffers[2].raw
        ours = [CONTACT.unpack_from(raw, 4 + CONTACT.size * i) for i in range(struct.unpack_from('<i', raw)[0])]
        theirs = row['contacts']
        key = lambda c: (c[1], c[2], c[3])   # player, kind, part
        a, b = {key(c): c for c in theirs}, {key(c): c for c in ours}
        count['frames'] += 1
        count['with contacts'] += bool(theirs)
        count['contacts'] += len(theirs)
        # A ball that is in a part at the start and leaves it is not always listed; the bounce takes no notice of such a contact. The same for less than a millimetre.
        ends = {(kind, player, part): [x - y for x, y in zip(now[3:6], before[3:6])] for kind, part, player, before, now in row['parts']}
        leaves = lambda c: sum((q - p - m) * n for p, q, m, n in zip(row['from'], row['to'], ends[c[2], c[1], c[3]], c[10:13])) > 0 or c[6] < 1e-3
        odd = [c for k, c in {**a, **b}.items() if (k in a) != (k in b)]
        wrong = any(not leaves(c) for c in odd)
        count['another set'] += wrong
        count['one list has a contact without effect'] += not wrong and bool(odd)
        count['another order'] += not odd and [key(c) for c in theirs] != [key(c) for c in ours]
        for k in a.keys() & b.keys():
            for name, i, j in (('gap', 6, 7), ('place', 7, 10), ('normal', 10, 13), ('object', 13, 16), ('velocity', 16, 19)):
                d = max(abs(x - y) for x, y in zip(a[k][i:j], b[k][i:j]))
                off[name] = max(off[name], d)
                if name == 'gap' and d > 1e-3: wrong = True; count['another gap'] += 1
        if wrong and shown < 8:
            shown += 1
            print('frame', n, 'ball', ' '.join('%.3f' % x for x in row['from'] + row['to']))
            for name, contacts in (('original', theirs), ('port', ours)):
                for c in contacts: print('   %-8s' % name, key(c), 'gap %.4f place (%.3f %.3f %.3f) normal (%.3f %.3f %.3f) object (%.3f %.3f %.3f) velocity (%.4f %.4f %.4f)' % c[6:])
    print(dict(count), 'largest differences', {k: '%.6f' % v for k, v in off.items()})
    return count['another set'] + count['another gap']


if __name__ == '__main__': main()
