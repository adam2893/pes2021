#!/usr/bin/env python3
"""The port of a player's first touch (trap_choice.h) against the original's functions, with made-up situations inside a frame of a match. Research tool.

The image is stopped as for kick_check.py. Every case changes the player's movement, the ball's path, abilities, opponents and the last touch, lets the original
work out what it knows of the ball that comes (0x14084DB00) and runs one of the rules below, original and port.

usage: trap_check.py <library> <exe> <image> <ucrtbase.img> <player> <cases> <rule> [seed] [workers=<n>] [only=<case>,...] [show=<case>,...] [store=<file>]
rules: fill (what he knows of the ball), clip (which movement a choice stands for, whether he may use it, the turn, the direction of the ball),
       fit (whether that movement brings him to the ball: some of the movements that the original's search tries in this situation),
       search (the search over rows, feet, heights and sets with options at random), further (the usual search and, when it finds nothing, what he wants instead),
       fast (the last chance with a hard ball), trap (the whole decision: whether he takes the ball at all, and how),
       touch (what his touch makes of the ball, with made-up memories of a trap), ahead (how far from him he reckons to have the ball, ball_ahead.h)
"""
from __future__ import annotations

import collections
import functools
import math
import multiprocessing
import os
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RBP

from dribble_check import DRIBBLE, DribbleCase, load_port
from dribble_check import OWN as DRIBBLE_OWN
from kick_check import SITUATION, Bench, call_port
from move_check import GENERATOR, INFO, OBJECT, ORDER, PATH, get, CONSTANTS as MOVE_CONSTANTS
from port_check import CONSTANTS as BALL_CASES, write_calls

FILL, EXTRA, ACTION_DATA = 0x14084DB00, 0x1407987F0, 0x1406D9010
BALL_NOW, DIRECTION = 0x140A57800, 0x14046F230
DEFAULTS = 0x140846C70
CHOICE = 256
TRY, FIT, SEARCH, HEIGHTS, FURTHER, FAST, AHEAD = 0x140857220, 0x14085A580, 0x140858B90, 0x14085E270, 0x14085CC60, 0x140799C30, 0x1406B3CB0
DECIDE, KEEP = 0x14079A470, 0x14079D310
EMPTY = struct.pack('<2i', 17, 5) + bytes(36) + struct.pack('<f', -1.0) + bytes(12) + struct.pack('<if', 10, 0.0)  # what a try comes to, before the first one
REGISTRY, REQUEST, CLIP_OF = 0x1436F3DC8, 15064, 0x14084B310
TRAP = open(os.path.join(os.environ['PES_PRIVATE'], 'gameplay/constant/constant_player.raw'), 'rb').read()[81776:82784]  # trap.o
_cases = open(BALL_CASES, 'rb').read()
BALL = _cases[16:16 + struct.unpack_from('<I', _cases, 12)[0]]                       # ball.o
TOUCH, TOUCH_ENDS, MET, TURNED, RECORD, RECORD_SIZE = 0x14079BD10, 0x14079C0B2, 0x14085E74F, 0x1406E9589, 9672, 316
MOTIONS, TOUCHES, TURNS_FOOT = 0x1406B0ED0, 0x1406B0250, 0x1408527C0
SPECIAL = (561, 580, 591, 620, 621, 640, 642, 690, 697, 717, 932, 956, 1079, 1080, 1222, 1224, 1798, 1800, 1802, 3335, 3341, 3361, 3369, 3371, 3382, 3390, 3405, 3406, 3409, 3414, 3436, 3437, 3438, 3440, 3471, 3474,
           3484, 3485, 3488, 3493, 3500, 3501, 3509, 3513, 3514, 3515, 3516, 3518, 3523, 3534, 3539, 3541, 3543, 3548, 3551, 3558, 3564, 3586, 3596, 3611, 3665, 3667, 3962, 3993, 4389)   # clips with rules of their own
TOUCHED = ((0, 'i', 'kind'), (32, 'f', 'aim x'), (36, 'f', 'aim y'), (40, 'f', 'aim z'), (88, 'i', 'method'), (156, 'f', 'velocity x'), (160, 'f', 'velocity y'), (164, 'f', 'velocity z'), (216, 'i', 'has roll'),
           (220, 'f', 'roll'), (224, 'i', 'has side spin'), (228, 'f', 'side spin'), (232, 'f', 'spin about flight'), (264, 'f', 'spin transfer'), (268, 'B', 'real'), (296, 'f', 'size of the mistake'))
FIELDS = ((8, 'i', 'kind'), (12, 'B', 'from above only'), (14, 'B', 'runs on'), (15, 'B', 'from below'), (16, 'B', 'from above'), (20, 'f', 'way after'), (25, 'B', 'may juggle'), (28, 'h', 'row'), (32, 'B', 'mirrored'), (36, 'i', 'column'),
          (40, 'f', 'facing'), (48, 'i', 'skipped'), (68, 'f', 'turn'), (72, 'f', 'speed'), (76, 'f', 'faster'), (84, 'f', 'step x'), (92, 'f', 'step z'), (96, 'i', 'contact'), (100, 'i', 'pace'), (104, 'i', 'pace after'),
          (108, 'i', 'comes'), (112, 'i', 'height'), (116, 'i', 'foot'), (120, 'f', 'wanted turn'), (124, 'f', 'turn through'), (128, 'i', 'set'), (132, 'f', 'ball side'), (136, 'i', 'ball position'), (140, 'f', 'ball km/h'),
          (144, 'f', 'aim'), (148, 'i', 'asked after'), (152, 'f', 'own step x'), (160, 'f', 'own step z'), (164, 'f', 'step share'), (168, 'f', 'highest'), (172, 'i', 'opponent'), (176, 'f', 'opponent distance'),
          (180, 'f', 'opponent seconds'), (184, 'f', 'opponent side'), (188, 'f', 'opponent facing'), (192, 'f', 'opponent own side'), (196, 'f', 'opponent x'), (204, 'f', 'opponent z'), (208, 'B', 'settled'),
          (212, 'f', 'since touch'), (216, 'B', 'own touch'), (220, 'i', 'list'))


class TouchWatch:
    """Writes down what the original's touch (0x14079BD10) is given, what the body does in it, and what it leaves."""

    def __init__(self, m, action: int) -> None:
        self.m, self.action, self.given, self.after, self.met, self.turned = m, action, None, None, None, None
        m.on(TOUCH, self.begins), m.on(TOUCH_ENDS, self.ends), m.on(MET, self.meets), m.on(TURNED, self.turns)
        m.mu.ctl_flush_tb()

    def begins(self, e) -> None:
        m, a = self.m, self.action
        if m.reg('rdx') != a: return
        self.own, self.after, self.met, self.turned = m.reg('rcx'), None, None, None
        self.given = m.read(a, OBJECT), m.read(self.own, 256), m.read(a + RECORD, RECORD_SIZE), m.read(m.reg('r8'), 2304)

    def meets(self, e) -> None:
        # The solver's frame: 0x4a8 below the stack at its beginning, which lies one return address and 0x2a0 bytes (with 7 saved registers) below the touch's.
        if self.given and not self.after: self.met = self.around(-0x50) + self.around(-0x20)

    def around(self, off: int) -> bytes: return self.m.read(self.m.mu.reg_read(UC_X86_REG_RBP) + off, 12)

    def turns(self, e) -> None:
        if self.given and not self.after: self.turned = self.m.read(self.m.reg('rax'), 4)

    def ends(self, e) -> None:
        if self.given and not self.after: self.after = self.m.read(self.action + RECORD, RECORD_SIZE), self.m.read(self.own, 256), self.m.read(self.action + GENERATOR, 4)

    def blocks(self, base: list[bytes], weak_foot: int, never_errs: bool) -> list[bytes]:
        """The port's blocks. base: 0 to 14 as for the whole action (move_port.cpp)."""
        a, own, record, _ = self.given
        glides = a[1064 + 8] == 2
        body = (self.met or bytes(24)) + struct.pack('<3fi', get(a, 1064 + 64, 'f'), 0.0, get(a, 1064 + 68, 'f'), glides)
        body += struct.pack('<2if', get(a, 1064 + 84, 'h'), get(a, 1064 + 86, 'h'), get(a, 1064 + 100, 'f')) + (self.turned or bytes(4)) + struct.pack('<3i', self.turned is not None, weak_foot, never_errs)
        base = list(base)
        base[0], base[4], base[9] = a, a[GENERATOR:GENERATOR + 4], own
        return base + [BALL, body, record]

    def compare(self, port, blocks: list[bytes]):
        error, done = call_port(port, b'trap_touch', blocks)
        if error: return error, None, None
        (record, own, state), differs = self.after, {}
        for table, x, y in ((TOUCHED, record, done[17]), (((52, 'f', 'kept'), (120, 'f', 'mistake x'), (124, 'f', 'mistake y'), (128, 'f', 'mistake z')), own, done[9])):
            for at, form, name in table:
                if get(x, at, form) != get(y, at, form): differs[name] = get(x, at, form), get(y, at, form)
        if state != done[4][:4]: differs['generator'] = state.hex(), done[4][:4].hex()
        return '', differs, done


class Traps:
    """The bench of the kicks with what a first touch reads beside it."""

    def __init__(self, exe: str, image: str, crt: str, player: int, seed: int, rule: str) -> None:
        self.b, self.seed, self.meets, self.whole = Bench(exe, image, crt, player, seed), seed, rule in ('search', 'further', 'fast', 'trap'), rule == 'trap'
        m = self.m = self.b.m
        self.choice = m.synthetic('trap', 1024)
        m.define(self.choice, bytes(1024), 'trap', 'made up here')
        self.scratch, self.counts = self.choice + 512, collections.Counter()
        c, m = self.b.c, self.m
        team = m.call(0x140A489D0, m.pointer(REGISTRY), int(10 < player < 22)).rax
        self.record = m.call(0x141B59E20, m.call(0x140A3AF90, team, player).rax).rax     # the player's data as the game's files have them
        self.cells = collections.defaultdict(list)                                       # every cell of the clip table in the rows of the first touches, by clip
        for row in range(2500, 3045):
            for column in range(18):
                m.write(self.scratch, struct.pack('<hhi', row, 0, 0))
                clip = m.call(CLIP_OF, self.scratch, column).rax & 0xffffffff
                if clip < 4389: self.cells[clip].append((row, column))
        self.standing = [clip for clip in self.cells if m.call(0x140851BE0, clip).rax & 0xff]
        self.tries = None                                                                # the choices the original's search tries, while somebody asks for them
        self.taken = b''                                                                 # the choice the trap keeps
        m.on(KEEP, lambda e: setattr(self, 'taken', m.read(m.reg('r8'), 240)))
        m.on(FIT, lambda e: self.tries is not None and len(self.tries) < 400 and self.tries.append(m.read(m.reg('rdx'), 240)))
        self.each, self.watch = list(self.cells.values()), TouchWatch(m, self.b.action) if rule == 'touch' else None
        self.b.c.touch_part = functools.partial(DribbleCase.touch_part, self.b.c)
        self.b.begin()

    def more(self) -> None:
        """What he does now, the ball's height, the last touch."""
        b = self.b
        c, r, a, put = b.c, b.make.r, b.action, b.make.put
        put(a + 2761, 'B', self.some(2, 2, 3, 4, 4, 5, 7, 16, 21, 72))
        put(a + 2824, 'B', self.some(0, 1, 2, 3, 5))
        put(a + 2844, 'f', c.call(0x1406EA110, a + 2752, 1)[1])
        for at in (24, 39, 43): put(c.abilities(b.i) + at, 'B', r.randrange(35, 100))
        put(c.abilities(b.i) + 53, 'B', r.randrange(4)), put(c.abilities(b.i) + 52, 'B', r.randrange(2))
        put(c.path, '3f', *(peak := (0.0, self.some(-1.0, r.uniform(0.1, 0.6), r.uniform(0.3, 3.5)), 0.0)))
        if self.meets and r.random() < 0.75: self.towards_him()
        if self.whole: self.busy_others()
        points = struct.unpack('<%df' % (10 * 250), c.m.read(c.path + 136, 40 * 250))
        landings = [i for i in range(1, 249) if points[10 * i + 1] <= 0.1086 < points[10 * i - 9]][:3]
        put(c.path + 116, '3i', *(landings + [0] * (3 - len(landings))))
        shared = c.m.pointer(a + INFO + 0x3008)
        touch = c.m.pointer(shared + 224) + 1574552
        put(touch + 16, 'i', c.i(c.info + 4504) - self.some(1, 5, 15, 25, 40, 90))
        by = c.i(touch + 4) * 11 + next(n for n in range(11) if c.i(c.m.pointer(c.registry + 40 * 0xA3 + 40 * c.i(touch + 4)) + 4 + 4 * n) == c.i(touch + 8))
        if r.random() < 0.2: by = b.i
        put(touch + 4, 'ii', by // 11, c.i(c.m.pointer(c.registry + 40 * 0xA3 + 40 * (by // 11)) + 4 + 4 * (by % 11)))
        put(c.path + 10212, 'i', by)
        abilities, number = c.abilities(b.i), self.some(5000, 5000, 5000, 5000, 1631, 4522, 34908, 114584)
        put(abilities + 64, 'Q', r.getrandbits(64) | r.getrandbits(64)), put(abilities + 76, 'B', r.randrange(2))
        put(self.record + 31, '2B', r.randrange(70, 95), r.randrange(70, 95)), put(self.record + 232, 'i', number)
        c.made['number'] = number
        put(c.m.pointer(a + REQUEST) + 20, 'i', self.some(0, 0, 5))
        put(a + 9329, 'B', r.randrange(2))
        if r.random() < 0.15: put(a + 2784, 'h', self.some(932, 1080, 1222, 1224, *self.standing))
        put(c.path + 10204, 'i', self.some(1, 2, 3, 5))
        put(c.abilities(b.i) - 80, 'ii', self.some(0, 5, 7, 18, 22, 25, 27), self.some(0, 14, 16))

    def towards_him(self) -> None:
        """The ball's path moved so that it passes about where he is when a first touch is possible."""
        b, c, r = self.b, self.b.c, self.b.make.r
        after, data = r.randrange(6, 21), bytearray(c.m.read(c.path + 136, 40 * 250))
        ball, place, before = struct.unpack_from('<3f', data, 40 * after), *(struct.unpack('<3f', c.m.read(b.action + at, 12)) for at in (8, 20))
        off = [place[n] + (place[n] - before[n]) * after + r.gauss(0, 0.35) - ball[n] for n in (0, 2)]
        for at in range(0, len(data), 40):
            x, y, z = struct.unpack_from('<3f', data, at)
            struct.pack_into('<3f', data, at, x + off[0], y, z + off[1])
        c.m.write(c.path + 136, bytes(data))
        c.measured(b.i, b.action)

    def some(self, *values): return self.b.make.r.choice(values)

    def situation(self, n: int) -> None:
        b = self.b
        r = b.make.r = random.Random('%d %d' % (self.seed, n))
        _, self.given, self.facts, _ = b.situation(self.more)
        m, c, i, a = b.m, b.c, b.i, b.action
        abilities, data = c.abilities(i), c.player_data(i)
        self.dribble = 0
        if c.b(a + 2761) == 4:
            dribble = c.call(ACTION_DATA, a + 3136, 4)[0]
            self.dribble = c.call(m.pointer(m.pointer(dribble) + 136), dribble, a)[0] & 0xff      # 0x1407B3650, speed_class_after
        self.view = struct.pack('<3i', c.b(abilities + 24), c.b(abilities + 53), c.b(abilities + 52)) + m.read(abilities + 64, 8)
        steered = c.call(0x140479470, m.pointer(c.registry + 384), i)[0] & 0xff
        self.view += struct.pack('<9i', c.made['number'], c.b(a + 2824), self.dribble, *m.read(self.record + 31, 2), c.b(abilities + 76) & 1, c.b(a + 9329), steered, c.i(m.pointer(a + REQUEST) + 20))
        glides = c.call(0x141EB3330, a + 1064)[0] & 0xff
        self.view += struct.pack('<f3i2fi', c.call(0x1406E6CB0, a)[1], *struct.unpack('<2i', m.read(abilities - 80, 8)), glides,
                                 *((c.f(a + 1112), c.f(a + 1116)) if c.f(a + 1136) > get(struct.pack('<f', 0.1), 0, 'f') else (0.0, 0.0)), c.i(c.path + 10204))
        aim, after, settled = b.make.angle(b.make.facing, self.some(20, 90, 180)), r.randrange(5), int(r.random() < 0.15)
        self.order = struct.pack('<fii', aim, after, settled)
        c.call(DEFAULTS, self.choice)
        m.write(self.choice + 24, bytes([r.random() < 0.2]))
        m.write(self.choice + 217, bytes([r.random() < 0.2, r.random() < 0.5]))
        self.empty = m.read(self.choice, 240)
        m.write(self.scratch, struct.pack('<f', aim))
        c.call(EXTRA, self.scratch + 16, a, c.b(abilities + 43))
        self.run = m.call(FILL, self.choice, a, c.path, self.scratch, after, settled, self.scratch + 16, max_insns=5_000_000)
        self.filled = m.read(self.choice, 240)

    def tell(self, n: int, shown: bool) -> None:
        self.counts['comes %d' % get(self.filled, 108, 'i')] += 1
        if shown: print('case', n, 'does', self.given[2761], 'dribble class', self.dribble, {name: get(self.filled, at, form) for at, form, name in FIELDS})

    def other(self, n: int) -> bytes:
        """What the match has published about a player's action."""
        c, m = self.b.c, self.m
        act, abilities = m.pointer(c.registry + 6600 + 40 * n), c.abilities(n)
        return m.read(act + 148, 24) + struct.pack('<6i', *struct.unpack('<2H', m.read(act + 26, 4)), c.i(act + 8) >> 9 & 1, c.i(m.pointer(c.registry + 9720 + 40 * n) + 5176), c.b(abilities + 49), c.b(abilities + 44))

    def busy_others(self) -> None:
        """Some of the others are about to play the ball, or could soon be at it."""
        b, c, r = self.b, self.b.c, self.b.make.r
        put, place, busy = b.make.put, struct.unpack('<3f', c.m.read(b.action + 8, 12)), r.random() < 0.3
        for n in range(22):
            act, live = c.m.pointer(c.registry + 6600 + 40 * n), c.m.pointer(c.registry + 9720 + 40 * n)
            put(live + 5176, 'i', self.some(r.randrange(60), r.randrange(60, 400), *[9999] * 18))
            put(act + 8, 'I', r.getrandbits(32))
            if n == b.i: continue
            at = struct.unpack('<3f', c.m.read(c.player_data(n) + 1372, 12))
            put(act + 148, '6f', *(at[k % 3] + r.uniform(-0.4, 0.4) for k in range(6)))
            if busy and r.random() < 0.2:
                put(act + 1, 'B', self.some(7, 7, 8, 9, 10)), put(act + 26, '2H', r.randrange(12), r.randrange(24))
                if r.random() < 0.4 and n // 11 == b.i // 11: put(c.player_data(n) + 1372, '3f', place[0] + r.uniform(-1, 1), 0.0, place[2] + r.uniform(-1, 1))
                c.moves[n] = c.moving(n)
        c.measured(b.i, b.action)
        # The match's own tables: the list of his team, nearest first, and everybody's rank in it.
        squads = c.m.pointer(c.m.pointer(b.action + INFO + 0x3008) + 24)
        lists, side = squads + 142924 + 200 * b.i, b.i // 11
        places = {n: struct.unpack('<3f', c.m.read(c.player_data(n) + 1372, 12)) for n in range(11 * side, 11 * side + 11)}
        squares = {n: get(struct.pack('<f', (at[2] - place[2]) ** 2 + (at[0] - place[0]) ** 2), 0, 'f') for n, at in places.items()} | {b.i: 0.0}
        for rank, (n, square) in enumerate(sorted(squares.items(), key=lambda x: x[1])):
            put(lists + 88 * side + 8 * rank, 'if', n, square), put(lists + 178 + n, 'B', rank)

    def blocks(self, choice: bytes, asked: bytes, room: int = 256) -> list[bytes]:
        path = self.m.read(self.b.c.path, PATH)
        others = b''.join(self.other(n) for n in range(22))
        return [self.given, bytes(ORDER), self.facts, path, self.given[GENERATOR:GENERATOR + 4], bytes(SITUATION), MOVE_CONSTANTS, TRAP, self.view + others, choice, self.b.pitch, asked, bytes(room)]


def differences(theirs: bytes, mine: bytes) -> dict:
    out = {}
    for at, form, name in FIELDS:
        x, y = get(theirs, at, form), get(mine, at, form)
        if x != y: out[name] = x, y
    return out


def fill(t: Traps, port) -> list:
    if not t.run.ok: return [('', t.run.stop, None, None)]
    blocks = t.blocks(t.empty, struct.pack('<i', 0) + t.order)
    error, after = call_port(port, b'trap', blocks)
    return [('', error, None if error else differences(t.filled, after[9]), (blocks, after))]


def clip(t: Traps, port) -> list:
    """Some cell of the clip table: rare movements come up as often as common ones."""
    m, c, r, choice, a = t.m, t.b.c, t.b.make.r, t.choice, t.b.action
    if not t.run.ok: return [('', t.run.stop, None, None)]
    row, column = r.choice(t.cells[r.choice(sorted(t.cells))])
    mirrored = r.random() < 0.5
    if mirrored: column = 18 if column == 18 else 9 if column in (8, 9) else 17 - column
    put = lambda at, form, *values: m.write(choice + at, struct.pack('<' + form, *values))
    kind = t.some(0, 0, 2)
    put(8, 'i', kind), put(12, 'B', kind == 2), put(28, 'h', row), put(32, 'B', mirrored), put(36, 'i', column)
    put(48, 'i', r.randrange(0, 9)), put(72, 'f', t.some(0.95, 0.92)), put(116, 'i', r.randrange(2))
    if r.random() < 0.4: put(212, 'f', r.uniform(0.0, 1.5))
    if r.random() < 0.4: put(180, 'f', r.uniform(0.0, 2.5))
    if r.random() < 0.4: put(172, 'i', 255)
    if r.random() < 0.4: put(216, 'B', r.randrange(2))
    if r.random() < 0.3: put(152, '3f', *(r.uniform(-0.12, 0.12) for _ in range(3)))
    if r.random() < 0.3: put(184, '3f', r.uniform(0, 360), r.uniform(-60, 60), r.uniform(-180, 180))
    if r.random() < 0.5: put(217, '2B', 1, 1)
    before = m.read(choice, 240)
    ask = lambda at, *more, **floats: c.call(at, choice, *more, **floats)[0] & 0xff
    theirs = [m.call(CLIP_OF, choice + 28, column).rax & 0xffffffff, ask(0x14084B2D0), ask(0x1408481B0, a, c.path)]
    c.call(0x14084EE30, choice, a)
    c.call(0x140A57450, c.path, t.scratch, 1)
    theirs += [ask(0x140847390) & ask(0x140848D30), ask(0x140848ED0, t.scratch, floats=(None, None, 0.0)), ask(0x140848ED0, t.scratch, floats=(None, None, 30.0))]
    error, after = call_port(port, b'trap', t.blocks(before, struct.pack('<i', 1)))
    if error: return [('', error, None, None)]
    names = 'clip', 'mirrored', 'allowed', 'turn is small', 'ball comes right', 'ball comes nearly right'
    differs = differences(m.read(choice, 240), after[9]) | {name: (x, y) for name, x, y in zip(names, theirs, struct.unpack('<6i', after[12][:24])) if x != y}
    if differs: differs = {'cell': (row, column), 'is': (theirs[0], theirs[1])} | differs
    t.counts['allowed' if theirs[2] else 'refused'] += 1
    for n, name in ((3, 'turn too large'), (4, 'wrong direction')): t.counts[name] += not theirs[n]
    return [('', '', differs, (t.blocks(before, struct.pack('<i', 1)), after))]


def fit(t: Traps, port) -> list:
    m, c, r, choice, a, out = t.m, t.b.c, t.b.make.r, t.choice, t.b.action, []
    if not t.run.ok: return [('', t.run.stop, None, None)]
    solver, result = t.scratch, t.scratch + 64
    options = struct.pack('<QQ2i', 0, a, 5, 1) + bytes([1, 1, r.random() < 0.5, r.random() < 0.3, 1, r.random() < 0.4, 0, 0, 1, 0, 0, 0, 1, r.random() < 0.3, 1, 0])
    m.write(solver, options), m.write(result, EMPTY)
    if r.random() < 0.5: m.write(choice + 104, struct.pack('<i', r.randrange(3)))
    tries = t.tries = []
    m.call(SEARCH, solver, choice, c.path, result, max_insns=60_000_000)
    t.tries = None
    for before in r.sample(tries, min(5, len(tries))):
        m.write(result, EMPTY), m.write(choice, before)
        run = m.call(FIT, solver, choice, c.path, result, 0, max_insns=20_000_000)
        if not run.ok:
            out.append(('', run.stop, None, None))
            continue
        blocks = t.blocks(before, struct.pack('<i', 2))
        error, after = call_port(port, b'trap', blocks)
        if error:
            out.append(('', error, None, None))
            continue
        f = m.read(result, 68)
        theirs = [run.rax & 0xff, *struct.unpack('<2i', f[:8]), *struct.unpack('<3f', f[24:36]), *struct.unpack('<i', f[60:64]), *struct.unpack('<f', f[64:68])]
        mine = struct.unpack('<3i3fif', after[12][:32])
        names = 'fits', 'reason', 'verdict', 'miss x', 'miss y', 'miss z', 'contact', 'turned'
        differs = differences(m.read(choice, 240), after[9]) | {name: (x, y) for name, x, y in zip(names, theirs, mine) if x != y}
        place = struct.unpack('<B3x3f', m.read(choice + 52, 16)), struct.unpack('<B3x3f', after[9][52:68])
        if theirs[0] and (place[0][0] != place[1][0] or (place[0][0] and place[0] != place[1])): differs['place'] = place
        if differs: differs = {'cell': (get(before, 28, 'h'), get(before, 36, 'i')), 'clip': m.call(CLIP_OF, choice + 28, get(before, 36, 'i')).rax & 0xffff} | differs
        t.counts['fits' if theirs[0] else 'reason %d' % theirs[1]] += 1
        if not theirs[0]: t.counts['verdict %d' % theirs[2]] += 1
        out.append(('', '', differs, (blocks, after)))
    return out


def searches(t: Traps, port, rule: str) -> list:
    """Whole searches with the choice as the original has filled it in."""
    m, c, r, choice, a = t.m, t.b.c, t.b.make.r, t.choice, t.b.action
    if not t.run.ok: return [('', t.run.stop, None, None)]
    solver, result = t.scratch, t.scratch + 64
    pressed, at_random = r.random() < 0.5, rule == 'search' and r.random() < 0.6
    first, third, beside, nearest, any_side, until = (r.random() < 0.5 for _ in range(6)) if at_random else (0, 0, 0, 0, 0, 1)
    if beside: nearest = 0
    options = lambda *sets, beside=0, nearest=0, until=1, any_side=0: bytes([*sets, beside, 1, nearest, 0, 0, not pressed, 0, until, 1, 1, any_side, 1, 0])
    m.write(solver, struct.pack('<QQ2i', 0, a, 5, 1) + options(first, 1, third, beside=beside, nearest=nearest, until=until, any_side=any_side)), m.write(result, EMPTY)
    if r.random() < 0.3: m.write(choice + 104, struct.pack('<i', r.randrange(3)))
    if r.random() < 0.3: m.write(choice + 100, struct.pack('<i', r.randrange(5)))
    m.call(HEIGHTS, solver, c.path)
    if rule == 'further':
        if m.call(TRY, solver, choice, c.path, result, max_insns=200_000_000).rax & 0xff:
            t.counts['found at once'] += 1
            return []
        m.write(solver + 24, options(1, 1, 1))
    before, best = m.read(choice, 240), m.read(result, 68)
    asked = struct.pack('<7i', {'search': 3, 'further': 4, 'fast': 5}[rule], pressed, *reversed(struct.unpack('<2i', m.read(solver + 16, 8))), *struct.unpack('<2i', best[:8]), first) + struct.pack('<5i', third, beside, nearest, any_side, until) + best[24:36]
    if rule == 'search': run = m.call(TRY, solver, choice, c.path, result, max_insns=200_000_000)
    elif rule == 'further': run = m.call(FURTHER, solver, choice, c.path, result, get(before, 136, 'i'), max_insns=400_000_000)
    else: run = m.call(FAST, a, c.path, choice, get(before, 136, 'i'), result, max_insns=200_000_000)
    if not run.ok: return [('', run.stop, None, None)]
    blocks = t.blocks(before, asked)
    error, after = call_port(port, b'trap', blocks)
    if error: return [('', error, None, None)]
    found, f = run.rax & 0xff, m.read(result, 68)
    theirs = [found, *struct.unpack('<2i', f[:8]), *struct.unpack('<3f', f[24:36])][:1 if rule == 'fast' else 6]
    mine = struct.unpack('<3i3f', after[12][:24])
    differs = {name: (x, y) for name, x, y in zip(('found', 'reason', 'verdict', 'miss x', 'miss y', 'miss z'), theirs, mine) if x != y}
    if found or rule == 'search': differs |= differences(m.read(choice, 240), after[9])
    t.counts['found' if found else 'not found'] += 1
    if differs: differs = {'comes': get(before, 108, 'i'), 'pace': (get(before, 100, 'i'), get(before, 104, 'i')), 'turn': get(before, 120, 'f')} | differs
    return [('', '', differs, (blocks, after))]


def trap(t: Traps, port) -> list:
    m, c, r, choice, a = t.m, t.b.c, t.b.make.r, t.choice, t.b.action
    aim, after, settled = struct.unpack('<fii', t.order)
    empty = m.read(choice, 240) if not t.run.ok else t.empty
    stops, steady, steady_aim = empty[24], empty[217], empty[218]
    highest = t.some(0.0, 0.0, 0.0, r.uniform(0.3, 2.5))
    m.write(t.scratch, struct.pack('<fi', aim, 0))
    t.taken = b''
    run = m.call(DECIDE, c.call(ACTION_DATA, a + 3136, 7)[0], a, c.path, t.scratch, after, t.scratch + 4, struct.unpack('<I', struct.pack('<f', highest))[0], 0, stops, settled, steady, steady_aim, 0, max_insns=400_000_000)
    if not run.ok: return [('', run.stop, None, None)]
    found, reason = run.rax & 0xff, m.read(t.scratch + 4, 4)[0]
    blocks = t.blocks(empty, struct.pack('<i', 6) + t.order + struct.pack('<f', highest))
    error, after = call_port(port, b'trap', blocks)
    if error: return [('', error, None, None)]
    mine = struct.unpack('<2i', after[12][:8])
    if c.b(a + 2761) == 16: t.counts['from a stagger, not ported'] += 1; return []
    differs = {name: (x, y) for name, x, y in zip(('found', 'reason'), (found, reason), mine) if x != y}
    if found: differs |= differences(t.taken, after[9])
    t.counts['found' if found else 'not found, reason %d' % reason] += 1
    return [('', '', differs, (blocks, after))]


def touch(t: Traps, port) -> list:
    m, c, r, a, put = t.m, t.b.c, t.b.make.r, t.b.action, t.b.make.put
    angle, facing = t.b.make.angle, t.b.make.facing
    own = c.call(ACTION_DATA, a + 3136, 7)[0]
    cells = t.cells[r.choice([x for x in SPECIAL if x in t.cells])] if r.random() < 0.3 else r.choice(t.each)
    (row, column), left = r.choice(cells), r.randrange(2)
    m.write(t.scratch, struct.pack('<hhi', row, 0, left))
    clip = m.call(CLIP_OF, t.scratch, column).rax & 0xffffffff
    touches = c.call(TOUCHES, c.call(MOTIONS)[0], clip, 0)[0] & 0xff
    if not touches: return []
    out, ball_way = angle(facing, 60), c.f(c.path + 0x2944)
    put(a + 2784, 'h', clip), put(a + 9329, 'B', touches - 1 if r.random() < 0.85 else r.randrange(touches))
    c.clip_speed = get(struct.pack('<f', r.uniform(0.8, 1.3)), 0, 'f')             # how fast the clip plays
    put(a + 14168, 'f', c.clip_speed)
    put(a + 9330, 'B', left ^ (m.call(TURNS_FOOT, t.scratch, column).rax & 0xff != 0))   # which way round the clip plays follows from the foot
    memory = bytearray(256)
    for at, form, value in ((8, 'h', row), (25, 'B', left), (10, 'B', column), (11, 'B', r.randrange(5)), (12, 'B', r.randrange(3)), (13, 'B', r.randrange(20)), (16, 'f', angle(facing, 45)), (20, 'f', facing), (24, 'B', r.randrange(5)),
                            (28, 'f', r.uniform(-180, 180)), (56, 'B', r.random() < 0.2), (57, 'B', r.random() < 0.15), (58, 'B', r.random() < 0.15), (64, 'f', out), (68, 'f', out), (72, 'f', r.gauss(0, 15)),
                            (76, 'f', 1.0), (84, 'f', angle(facing, 45)), (88, 'f', angle(out, 40)), (104, 'B', r.random() < 0.2), (105, 'B', r.randrange(5)), (133, 'B', r.randrange(4))):
        struct.pack_into('<' + form, memory, at, value)
    vtable = m.read(own, 8)
    m.write(own, vtable + bytes(memory[8:]))
    request = m.pointer(a + REQUEST)
    put(request + 100, 'i', t.some(0, 0, 1, 2)), put(request + 1476, 'B', r.random() < 0.2), put(request + 1860, 'f', angle(out, 50)), put(request + 1864, 'i', r.randrange(5)), put(request + 2160, 'Q', c.path)
    never = r.random() < 0.05
    if never:
        c.made['number'] = 2344
        put(t.record + 232, 'i', 2344), put(c.path + 10508, 'i', (t.b.i + 1) % 22)
    c.made['elapsed'] = int(c.rate * c.seconds + 0.5)
    facts, path, asked = c.facts(t.b.i, c.neighbours()), m.read(c.path, PATH), m.read(request, 2304)
    t.watch.given = t.watch.after = None
    run = m.call(TOUCH, own, a, request, max_insns=400_000_000)
    if not run.ok or not t.watch.after: return [('', run.stop, None, None)]
    view = t.view[:20] + struct.pack('<i', c.made['number']) + t.view[24:44] + struct.pack('<i', get(t.watch.given[0], 9329, 'B')) + t.view[48:] + b''.join(t.other(n) for n in range(22))
    dribble = c.call(ACTION_DATA, a + 3136, 4)[0]
    base = [b'', asked.ljust(ORDER, b'\0'), facts, path, b'', bytes(SITUATION), MOVE_CONSTANTS, TRAP, view, b'', t.b.pitch, DribbleCase.more_facts(c, t.b.i), m.read(dribble, DRIBBLE_OWN), DRIBBLE, bytes(4)]
    blocks = t.watch.blocks(base, c.b(c.abilities(t.b.i) + 38), never)
    error, differs, done = t.watch.compare(port, blocks)
    if error: return [('', error, None, None)]
    last = t.watch.given[0][9329] == touches - 1
    t.counts['last touch' if last else 'touch before the last'] += 1
    if differs: differs = {'clip': clip, 'row': row, 'comes': memory[13], 'last': last} | differs
    return [('', '', differs, (blocks, done))]


def ahead(t: Traps, port) -> list:
    """The question of a man who goes for the ball, for the kinds of action that he can have in mind."""
    m, r, a, out = t.m, t.b.make.r, t.b.action, []
    for _ in range(6):
        action, way, frame = t.some(7, 7, 7, 8, 9, 10), r.uniform(0, 360), r.choice((0, r.randrange(60), r.randrange(250)))
        asked = struct.pack('<3i2fif', action, t.some(0, 1, 2, 3, 4), t.some(0, 1, 2, 3, 4), way, r.choice((0.11, r.uniform(0, 1), r.uniform(0, 3), r.uniform(0, 100))), frame, r.uniform(0, 360))
        _, pace, after, way, height, frame, kick_way = struct.unpack('<3i2fif', asked)
        m.write(t.scratch, struct.pack('<2i3f2if', pace, after, way, way, height, frame, 0, kick_way) + bytes(64))
        run = m.call(AHEAD, a, action, t.scratch, t.scratch + 48, max_insns=5_000_000)
        if not run.ok:
            out.append(('', run.stop, None, None))
            continue
        known = run.rax & 0xff
        theirs = (known, *struct.unpack('<3f', m.read(t.scratch + 48, 12))) if known else (0, 0.0, 0.0, 0.0)
        blocks = t.blocks(t.empty, struct.pack('<i', 7) + asked)
        error, after_ = call_port(port, b'trap', blocks)
        mine = None if error else struct.unpack('<i3f', after_[12][:16])
        t.counts[f'action {action} ' + ('known' if known else 'nothing')] += 1
        out.append((f'{action} pace {pace} then {after} height {height:.2f} frame {frame}', error, None if error else {} if mine == theirs else {'ahead': (theirs, mine)}, (blocks, after_)))
    return out


RULES = {'touch': touch, 'ahead': ahead, 'fill': fill, 'clip': clip, 'fit': fit, 'trap': trap} | {rule: functools.partial(searches, rule=rule) for rule in ('search', 'further', 'fast')}
forked = None


def call_forked(numbers): return forked(numbers)


def main(rules=RULES, bench=Traps, entry='trap') -> None:
    library, exe, image, crt, player, cases, rule = sys.argv[1:8]
    seed = next((int(x) for x in sys.argv[8:] if x.isdigit()), 1)
    option = lambda name: next((x[len(name) + 1:] for x in sys.argv if x.startswith(name + '=')), '')
    only = [int(n) for n in option('only').split(',') if n] or list(range(int(cases)))
    shown = {int(n) for n in option('show').split(',') if n}

    def part(numbers: list[int]) -> tuple:
        port, t = load_port(library), bench(exe, image, crt, int(player), seed, rule)
        good, wrong, left, examples, stored = 0, collections.Counter(), collections.Counter(), [], []
        for n in numbers:
            t.situation(n), t.tell(n, n in shown)
            for name, error, differs, call in rules[rule](t, port):
                if error: left[error[:90]] += 1
                elif differs:
                    for x in differs: wrong[x] += 1
                    wrong['cases'] += 1
                    if len(examples) < 14: examples.append((n, name, differs))
                else:
                    good += 1
                    if option('store'): stored.append(list(zip(*call)))
        return good, wrong, left, examples, stored, t.counts

    workers = int(option('workers') or 1)
    if workers == 1: parts = [part(only)]
    else:
        global forked                               # each worker opens the image itself: copies of a running emulator would share its memory
        forked = part
        with multiprocessing.get_context('fork').Pool(workers) as pool: parts = pool.map(call_forked, [only[n::workers] for n in range(workers)], 1)
    good = sum(x[0] for x in parts)
    wrong, left, counts = (sum((x[n] for x in parts), collections.Counter()) for n in (1, 2, 5))
    print('%s: %d equal, %d different, %d not compared' % (rule, good, wrong.pop('cases', 0), sum(left.values())), dict(wrong.most_common(30)), dict(sorted(counts.items())))
    for why, count in left.most_common(5): print('   not compared', count, why)
    for x in parts:
        for e in x[3]: print('   case', *e[:2], dict(list(e[2].items())[:9]))
    if option('store'): write_calls(option('store'), {'trap_touch' if rule == 'touch' else entry: [c for x in parts for c in x[4]]})


if __name__ == '__main__':
    if len(sys.argv) < 8: sys.exit(__doc__)
    main()
