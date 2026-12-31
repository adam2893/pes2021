#!/usr/bin/env python3
"""The port of the action of a kick against the original's, in play: a steered player is told to kick, and every look for a movement and every frame of the
kick is compared.

The match runs in the original. Where the action looks for a movement (0x140724CC0), and where a frame of it begins (a changed command 0x1407253D0, the step
0x140719F20), it is stopped; what the memory holds is written down, the original goes on to the end of that routine, and the port does the same from what was
written down. Two answers are taken from the original's run: on which side he goes round an opponent (0x1406D9A90, compared by kick_bend_check.py) and when somebody else will touch the ball. A frame in which an opponent
breaks the kick off (0x140718950, compared by kick_break_check.py) is counted as 'opponent'.
Research tool (docs/me/slice-b.md, B6).

usage: kick_live.py <library> <exe> <image> <ucrtbase.img> <player> <case> [then=<seed>:<kicks>] [only=<kick>,...] [store=<file>] [all]
case: part,part,...: <type, hex>:<degrees>:<strength>*<frames>, a kick K<type>:<degrees>:<power>[:<flags>]*<frames>, none*<frames>; a power 40-110/5 rises by 5 in
each frame.
then: after the case the match is held, and so many made-up kicks are played from there, each from the same moment.
all: prints every frame, not only what differs.
"""
from __future__ import annotations

import collections
import random
import struct
import sys
import time

from unicorn.x86_const import UC_X86_REG_RIP, UC_X86_REG_XMM1, UC_X86_REG_XMM2

from dribble_check import OBJECT, ORDER, load_port
from dribble_live import ONLY_HERE, Play
from kick_check import COMMAND, KEEPER, PITCH, SITUATION, WAY_ROUND, Bench, Kick, KickCase, call_port
from kick_choice_check import CHOICE
from kick_fit_check import around
from match_frames import PLAYERS, MatchFrames
from move_check import GENERATOR, INFO, PATH, REGISTRY, get
import pesemu
from pesemu import RET_GUARD, STACK, STACK_SIZE
from port_check import by_goal, pitch_block, write_calls

LOOK, CHANGE, STEP, OWN = 0x140724CC0, 0x1407253D0, 0x140719F20, 128
OPPONENTS_DECIDED, FLAGS, MEETS = 0x14071B98B, 9312, 0x200      # behind the call of 0x140718950: 2 when an opponent is in the kick's way
TOUCH_IN, BEND, WAY = 88, 108, -14          # in the block of KickCase.more_facts; in the packed kick of open_kick_blocks
RESULT = struct.Struct('<iiiifffiifiii3fi3f3fiifififiiiiif4ii')
OWNED = ((8, 'f', 'aim x'), (12, 'f', 'aim y'), (16, 'f', 'aim z'), (24, 'f', 'power before'), (32, 'i', 'run-up clip'), (36, 'i', 'run-up frames'), (40, 'f', 'run-up facing'),
         (44, 'B', 'replaces'), (45, 'B', 'replaced'), (48, 'f', 'power taken'), (52, 'i', 'frames final'), (56, 'B', 'changes'), (57, 'B', 'since change'), (60, 'i', 'begun in'), (64, 'i', 'first frame'),
         (68, 'i', 'looked in'), (72, 'f', 'place x'), (76, 'f', 'place y'), (80, 'f', 'place z'), (84, 'f', 'step after x'), (88, 'f', 'step after y'), (92, 'f', 'step after z'), (96, 'h', 'frames'),
         (99, 'B', 'second touch'), (100, 'B', 'steady'), (101, 'B', 'nearly'), (102, 'B', 'mirrored'), (104, 'f', 'facing'), (108, 'f', 'play speed'), (112, 'f', 'skipped'))
KEPT = ((9305, 'B', 'aim kind'), (9308, 'b', 'step'), (9309, 'b', 'step before'), (9310, 'b', 'next'), (10066, 'h', 'type'), (10068, 'b', 'height'), (10069, 'b', 'column'), (10070, 'b', 'in run'),
        (10072, 'f', 'look turn'), (10076, 'f', 'turned from'), (10080, 'f', 'turned share'), (10084, 'f', 'stance'), (10088, 'f', 'run-up seconds'), (10092, 'f', 'most power'), (9340, 'f', 'facing before'),
        (9344, 'f', 'run x'), (9352, 'f', 'run z'), (3044, 'f', 'direction'), (11208, 'f', 'asked direction'), (11216, 'f', 'asked power'), (11252, 'f', 'asked aim x'), (11256, 'f', 'asked aim y'),
        (11260, 'f', 'asked aim z'))
NEARLY = ('place', 'step after', 'facing', 'glide', 'spin', 'run-up facing', 'aim', 'direction', 'asked aim')   # a turn out of a clip's own quaternion ends in other last digits


class Asked(KickCase):
    """What the original asks of the body, noted down."""

    def __init__(self, m: MatchFrames, action: int) -> None:
        super().__init__(m, action)
        self.asked: dict[str, object] = {}
        asked = self.asked
        x = lambda register: struct.unpack('<f', struct.pack('<I', m.mu.reg_read(register) & 0xffffffff))[0]
        stack = lambda n, kind: get(m.read(m.reg('rsp') + 8 + 8 * n, struct.calcsize(kind)), 0, kind)
        short = lambda register: struct.unpack('<h', struct.pack('<H', m.reg(register) & 0xffff))[0]
        place = lambda at: struct.unpack('<3f', m.read(at, 12))
        def note(address: int, part: int, call) -> None: m.on(address, lambda e: call() if m.reg('rcx') == action + part else None)
        def glide(last) -> None:
            for name in ('slide', 'settle', 'most change'): asked.pop(name, None)
            asked['glide'] = *place(m.reg('rdx')), m.reg('r9') & 0xffffffff, *place(stack(4, 'Q')), *last()
        note(0x1406F0F70, 0, lambda: asked.update(clip=(short('rdx'), bool(m.reg('r9') & 0xff), stack(5, 'f'), stack(4, 'f'), x(UC_X86_REG_XMM2), stack(6, 'i'))))
        def spins():
            if not 0x141EB56D0 <= m.pointer(m.reg('rsp')) < 0x141EB5810:           # those set his front, which is noted by itself
                asked.update(spin=(x(UC_X86_REG_XMM2), m.reg('r9') & 0xffffffff, bool(stack(6, 'i') & 0xff)))
        note(0x141EB35A0, 1232, spins)
        note(0x141EB34B0, 1232, lambda: asked.update(spin=(self.f(m.reg('r8')), m.reg('r9') & 0xffffffff, bool(stack(6, 'i') & 0xff))))
        note(0x141EB39A0, 1064, lambda: glide(lambda: place(stack(5, 'Q'))))
        note(0x141EB3910, 1064, lambda: glide(lambda: (None, None, None)))
        note(0x141EB38F0, 1064, lambda: asked.update({'slide': short('rdx')}))
        note(0x141EB3900, 1064, lambda: asked.update({'settle': short('rdx')}))
        note(0x141EB3AC0, 1064, lambda: asked.update({'most change': 1.0}))
        note(0x141EB56D0, 0, lambda: asked.update(facing=self.f(m.reg('rdx'))))
        note(0x141EB5760, 0, lambda: asked.update(facing=x(UC_X86_REG_XMM1)))
        note(0x141EB3830, 1176, lambda: asked.update(lift=(x(UC_X86_REG_XMM1), m.reg('r8') & 0xffffffff, m.reg('r9') & 0xffffffff, stack(4, 'i'), False)))
        note(0x141EB2540, 1176, lambda: asked.update(lift=(*asked['lift'][:4], True)))
        note(m.pointer(m.pointer(action + 1176) + 8), 1176, lambda: asked.update(lift='ends'))
        note(0x1406EEBB0, 0, lambda: asked.update(leaves=m.reg('rdx') & 0xffffffff))
        def decided(e) -> None:
            if m.reg('rax') & 0xffffffff == 2: asked['broken off'] = True
        m.on(OPPONENTS_DECIDED, decided)


def alike(key: str, x, y) -> bool:
    if isinstance(x, tuple) and isinstance(y, tuple) and len(x) == len(y):
        return all(p is None or p == q or (key in NEARLY and isinstance(p, float) and abs(p - q) < 1e-2) for p, q in zip(x, y))
    return x == y or (any(key.startswith(n) for n in NEARLY) and isinstance(x, float) and isinstance(y, float) and abs(x - y) < 1e-2)


def of_the_body(theirs: dict, mine: dict, after: bytes, before: bytes) -> None:
    """What the original wrote into the action object instead of asking for it, in the words of the port."""
    theirs['meets'] = get(after, FLAGS, 'I') & MEETS != 0
    if 'leaves' in theirs: theirs['speed class'] = get(after, 9306, 'b')
    if 'leaves' in mine: mine.setdefault('speed class', get(before, 9306, 'b'))
    if get(after, 3052, 'f') != get(before, 3052, 'f'): theirs['way'] = get(after, 3052, 'f')
    elif mine.get('way') == get(after, 3052, 'f'): mine.pop('way')
    if 'glide' in theirs:
        for key, none in (('slide', 0), ('settle', 0), ('most change', 0.0)): theirs.setdefault(key, none)


def ours(data: bytes) -> dict[str, object]:
    v = RESULT.unpack_from(data)
    out: dict[str, object] = {}
    if v[0]: out['missing'] = True
    if v[1]: out['clip'] = v[2], bool(v[3]), v[4], v[5], v[6], v[7]
    if v[8]: out['spin'] = v[9], v[10], bool(v[11])
    if v[12]: out.update({'glide': v[13:23], 'slide': v[23], 'settle': v[24], 'most change': v[25]})
    if v[26]: out['facing'] = v[27]
    if v[28]: out['way'] = v[29]
    if v[30]: out['leaves'] = v[31]
    if v[30] and v[32]: out['speed class'] = v[33]
    if v[34]: out['lift'] = 'ends' if v[34] == 2 else (*v[35:39], bool(v[39]))
    out['meets'] = v[40] != 0
    return out


class KickPlay(Play):
    reader, stops = Asked, ((LOOK, 'look'), (CHANGE, 'change'), (STEP, 'step'))

    def __init__(self, library: str, exe: str, image: str, crt: str, player: int) -> None:
        self.m = m = MatchFrames(exe, image, crt)
        self.port, self.player, self.comparing, self.i = load_port(library), player, False, player
        self.action = m.pointer(m.pointer(PLAYERS + 8 * player) + 2008)
        self.case = None
        self.pending: dict | None = None
        self.stopped: tuple[str, int] | None = None
        self.around_opponent, self.touch_in = 0, 255
        real = m._on_replaced
        def gate(uc, address, size, data) -> None:
            if self.comparing and address in ONLY_HERE: real(uc, address, size, data)
        self.gate = gate
        m.on(0x1404294C0, lambda e: self.steer())
        for address, name in self.stops: m.on(address, lambda e, name=name: self.stop(name))
        code = m.read(0x140700000, 0x160000)
        def answered(e) -> None: self.around_opponent = m.reg('rax') & 0xff
        for n in range(len(code) - 5):
            if code[n] == 0xE8 and 0x140700000 + n + 5 + get(code, n + 1, 'i') == WAY_ROUND: m.on(0x140700000 + n + 5, answered)
        def chooses(e) -> None: self.touch_in = self.case.i(m.reg('r8') + 260)
        m.on(CHOICE, chooses)
        m.mu.ctl_flush_tb()

    def blocks(self, *arguments) -> list[bytes]: return Bench.blocks(self, *arguments)

    def stop(self, name: str) -> None:
        if self.comparing or self.stopped is not None or self.m.reg('rdx') != self.action or self.pending and not (name == 'step' and self.pending['name'] == 'change'): return
        self.stopped = name, self.m.reg('rcx')
        self.m.mu.emu_stop()

    def frame(self, message: bytes):
        """One frame of the match: how it ended, and a verdict for each look and each step in it."""
        m, self.stopped, self.pending, verdicts = self.m, None, None, []
        if message: m.messages[0] = message
        end = m.frame()
        while self.stopped is not None:
            (name, own), at = self.stopped, m.mu.reg_read(UC_X86_REG_RIP)
            if at not in [address for address, _ in self.stops]: raise RuntimeError('stopped at %#x' % at)
            back = m.pointer(m.reg('rsp'))
            context = m.mu.context_save()
            if self.pending is None:
                self.pending = self.write_down(name, own)
                self.case.asked.clear()
            m.mu.context_restore(context)
            m._stop = None
            if name == 'change':
                self.stopped = None
                m.mu.emu_start(at, RET_GUARD, count=100_000_000)
            else:
                m.mu.ctl_remove_cache(back, back + 1)                         # code translated before does not stop there
                m.mu.emu_start(at, back, count=100_000_000)                   # `stopped` still holds: nothing inside stops it
                if m.mu.reg_read(UC_X86_REG_RIP) != back: return 'inside: %s at %#x' % (m._stop, m.mu.reg_read(UC_X86_REG_RIP)), verdicts
                context = m.mu.context_save()
                verdicts.append(self.judge(name, own, m.reg('rax') & 0xff))
                m.mu.context_restore(context)
                self.stopped = self.pending = None
                m.mu.emu_start(back, RET_GUARD, count=100_000_000)
            end = m._stop or ('returned' if m.mu.reg_read(UC_X86_REG_RIP) == RET_GUARD else 'stopped at %#x' % m.mu.reg_read(UC_X86_REG_RIP))
        return end, verdicts

    def write_down(self, name: str, own: int) -> dict:
        """What the port will need, read by the original's own readers; the memory is as before afterwards."""
        m, a, i = self.m, self.action, self.player
        asked = m.reg('r9')
        order = Kick()
        if name == 'look':
            order.action, order.command, order.look_at = m.read(asked + 184, 4)[0], m.read(m.pointer(asked + 192), COMMAND), struct.unpack('<3f', m.read(asked + 200, 12))
            order.aim_kind, order.ignores, order.dives, request = m.read(asked + 212, 1)[0], m.read(asked + 112, 1)[0], m.read(asked + 117, 1)[0], bytes(2304)
        else:
            at = m.reg('r8') if name == 'change' else m.pointer(m.reg('r8'))
            request = m.read(at, 2304)
            order.action, order.command, order.look_at, order.aim_kind = get(request, 4, 'i'), request[1516:1516 + COMMAND], struct.unpack_from('<3f', request, 32), request[0]
        order.run_up_facing, order.power_before, order.first_frame = (get(m.read(own + n, 4), 0, form) for n, form in ((40, 'f'), (24, 'f'), (64, 'i')))
        before, facts, speed = self.look_around(own, OWN)
        c, given, clip = self.case, before[1][1], get(m.read(a + 2784, 2), 0, 'h')
        blocks, kick, more = around(self, order, given, facts, bytes(SITUATION))
        doing = [m.read(c.action(p), 64) for p in range(22)]
        side = get(m.read(m.pointer(c.registry + 40 * 0xA1 + 40 * (i > 10)) + 596, 1), 0, 'b')
        state = m.pointer(a + INFO + 0x3008)
        goal = by_goal(m, m.pointer(state + 24), side)
        more += struct.pack('<22i22i', *(get(d, 26, 'H') < get(d, 28, 'H') for d in doing), *(d[60] for d in doing))
        more += struct.pack('<f4i', c.f(goal + 8 * (c.b(goal + 178 + i) + (11 if i > 10 else 0)) + 4), 0, c.call(KEEPER, state, 1 if i < 11 else 0)[0] & 0xffff, get(given, 2812, 'h'), 0)
        blocks[1], blocks[4], blocks[5] = request.ljust(ORDER, b'\0'), given[GENERATOR:GENERATOR + 4], bytes(SITUATION)
        blocks += kick + [before[2][1], more, pitch_block(m, m.pointer(state + 24)).data, struct.pack('<iiffii', name == 'look', name == 'change', c.seconds, speed, c.b(a + 10260), c.b(a + 10262)) + given[44 + 12 * int(c.rate * 3 / 60 + 0.5):][:12]]
        for at, data in before: m.write(at, data)
        self.comparing, pesemu.STACK_SIZE = False, STACK_SIZE
        what = '%s: action %d step %d clip %d at %d, touch %d' % (name, given[2761], given[9308], clip, c.made['elapsed'], get(given, 2788, 'h'))
        return {'name': name, 'blocks': blocks, 'what': what}

    def look_around(self, own: int, size: int):
        """The memory as it is, and what the original's readers say of the player and the others."""
        m, a, i = self.m, self.action, self.player
        anim, path = m.pointer(a + 2568), m.pointer(m.pointer(REGISTRY) + 64)
        regions = [(STACK, STACK_SIZE), (a, OBJECT), (own, size), (path, PATH), (anim, 1024), (m.pointer(anim + 240), 1024)]
        before = [(at, m.read(at, size)) for at, size in regions]
        self.comparing, pesemu.STACK_SIZE = True, STACK_SIZE // 2        # calls start further down than the match's own
        if self.case is None:
            m._on_replaced, kept = self.gate, m._on_replaced
            self.case = self.c = self.reader(m, a)
            self.pitch = m.read(m.pointer(self.c.registry + 10920), PITCH)
            m._on_replaced = kept
            m.define(self.case.scratch, bytes(8192), 'movement', 'results of the readers')
            self.places: list[int] = []      # where the animation keeps the speed of the clip he is in
            m.on(0x141AF33A9, lambda e: self.comparing and self.places.append(m.reg('rax') + 8 * m.reg('rcx') + 0x14))
            m.mu.ctl_flush_tb()
        c = self.case
        self.places.clear()
        c.call(0x141AF3330, c.anim, 0, 0)
        speed = c.f(self.places[0])
        body, clip = m.pointer(c.registry + 40 * 0xF3 + 40 * i), get(m.read(a + 2784, 2), 0, 'h')
        c.seconds = next((c.f(a + 860 + 20 * row) for row in range(min(c.i(a + 1056), 10)) if c.i(a + 852 + 20 * row) == clip), 0.0)
        c.made = {'energy': c.call(0x140A58550, body, i)[0] & 0xffffffff, 'short': c.call(0x140A581C0, body, i)[0] & 0xffffffff, 'elapsed': int(c.rate * c.seconds + 0.5), 'may_run': 0, 'takes': 0,
                  'covers': 255, 'team_frames': 0, 'wet': 0, 'staged': 0, 'gets_pass': 0, 'number': 7}
        c.moves = [c.moving(p) for p in range(22)]
        return before, c.facts(i, c.neighbours()), speed

    def judge(self, name: str, own: int, answer: int):
        m, a, asked = self.m, self.action, dict(self.case.asked)
        blocks, what = self.pending['blocks'], self.pending['what']
        facts, kick = bytearray(blocks[11]), bytearray(blocks[16])
        struct.pack_into('<i', facts, TOUCH_IN, self.touch_in), struct.pack_into('<i', facts, BEND, self.around_opponent)
        kick[WAY] = self.around_opponent
        blocks[11], blocks[16] = bytes(facts), bytes(kick)
        after, kept = m.read(a, OBJECT), m.read(own, OWN)
        error, done = call_port(self.port, b'kick_action', blocks)
        if error: return 'left', what, {'port': (error, '')}, None
        differs: dict[str, tuple] = {}
        def compare(key: str, x, y) -> None:
            if not alike(key, x, y): differs[key] = x, y
        if name == 'look':
            compare('found', answer != 0, get(done[5], 0, 'i') != 0)
        else:
            mine = ours(done[5])
            theirs = asked
            if theirs.pop('broken off', False): return 'opponent', what, differs, None
            of_the_body(theirs, mine, after, blocks[0])
            for key in theirs.keys() | mine.keys(): compare(key, theirs.get(key), mine.get(key))
        for table, x, y in ((OWNED, kept, done[21]), (KEPT, after, done[0])):
            for at, kind, key in table: compare(key, *(max(v, 0) if key == 'in run' else v for v in (get(x, at, kind), get(y, at, kind))))   # -1: no movement
        compare('random numbers', get(after, GENERATOR, 'I'), get(done[4], 0, 'I'))
        return 'different' if differs else 'equal', what, differs, list(zip(blocks, done))


def commands(case: str, player: int):
    for part in case.split(','):
        what, _, count = part.partition('*')
        first, *rest = what.split(':')
        if first.startswith('K') and '-' in rest[1]:
            ends, step = rest[1].split('/')
            powers = list(range(int(ends.split('-')[0]), int(ends.split('-')[1]) + 1, int(step)))
        else: powers = [int(rest[1])] * int(count or 1) if rest else [0] * int(count or 1)
        for power in powers:
            if first == 'none': yield b''
            elif first.startswith('K'): yield struct.pack('<4BHBBIBB', int(first[1:], 16), 0, 0, 0, int(rest[0]), 0, power, int(rest[2], 0) if len(rest) > 2 else 0, 255, player)
            else: yield struct.pack('<4BI', int(first, 16), 0, 0, 0, int(rest[0]) | power << 9)


def made_up(r: random.Random) -> str:
    """Some steps with the ball, a kick whose power rises, and where he is to go afterwards."""
    way = r.randrange(360)
    parts = ['%s:%d:%d*%d' % (r.choice(('46', '46', '47')), way, r.choice((60, 100, 127)), r.randrange(0, 14))]
    if r.random() < 0.3: parts.append('46:%d:100*%d' % ((way + r.choice((-135, -90, -45, 45, 90, 180))) % 360, r.randrange(2, 9)))
    kind = r.choice((0x50, 0x50, 0x52, 0x52, 0x52, 0x53, 0x55, 0x55, 0x55, 0x57, 0x58))
    flags = r.choice((0, 0, 0, 0, 1, 8, 0x10, 0x10, 0x20 if kind == 0x50 else 0))
    first, step, many = r.randrange(5, 110), r.choice((3, 5, 8)), r.randrange(1, 14)
    parts.append('K%x:%d:%d-%d/%d:%d' % (kind, r.choice((way, r.randrange(360))), first, min(127, first + step * (many - 1)), step, flags))
    after = r.choice(('none', '34', '35', '35', '37'))
    return ','.join(parts + [(after if after == 'none' else '%s:%d:%d' % (after, r.randrange(360), r.choice((60, 127)))) + '*60'])


def main() -> None:
    library, exe, image, crt, player, case = sys.argv[1:7]
    option = lambda name: next((x.split('=', 1)[1] for x in sys.argv if x.startswith(name + '=')), '')
    play, count, stored, t, types = KickPlay(library, exe, image, crt, int(player)), collections.Counter(), [], time.time(), collections.Counter()

    def go(case: str, name: str, until_over: bool) -> None:
        kicked = 0
        for n, message in enumerate(commands(case, int(player)), 1):
            end, verdicts = play.frame(message)
            for kind, what, differs, calls in verdicts:
                count[kind] += 1
                if kind not in ('equal', 'opponent') or 'all' in sys.argv: print(name, 'frame', n, what, kind, {k: d for k, d in list(differs.items())[:16]}, flush=True)
                if kind == 'equal' and store: stored.append(calls)
            if end != 'returned':
                print(name, 'frame', n, end)
                count['stopped'] += 1
                break
            doing = play.m.read(play.action + 2761, 1)[0]
            if doing in (8, 9, 10):
                if not kicked: count['kicks'] += 1
                kicked = 1
                types[get(play.m.read(play.action + 10066, 2), 0, 'h')] += 1
            elif kicked and until_over:
                kicked += 1
                if kicked > 3: break

    store, then = option('store'), option('then')
    go(case, 'case', False)
    if then:
        seed, many = map(int, then.split(':'))
        play.m.checkpoint()
        for k in [int(x) for x in option('only').split(',') if x] or range(many):
            play.m.rewind()
            made = made_up(random.Random('%d %d' % (seed, k)))
            before = count['equal'], count['different'] + count['left']
            go(made, 'kick %d' % k, True)
            print('kick', k, made, 'equal %d, not %d' % (count['equal'] - before[0], count['different'] + count['left'] - before[1]), flush=True)
    print('in %d s:' % (time.time() - t), dict(count), 'frames by type', dict(types.most_common()))
    if store and stored: write_calls(store, {'kick_action': stored})


if __name__ == '__main__':
    if len(sys.argv) < 7: sys.exit(__doc__)
    main()
