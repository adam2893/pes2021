#!/usr/bin/env python3
"""The port of a player's skill moves (skill_choice.h) against the original's functions, with made-up situations inside a frame of a match. Research tool.

The image is stopped as for kick_check.py. Every case changes the player's movement, his present action, the ball's path, abilities, skills, opponents and his number in the game's data,
and asks the original which movement answers one command or trick (0x1407DDD10).

usage: skill_check.py <library> <exe> <image> <ucrtbase.img> <player> <cases> choice|commands|tricks [seed] [workers=<n>] [only=<case>,...] [show=<case>,...] [store=<file>]
choice: commands (0 to 43) and tricks (44 to 150) mixed; commands, tricks: only the ones
"""
from __future__ import annotations

import functools
import random
import struct
import sys

import trap_check
from dribble_check import DRIBBLE
from kick_check import SITUATION, call_port
from move_check import CONSTANTS as MOVE_CONSTANTS
from move_check import GENERATOR, INFO, ORDER, PATH, get
from trap_check import ACTION_DATA, REQUEST, Traps

CHOOSE, SECTION, SECTIONS, MANAGER, LISTS, TECHNIQUE, LEFT = 0x1407DDD10, 0x141E5CA20, 0x1437F4808, 0x1406B3910, 0x360, 0x14071E4B0, 0x1406E6990
BY_GOAL, KICK_TYPES, OWN, OWN_SIZE = 0x140A714A0, 0x14344E380, 0x360, 256
FIELDS = ((0, 'i', 'trick'), (4, 'i', 'number'), (8, 'f', 'turn'), (12, 'i', 'pace'), (16, 'i', 'row'), (20, 'i', 'column'), (24, 'i', 'skipped'), (28, 'f', 'aim'), (32, 'i', 'clip'), (36, 'B', 'mirrored'))
NUMBERS = (5000, 5000, 5000, 5000, 5000, 1631, 4522, 34908, 40352, 102618, 1630)      # players whom the original singles out
COMMANDS = [n for n in range(44) if n not in (13, 14, 18, 19, 21, 25, 30, 33)]


class Skills(Traps):
    def __init__(self, exe: str, image: str, crt: str, player: int, seed: int, rule: str) -> None:
        super().__init__(exe, image, crt, player, seed, rule)
        m, a = self.m, self.b.action
        self.meets = True
        self.own = m.call(ACTION_DATA, a + 3136, 18).rax
        lists = m.call(MANAGER).rax
        entries, count = m.pointer(lists + LISTS), m.read(lists + LISTS + 8, 1)[0]
        self.with_tricks = [(word + 0x361) & 0xffff for word in struct.unpack('<' + 'H2x' * count, m.read(entries, 4 * count))]
        self.sections = [m.call(SECTION, m.pointer(SECTIONS), n).rax for n in (43, 42)]          # feint.o, dribble.o
        self.turning_kicks = [n + 1 for n in range(150) if m.read(KICK_TYPES + 16 * (n + 1) + 12, 1)[0] == 11]

    def now(self) -> None:
        """What he does when he is asked."""
        self.more()
        b = self.b
        c, r, a, put = b.c, b.make.r, b.action, b.make.put
        action = self.some(2, 2, 2, 4, 4, 4, 5, 5, 3, 7, 8, 9, 10, 18, 18, 21)
        put(a + 2760, 'BB', 93 if r.random() < 0.1 else action, action), put(a + 9308, 'B', r.randrange(1, 25) if action == 4 else r.randrange(1, 13))
        put(a + 9311, 'B', r.randrange(18)), put(a + 3101, 'B', r.random() < 0.3), put(a + 10066, 'h', r.choice(self.turning_kicks) if r.random() < 0.5 else r.randrange(1, 151))
        number = r.choice(self.with_tricks) if r.random() < 0.15 else r.choice(NUMBERS)
        put(self.record + 232, 'i', number)
        c.made['number'] = number
        abilities = c.abilities(b.i)
        for at in (23, 24): put(abilities + at, 'B', r.randrange(35, 104))
        some = r.getrandbits(64)
        put(abilities + 64, 'Q', self.some(some, some | r.getrandbits(64), some & r.getrandbits(64), 0, 2 ** 64 - 1))

    def situation(self, n: int) -> None:
        b = self.b
        r = b.make.r = random.Random('%d %d' % (self.seed, n))
        _, self.given, self.facts, _ = b.situation(self.now)
        m, c, i, a, put = b.m, b.c, b.i, b.action, b.make.put
        put(a + 2788, 'h', r.randrange(0, 40))
        squads = m.pointer(m.pointer(a + INFO + 0x3008) + 24)
        to_goal, to_other = (get(struct.pack('<f', r.uniform(2, 60)), 0, 'f') for _ in range(2))
        side = c.b(c.call(0x140A48A30, c.registry, int(i > 10))[0] + 596)                          # which goal he attacks
        for at, far in ((side, to_goal), (256 - side, to_other)):
            goal = m.call(BY_GOAL, squads, at).rax
            put(goal + 8 * (m.read(goal + 178 + i, 1)[0] + (11 if i > 10 else 0)) + 4, 'f', far * far)
        put(squads + 0x2601C, 'i', self.some(i, i, i, i, 255, r.randrange(22)))                 # who has the ball
        users = m.pointer(c.registry + 384)
        user = next((n for n in range(24) if c.i(users + 116 * n + 32) == i), None)
        if user is not None: put(users + 116 * user + 113, 'B', r.randrange(2))
        controls = -1 if user is None else m.read(users + 116 * user + 113, 1)[0]
        put(self.own + 8, 'i', self.some(151, 53, 54, 55, 73, 74, 77, 78))
        command, side = r.randrange(9), r.randrange(2)
        put(self.own + 36, 'iiBb', command, self.some(10, 17, 20, 24, 27, 28, 29, 31, 34, 151), side, r.randrange(19))
        put(self.sections[0] + 9, 'B', r.random() < 0.8), put(self.sections[0] + 16, 'i', r.random() < 0.1), put(self.sections[1] + 9, 'B', r.random() < 0.2)
        self.constants = [m.read(self.sections[0] + 8, 16), DRIBBLE[:1] + m.read(self.sections[1] + 9, 1) + DRIBBLE[2:]]        # the rest as the file has it: in memory its parts are pointers
        self.controls, self.to_goal = controls, get(struct.pack('<f', (to_goal * to_goal)), 0, 'f') ** 0.5
        self.given = m.read(a, len(self.given))
        self.facts = c.facts(i, c.neighbours())
        self.view, self.draw = self.seen(), m.read(self.own + 36, 12)

    def seen(self) -> bytes:
        """SkillView, from what the memory holds."""
        m, c, i, a = self.b.m, self.b.c, self.b.i, self.b.action
        kind, abilities = m.read(a + 2760, 2), c.abilities(i)
        slot = lambda action, at: c.call(m.pointer(m.pointer(data := c.call(ACTION_DATA, a + 3136, action)[0]) + at), data, a)[0] & 0xff
        view = struct.pack('<5i', c.b(abilities + 23), c.b(abilities + 24), c.b(abilities + 53), c.b(abilities + 52), c.b(abilities + 76) & 1) + m.read(abilities + 64, 8)
        view += struct.pack('<ifi', c.made['number'], self.to_goal, self.controls)
        view += struct.pack('<7i', c.b(a + 9311), c.b(a + 9308), get(m.read(a + 2788, 2), 0, 'h'), struct.unpack('<i', struct.pack('<I', c.call(LEFT, a)[0] & 0xffffffff))[0],
                                 slot(kind[1], 136) if kind[1] in (4, 5) else 0, c.call(TECHNIQUE, a)[0] & 0xffffffff, c.i(self.own + 8))
        view += struct.pack('<3i', kind[0] == 93, c.b(a + 3101), slot(93, 128) if kind[0] == 93 else 0)
        return view + struct.pack('<i2f', c.call(0x141EB3330, a + 1064)[0] & 0xff, *((c.f(a + 1112), c.f(a + 1116)) if c.f(a + 1136) > get(struct.pack('<f', 0.1), 0, 'f') else (0.0, 0.0)))

    def tell(self, n: int, shown: bool) -> None:
        if shown: print('case', n, 'does', self.given[2760:2762].hex(), 'step', self.given[9308], 'view', self.view.hex())


def choice(s: Skills, port, numbers) -> list:
    m, c, r, a, put = s.m, s.b.c, s.b.make.r, s.b.action, s.b.make.put
    number, angle, facing = r.choice(numbers), s.b.make.angle, s.b.make.facing
    aim = facing if r.random() < 0.2 else angle(facing, s.some(20, 90, 180))
    touch, least, most = 0, 0, 0
    if r.random() < 0.15: touch, least = r.randrange(6, 40), r.randrange(4)
    if touch or r.random() < 0.1: most = least + r.randrange(6)
    order = struct.pack('<ii2B2x3f3bx', s.some(0, number), number, r.randrange(2), r.randrange(2), aim, r.uniform(0, 1), r.uniform(0, 1), touch, least, most)
    m.write(s.scratch, order), m.write(s.scratch + 64, bytes(4)), m.write(s.scratch + 80, struct.pack('<2i4i3iB3x', 151, 151, 0, 4, 3045, 18, 0, 0, 0, 0))
    run = m.call(CHOOSE, s.own, a, c.path, s.scratch, s.scratch + 64, s.scratch + 80, max_insns=100_000_000)
    if not run.ok: return [('', run.stop, None, None)]
    found, reason, theirs = run.rax & 0xff, c.i(s.scratch + 64), m.read(s.scratch + 80, 40)
    more = s.view + order[:8] + struct.pack('<2i', order[8], order[9]) + order[12:24] + struct.pack('<3i', touch, least, most)
    blocks = [s.given, bytes(ORDER), s.facts, m.read(c.path, PATH), s.given[GENERATOR:GENERATOR + 4], bytes(SITUATION), MOVE_CONSTANTS, *s.constants, more, s.b.pitch, s.draw, bytes(64)]
    error, after = call_port(port, b'skill', blocks)
    if error: return [('', error, None, None)]
    mine = struct.unpack('<2if', after[12][:12])
    theirs_too = found, reason, c.f(s.own + 48)
    differs = {name: (x, y) for name, x, y in zip(('found', 'reason', 'play speed'), theirs_too, mine) if x != y}
    if found: differs |= {name: (x, y) for at, form, name in FIELDS if (x := get(theirs, at, form)) != (y := get(after[12], 12 + at, form if form != 'B' else 'i')) and not (get(theirs, 0, 'i') == 151)}
    if m.read(s.own + 36, 10) != after[11][:10]: differs['drawn'] = m.read(s.own + 36, 10).hex(), after[11][:10].hex()
    if m.read(a + GENERATOR, 4) != after[4]: differs['generator'] = m.read(a + GENERATOR, 4).hex(), after[4].hex()
    s.counts['found' if found else 'reason %d' % reason] += 1
    if found: s.counts['tricks %d' % (get(theirs, 0, 'i') // 10 * 10)] += 1
    if differs: differs = {'asked': number, 'does': tuple(s.given[2760:2762])} | differs
    return [('', '', differs, (blocks, after))]


RULES = {'commands': COMMANDS, 'tricks': list(range(44, 151)), 'choice': COMMANDS * 2 + list(range(44, 151))}

if __name__ == '__main__':
    if len(sys.argv) < 8: sys.exit(__doc__)
    trap_check.main({name: functools.partial(choice, numbers=numbers) for name, numbers in RULES.items()}, Skills, 'skill')
