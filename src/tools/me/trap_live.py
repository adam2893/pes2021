#!/usr/bin/env python3
"""The port of the action that takes a ball against the original's, in play: every frame of a trap is compared, from the beginning of its movement until he goes on.

The match runs in the original with made-up buttons and sticks (player_follow.py). Where a frame of the action begins (0x140797CD0) it is stopped; what the
memory holds is written down, the original goes on to the end of that routine, and the port does the same from what was written down (as kick_live.py does
for the kick). What the touch does to the ball, and the mistake it leaves in the action's data, are not compared. Research tool (docs/me/slice-b.md, B7).

usage: trap_live.py <library> <exe> <image>+<state> <ucrtbase.img> <player> <case> [then=<seed>:<traps>] [only=<trap>,...] [store=<file>] [bad=<file>] [all]
case: part,part,...: P<buttons>:<degrees>:<strength>*<frames>; `P-:0:0*30` is nothing at all. The first controller's player is always the one named.
then: after the case the match is held, and so many made-up ways of holding the sticks are played from there, each from the same moment.
store, bad: keeps every call, or only those that differ, for match_port_test.
all: prints every frame, not only what differs.
"""
from __future__ import annotations

import collections
import random
import struct
import sys
import time

from dribble_check import DRIBBLE, OBJECT, ORDER, DribbleCase
from dribble_check import OWN as DRIBBLE_OWN
from kick_check import SITUATION, call_port
from kick_live import RESULT, Asked, KickPlay, alike, of_the_body, ours
from move_check import CONSTANTS, GENERATOR, INFO, REGISTRY, get
import pesemu
from pesemu import STACK_SIZE
import player_follow
from port_check import pitch_block, write_calls
from trap_check import ACTION_DATA, TRAP, Traps

STEP, OWN, TOUCHES, PATH_FLAGS = 0x140797CD0, 256, (0x14079BD10,), 10520
OWNED = ((8, 'h', 'row'), (10, 'B', 'column'), (11, 'B', 'pace'), (12, 'B', 'pace after'), (13, 'B', 'comes'), (16, 'f', 'facing at the start'), (20, 'f', 'turns from'), (24, 'B', 'height'), (25, 'B', 'left'),
         (26, 'B', 'kind'), (28, 'f', 'wanted turn'), (32, 'i', 'skipped'), (39, 'B', 'spins at'), (56, 'B', 'runs on'), (57, 'B', 'from below'), (58, 'B', 'from above'), (64, 'f', 'aim at begin'),
         (68, 'f', 'aim'), (72, 'f', 'turn'), (76, 'f', 'play speed'), (81, 'B', 'looks left'), (84, 'f', 'way at the touch'), (88, 'f', 'way after'), (92, 'f', 'step at the touch x'),
         (100, 'f', 'step at the touch z'), (104, 'B', 'stops'), (105, 'B', 'asked after'), (106, 'B', 'touches'), (133, 'B', 'contact'), (134, 'B', 'steady'))
SOLVED = ((52, 'f', 'kept'), (120, 'f', 'mistake x'), (124, 'f', 'mistake y'), (128, 'f', 'mistake z'), (132, 'B', 'bad touch'))      # by the touch
KEPT = ((9308, 'b', 'step'), (9309, 'b', 'step before'), (9329, 'B', 'touch'), (9311, 'b', 'turn class'), (3044, 'f', 'asked way'), (9340, 'f', 'way before'), (15000, 'f', 'meant way'),
        (9976, 'f', 'touch place x'), (9980, 'f', 'touch place y'), (9984, 'f', 'touch place z'))


class Reader(Asked):
    dribble_facts, touch_part = DribbleCase.more_facts, DribbleCase.touch_part

    def __init__(self, m, action: int) -> None:
        super().__init__(m, action)
        self.a = action
        for address in TOUCHES: m.on(address, lambda e: self.asked.update(touches=True) if m.reg('rdx') == action else None)
        # What follows in the same frame belongs to the action that takes over.
        def leaves(e) -> None:
            if m.reg('rcx') == action: self.until_left = dict(self.asked, leaves=m.reg('rdx') & 0xffffffff, class_left_with=get(m.read(action, OBJECT), 9306, 'b'))
        self.until_left: dict | None = None
        m.on(0x1406EEBB0, leaves)


class TrapPlay(KickPlay):
    reader, stops = Reader, ((STEP, 'trap'),)

    def __init__(self, *arguments) -> None:
        super().__init__(*arguments)
        m = self.m
        self.pads = [bytes(20)] * 8
        self.expected: tuple | None = None           # after a touch, which the match books at the end of the frame: the steps and the next touch
        record = m.synthetic('controller', 4096)
        m.define(record, bytes(4096), 'controller', 'made-up buttons and sticks')
        def past(e) -> None:
            age = m.reg('rdx') & 0xFFFFFFFF
            at = record + 32 * (age % 128)
            m.write(at, self.pads[-1 - age] if age < len(self.pads) else bytes(20))
            m.reg('rax', at)
        m.replace(player_follow.HISTORY, past)
        m.on(player_follow.TO_PITCH, lambda e: m.write(m.reg('rsp') + 0x28, bytes(4)))
        m.mu.ctl_flush_tb()

    def write_down(self, name: str, own: int) -> dict:
        m, a, i = self.m, self.action, self.player
        self.booked = self.expected, tuple(get(m.read(a, OBJECT), at, kind) for at, kind, _ in KEPT)
        self.expected = None
        request_at = m.pointer(m.reg('r8'))
        request = m.read(request_at, 2304)
        before, _, speed = self.look_around(own, OWN)
        c, given = self.case, before[1][1]
        c.until_left = None                         # the change into this action came before
        team = c.call(0x140A489D0, m.pointer(REGISTRY), int(i > 10))[0]
        record = c.call(0x141B59E20, c.call(0x140A3AF90, team, i)[0])[0]
        c.made['number'] = c.i(record + 232)
        facts = c.facts(i, c.neighbours())
        abilities, path, c.clip_speed = c.abilities(i), before[3][0], speed
        view = struct.pack('<3i', c.b(abilities + 24), c.b(abilities + 53), c.b(abilities + 52)) + m.read(abilities + 64, 8)
        steered = c.call(0x140479470, m.pointer(c.registry + 384), i)[0] & 0xff
        view += struct.pack('<9i', c.made['number'], c.b(a + 2824), 0, *m.read(record + 31, 2), c.b(abilities + 76) & 1, c.b(a + 9329), steered, get(request, 20, 'i'))
        glides = c.call(0x141EB3330, a + 1064)[0] & 0xff
        extra = (c.f(a + 1112), c.f(a + 1116)) if c.f(a + 1136) > get(struct.pack('<f', 0.1), 0, 'f') else (0.0, 0.0)
        view += struct.pack('<f3i2fi', c.call(0x1406E6CB0, a)[1], *struct.unpack('<2i', m.read(abilities - 80, 8)), glides, *extra, c.i(path + 10204))
        view += b''.join(Traps.other(self, n) for n in range(22))
        dribble = c.call(ACTION_DATA, a + 3136, 4)[0]
        flags = c.i(path + PATH_FLAGS)
        blocks = [given, request.ljust(ORDER, b'\0'), facts, before[3][1], given[GENERATOR:GENERATOR + 4], bytes(SITUATION), CONSTANTS, TRAP, view, before[2][1],
                  pitch_block(m, m.pointer(m.pointer(a + INFO + 0x3008) + 24)).data, c.dribble_facts(i), m.read(dribble, DRIBBLE_OWN), DRIBBLE, struct.pack('<i', flags & 0x1c != 0)]
        for at, data in before: m.write(at, data)
        self.comparing, pesemu.STACK_SIZE = False, STACK_SIZE
        what = 'step %d clip %d at %d, touch %d, way asked %.0f speed %.2f' % (given[9308], get(given, 2784, 'h'), c.made['elapsed'], get(given, 2788, 'h'), get(request, 1860, 'f'), get(request, 1508, 'f'))
        return {'name': name, 'blocks': blocks, 'what': what}

    b = property(lambda self: self)                # Traps.other reads through its bench

    def judge(self, name: str, own: int, answer: int):
        m, a, theirs = self.m, self.action, self.case.until_left or dict(self.case.asked)
        self.case.until_left = None
        blocks, what = self.pending['blocks'], self.pending['what']
        after, kept = m.read(a, OBJECT), m.read(own, OWN)
        error, done = call_port(self.port, b'trap_action', blocks)
        if error: return 'left', what, {'port': (error, '')}, None
        mine = ours(done[5])
        mine['touches'] = mine.pop('meets')
        mine['meets'], begins, touch = struct.unpack_from('<3i', done[5], RESULT.size)
        mine['meets'] = mine['meets'] != 0
        theirs.setdefault('touches', False)
        left_with = theirs.pop('class_left_with', None)
        of_the_body(theirs, mine, after, blocks[0])
        if left_with is not None: theirs['speed class'] = left_with       # a dribble that begins in the same frame gives its own
        differs = {key: (theirs.get(key), mine.get(key)) for key in sorted(theirs.keys() | mine.keys()) if not alike(key, theirs.get(key), mine.get(key))}
        after_port = bytearray(done[0])
        if begins: after_port[9329] = touch
        solved, left = theirs['touches'], 'leaves' in theirs
        if solved: self.expected = tuple(get(after_port, at, kind) for at, kind, _ in KEPT)
        for table, x, y in ((() if left else OWNED if solved else OWNED + SOLVED, kept, done[9]), (() if solved or left else KEPT, after, after_port)):
            for at, kind, key in table:
                values = get(x, at, kind), get(y, at, kind)
                if not alike(key, *values): differs[key] = values
        if self.booked[0] not in (None, self.booked[1]): differs['after the touch'] = self.booked[1], self.booked[0]
        if left:                                   # the action that follows begins in the same frame and gives its own way
            for key in ('meets', 'way'): differs.pop(key, None)
        if not solved and not left and get(after, GENERATOR, 'I') != get(done[4], 0, 'I'): differs['random numbers'] = get(after, GENERATOR, 'I'), get(done[4], 0, 'I')
        if 'leaves' in theirs: what += ', leaves for %d' % theirs['leaves']
        if theirs['touches']: what += ', touches'
        return ('missing' if mine.get('missing') else 'different') if differs else 'equal', what, differs, list(zip(blocks, done))


def held(case: str):
    for part in case.split(','):
        what, _, count = part.partition('*')
        buttons, degrees, strength = what.split(':')
        pad = struct.pack('<I4f', sum(1 << player_follow.BUTTONS[x] for x in buttons[1:].strip('-')), float(degrees), float(strength), 0, 0)
        yield from [pad] * int(count or 1)


def made_up(r: random.Random) -> str:
    """One or two directions, with or without the button for a sprint, and changes while the ball is still on its way."""
    parts = []
    while sum(int(x.partition('*')[2]) for x in parts) < 60:
        still = r.random() < 0.2
        parts.append('P%s:%d:%s*%d' % (r.choice(('-', '-', 'r')), 0 if still else r.randrange(360), 0 if still else r.choice((0.4, 1, 1)), r.choice((3, 8, 15, 30, 60))))
    return ','.join(parts)


def main() -> None:
    library, exe, image, crt, player, case = sys.argv[1:7]
    option = lambda name: next((x.split('=', 1)[1] for x in sys.argv if x.startswith(name + '=')), '')
    play, count, stored, t = TrapPlay(library, exe, image, crt, int(player)), collections.Counter(), [], time.time()
    bad = []

    def go(case: str, name: str) -> None:
        trapped = 0
        for n, pad in enumerate(held(case), 1):
            play.pads.append(pad)
            end, verdicts = play.frame(b'')
            for kind, what, differs, calls in verdicts:
                count[kind] += 1
                trapped = 1
                if kind != 'equal' or 'all' in sys.argv: print(name, 'frame', n, what, kind, {k: d for k, d in list(differs.items())[:14]}, flush=True)
                if kind == 'equal' and store: stored.append(calls)
                if kind != 'equal' and calls and option('bad'): bad.append(calls)
            if end != 'returned':
                print(name, 'frame', n, end)
                count['stopped'] += 1
                break
            if trapped and play.m.read(play.action + 2761, 1)[0] != 7:
                trapped += 1
                if trapped > 3: break
        count['traps'] += trapped > 0

    store, then = option('store'), option('then')
    go(case, 'case')
    if then:
        seed, many = map(int, then.split(':'))
        play.m.checkpoint()
        pads = list(play.pads)
        for k in [int(x) for x in option('only').split(',') if x] or range(many):
            play.m.rewind()
            play.expected = None
            play.pads[:] = pads
            made = made_up(random.Random('%d %d' % (seed, k)))
            before = count['equal'], count['different'] + count['missing'] + count['left']
            go(made, 'trap %d' % k)
            print('trap', k, made, 'equal %d, not %d' % (count['equal'] - before[0], count['different'] + count['missing'] + count['left'] - before[1]), flush=True)
    print('in %d s:' % (time.time() - t), dict(count))
    if store and stored: write_calls(store, {'trap_action': stored})
    if bad: write_calls(option('bad'), {'trap_action': bad})        # to look at them again without the original


if __name__ == '__main__':
    if len(sys.argv) < 7: sys.exit(__doc__)
    main()
