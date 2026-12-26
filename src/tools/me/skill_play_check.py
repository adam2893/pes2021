#!/usr/bin/env python3
"""How a skill move is played, by the port and by the original: single frames of the action, each from a made-up situation.

The image is stopped and changed as for skill_check.py. The original chooses a movement for a made-up order; its action (0x1407D79A0) begins it, and goes on
from some later moments of the clip, each with the ball, the stick, the owner and the order as chance has them. After every call the port does the same from
what the memory held before it, and what they ask of the body and the ball, what they keep and the random numbers are compared. At a touch the original is
also asked for the kick as the ball takes it (0x1407D74A0). Research tool (docs/me/slice-b.md, B8).

usage: skill_play_check.py <library> <exe> <image>[+<state>] <ucrtbase.img> <player> <cases> <commands|tricks|all|n,n,...> [seed] [workers=<n>] [only=<case>,...] [show=<case>,...] [store=<file>]
"""
from __future__ import annotations

import math
import struct
import sys

import kick_check
import trap_check
from dribble_check import KICK, OBJECT, ORDER, DribbleCase
from dribble_check import OWN as DRIBBLE_OWN
from kick_check import SITUATION, call_port
from kick_live import RESULT, Asked, alike, of_the_body, ours
from move_check import CONSTANTS as MOVE_CONSTANTS
from move_check import GENERATOR, INFO, PATH, get
from port_check import EMPTY_RECORD, KICK_RECORD
from skill_check import CHOOSE, COMMANDS, Skills
from trap_check import ACTION_DATA, REQUEST

STEP, TAKES, OWN, KICKS = 0x1407D79A0, 0x1407D74A0, 256, 0x1404309C0
TOUCH_FRAME, TOUCHES, MOTIONS, SPEED = 0x1406B03D0, 0x1406B0250, 0x1406B0ED0, 0x141AF33A9
OWNED = ((8, 'i', 'trick'), (12, 'i', 'number'), (16, 'f', 'turn'), (20, 'i', 'pace'), (24, 'h', 'row'), (26, 'B', 'column'), (27, 'B', 'repeats'), (28, 'B', 'skipped'), (29, 'b', 'turns at'), (30, 'B', 'has ball'),
         (31, 'B', 'took over'), (36, 'i', 'drawn for'), (40, 'i', 'drawn'), (44, 'B', 'drawn side'), (45, 'b', 'drawn column'), (48, 'f', 'play speed'), (52, 'f', 'strength'), (56, 'f', 'touch facing'),
         (64, 'f', 'facing after'), (68, 'f', 'aim'))
KEPT = ((9308, 'b', 'step'), (9309, 'b', 'step before'), (9311, 'b', 'turn class'), (9329, 'B', 'touch'), (9330, 'B', 'mirrored'), (3044, 'f', 'asked way'), (9340, 'f', 'way before'))


class Reader(Asked):
    touch_part = DribbleCase.touch_part

    def __init__(self, m, action: int) -> None:
        super().__init__(m, action)
        self.a = action
        m.on(KICKS, lambda e: self.asked.update(kicks=True) if m.reg('rcx') == action + 9672 else None)


class Played(Skills):
    def __init__(self, *arguments) -> None:
        kick_check.KickCase = Reader
        super().__init__(*arguments)
        m, c, places = self.m, self.b.c, []
        m.on(SPEED, lambda e: places.append(m.reg('rax') + 8 * m.reg('rcx') + 0x14))
        c.call(0x141AF3330, c.anim, 0, 0)
        self.speed_at = places[0]
        self.record_at = m.synthetic('kick record', 1024)
        m.define(self.record_at, bytes(1024), 'kick record', 'made up here')
        self.b.begin()

    def tell(self, n: int, shown: bool) -> None: self.shown = shown

    def later(self) -> None:
        """Some moment of the clip, often one in which he touches the ball."""
        m, c, r, a, put = self.m, self.b.c, self.b.make.r, self.b.action, self.b.make.put
        clip, touch = get(m.read(a + 2784, 2), 0, 'h'), c.b(a + 9329)
        info = c.call(MOTIONS)[0]
        speed = get(struct.pack('<f', self.some(1.0, 1.0, r.uniform(0.9, 1.2))), 0, 'f')
        moment = r.uniform(0.0, 1.3)
        if touch < c.call(TOUCHES, info, clip & 0xffffffff, 0)[0] & 0xff and r.random() < 0.6:
            frame = c.call(TOUCH_FRAME, info, clip & 0xffff, 0, touch, 0, floats=(None, None, 1.0))[0] & 0xffff
            moment = max(0.0, frame / c.rate + self.some(-1, -1, 0, 1) * r.uniform(0, 1.2) / c.rate)
        c.seconds, c.clip_speed = get(struct.pack('<f', moment), 0, 'f'), speed
        put(a + 852, 'h', clip), put(a + 860, 'f', c.seconds), put(self.speed_at, 'f', speed), put(a + 14168, 'f', speed)
        put(a + 1240, 'i', self.some(0, 0, 0, 2)), put(a + 1072, 'i', self.some(0, 0, 2))
        put(a + 32, 'f', self.b.make.angle(c.f(a + 32), self.some(0, 5, 40)))
        put(self.own + 30, 'B', r.random() < 0.85), put(self.own + 31, 'B', r.random() < 0.2)

    def around(self) -> None:
        """The ball near him, its owner, and what he is asked to do."""
        m, c, r, a, i, put = self.m, self.b.c, self.b.make.r, self.b.action, self.b.i, self.b.make.put
        place, facing = struct.unpack('<3f', m.read(a + 8, 12)), c.f(a + 32)
        angle, x, z = math.radians(facing), r.gauss(0, 0.35), r.uniform(-0.2, 1.3)
        data, back = bytearray(m.read(c.path + 136, 40 * 250)), r.randrange(4)
        ball = struct.unpack_from('<3f', data, 40 * back)
        off = place[0] + x * math.cos(angle) + z * math.sin(angle) - ball[0], place[2] - x * math.sin(angle) + z * math.cos(angle) - ball[2]
        for at in range(0, len(data), 40):
            px, py, pz = struct.unpack_from('<3f', data, at)
            struct.pack_into('<3f', data, at, px + off[0], py, pz + off[1])
        m.write(c.path + 136, bytes(data))
        put(m.pointer(m.pointer(a + INFO + 0x3008) + 24) + 0x2601C, 'i', self.some(i, i, i, i, i, 255, r.randrange(22)))
        request = m.pointer(a + REQUEST)
        way = self.b.make.angle(facing, self.some(5, 30, 90, 180))
        still = r.random() < 0.25
        put(request + 4, 'i', self.some(2, 4, 4, 4, 5, 18)), put(request + 20, '3f', place[0] + 5, 0.0, place[2] + 5)
        put(request + 32, '3f', *(place if still else (place[0] + 5 * math.sin(math.radians(way)), 0.0, place[2] + 5 * math.cos(math.radians(way)))))
        put(request + 80, 'i', 0), put(request + 100, 'i', self.some(0, 0, 0, 1, 2)), put(request + 1475, 'BB', r.random() < 0.1, r.random() < 0.1), put(request + 1488, 'f', -1.0)
        put(request + 1492, 'f', -1.0 if still else way), put(request + 1508, 'f', 0.0 if still else self.some(0.3, 0.55, 0.71, 1.0)), put(request + 2116, 'i', 151)
        put(request + 2132, 'f', r.choice((0.5, r.random()))), put(request + 2152, 'Q', self.record_at), put(request + 2160, 'Q', c.path), put(request + 2169, 'B', r.random() < 0.1)
        put(self.record_at + 1508, 'f', c.f(a + 32) if still else way)


def play(s: Played, port, numbers) -> list:
    m, c, i, r, a, put, own = s.m, s.b.c, s.b.i, s.b.make.r, s.b.action, s.b.make.put, s.own
    number, angle, facing = r.choice(numbers), s.b.make.angle, s.b.make.facing
    order = struct.pack('<ii2B2x3f3bx', number, number, r.randrange(2), r.randrange(2), angle(facing, s.some(20, 90, 180)), 0.0, r.uniform(0, 1), 0, 0, 0)
    m.write(s.scratch, order), m.write(s.scratch + 64, bytes(4)), m.write(s.scratch + 80, struct.pack('<2i4i3iB3x', 151, 151, 0, 4, 3045, 18, 0, 0, 0, 0))
    run = m.call(CHOOSE, own, a, c.path, s.scratch, s.scratch + 64, s.scratch + 80, max_insns=100_000_000)
    if not run.ok: return [('', run.stop, None, None)]
    trick = c.i(s.scratch + 80)
    if not run.rax & 0xff or trick == 151:
        s.counts['no movement'] += 1
        return []
    m.write(own + 72, m.read(s.scratch + 80, 40))
    put(own + 112, 'i', 0), put(a + 2763, 'B', c.b(a + 2761)), put(a + 2760, 'BB', 18, 18), put(a + 9308, 'B', 0)
    empty_at, out = s.scratch + 128, []
    m.call(EMPTY_RECORD, s.record_at + 512 - 400)
    empty = m.read(s.record_at + 512 - 400, KICK_RECORD)
    for n in range(5):
        if n: s.later()
        s.around()
        c.made['elapsed'] = int(c.rate * c.seconds + 0.5)
        request = m.pointer(a + REQUEST)
        given, kept = m.read(a, OBJECT), m.read(own, OWN)
        dribble = c.call(ACTION_DATA, a + 3136, 4)[0]
        blocks = [given, m.read(request, 2304).ljust(ORDER, b'\0'), c.facts(i, c.neighbours()), m.read(c.path, PATH), given[GENERATOR:GENERATOR + 4], bytes(SITUATION), MOVE_CONSTANTS, *s.constants, s.seen(), s.b.pitch,
                  kept, DribbleCase.more_facts(c, i), m.read(dribble, DRIBBLE_OWN), empty]
        m.write(empty_at, struct.pack('<Q', request))
        c.asked.clear()
        run = m.call(STEP, own, a, empty_at, max_insns=100_000_000)
        theirs = dict(c.asked)
        what = 'trick %d clip %d step %d touch %d at %d' % (trick, get(given, 2784, 'h'), given[9308], given[9329], c.made['elapsed']) if n else 'trick %d begins' % trick
        if not run.ok: return out + [(what, run.stop, None, None)]
        after, own_after = m.read(a, OBJECT), m.read(own, OWN)
        error, done = call_port(port, b'skill_action', blocks)
        if error: return out + [(what, error, None, None)]
        mine = ours(done[5])
        touches, touched, touch, kicks = struct.unpack_from('<4i', done[5], RESULT.size)
        mine['kicks'] = kicks != 0
        theirs.setdefault('kicks', False)
        of_the_body(theirs, mine, after, given)
        missing = mine.pop('missing', False)
        differs = {key: (theirs.get(key), mine.get(key)) for key in sorted(theirs.keys() | mine.keys()) if not alike(key, theirs.get(key), mine.get(key))}
        port_after = bytearray(done[0])
        if touched: port_after[9329] = touch & 0xff
        if 'clip' in mine: port_after[9330] = mine['clip'][1]
        left = 'leaves' in theirs or 'leaves' in mine
        for table, x, y in ((() if left else OWNED, own_after, done[11]), (() if left else KEPT, after, port_after)):
            for at, kind, key in table:
                values = get(x, at, kind), get(y, at, kind)
                if not alike(key, *values): differs[key] = values
        if theirs['kicks'] and mine['kicks']:
            for at, kind, key in KICK:
                if (x := get(after, 9672 + at, kind)) != (y := get(done[0], 9672 + at, kind)): differs['kick: ' + key] = x, y
            m.write(s.record_at + 112, empty)
            m.call(TAKES, own, a, s.record_at + 112, c.path)
            taken = m.read(s.record_at + 112, KICK_RECORD)
            for at in range(0, KICK_RECORD, 4):
                if taken[at:at + 4] != done[14][at:at + 4]: differs['ball: +%d' % at] = get(taken, at, 'f'), get(done[14], at, 'f')
            m.write(own, own_after)
        if (x := get(after, GENERATOR, 'I')) != (y := get(done[4], 0, 'I')): differs['random numbers'] = x, y
        s.counts['not ported' if missing else 'begins' if not n else 'touches' if theirs['kicks'] else 'leaves for %d' % theirs['leaves'] if 'leaves' in theirs else 'new clip' if 'clip' in theirs else 'goes on'] += 1
        if s.shown: print(what, theirs, differs)
        if missing: return out
        out.append((what, '', differs, (blocks, done)))
        if differs or left: break
    return out


def main() -> None:
    kind = sys.argv[7]
    tricks = list(range(44, 151))
    numbers = {'commands': COMMANDS, 'tricks': tricks, 'all': COMMANDS + tricks}.get(kind) or [int(x) for x in kind.split(',')]
    trap_check.main({kind: lambda s, port: play(s, port, numbers)}, Played, 'skill_action')


if __name__ == '__main__':
    if len(sys.argv) < 8: sys.exit(__doc__)
    main()
