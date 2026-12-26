#!/usr/bin/env python3
"""The port of the test whether a movement for a type of kick meets the ball (0x140829E80), against the original's, with the made-up situations of
kick_check.py. Research tool.

For every situation several types of kick are tried one after the other, as the search of the original does: each gets what the ones before have found.
Taken out in both: opponents in the way (0x14082C5D0: nobody) and the second try for types 11 and 13 (0x14082D2D0: no); given to both: on which side
he goes round an opponent (0x1406D9A90).

usage: kick_fit_check.py <library> <exe> <image> <ucrtbase.img> <player> <situations> [seed] [types per situation] [workers=<n>] [only=<situation>,...] [store=<file>] [show=<situation>:<try>,...]
"""
from __future__ import annotations

import collections
import math
import multiprocessing
import random
import struct
import sys
from types import SimpleNamespace

from kick_check import SITUATION, WAY_ROUND, Bench, Kick, call_port
from dribble_check import load_port
from move_check import GENERATOR, RUN, get
import port_check
from port_check import ENVIRONMENT, FRAME_RATE, MODE, Block, kick_facts, open_kick_blocks, write_calls

FIT, IN_THE_WAY, SECOND_TRY = 0x140829E80, 0x14082C5D0, 0x14082D2D0
MOTIONS, TOUCH_FRAME, NUMBER, LAST_KMH = 0x1406B0ED0, 0x1406B03D0, 0x1406EA7B0, 0x1406EA110
TYPES, RESULT = 151, 268
with open(port_check.CONSTANTS, 'rb') as f: BALL = (raw := f.read())[16:16 + get(raw, 12, 'I')]
OWN_MOVEMENTS = (815, 118718, 123447, 134448, 134563, 4522, 3582, 3997)     # numbers of players with movements of their own
SEEN = ((0, 'i', 'type'), (4, 'i', 'height'), (8, 'i', 'column'), (12, 'i', 'in run'), (16, 'B', 'mirrored'), (20, 'i', 'frames'), (28, 'i', 'skipped'), (32, 'i', 'reason'), (40, 'i', 'nearly'),
        (44, 'B', 'nothing nearly'), (48, 'f', 'nearest'), (52, 'B', 'second touch'), (53, 'B', 'steady'), (56, 'f', 'facing'), (220, 'B', 'air tried'), (221, 'B', 'again'), (222, 'B', 'keeps up'), (224, 'i', 'run-up clip'),
        (228, 'i', 'run-up frames'), (232, 'f', 'run-up facing'), (236, 'f', 'place x'), (240, 'f', 'place y'), (244, 'f', 'place z'), (248, 'f', 'aim x'), (252, 'f', 'aim y'), (256, 'f', 'aim z'),
        (264, 'B', 'fits'))
NEARLY = {'facing': 0.01, 'run-up facing': 0.01, 'place x': 1e-4, 'place y': 1e-4, 'place z': 1e-4, 'nearest': 1e-3}      # a turn out of a clip's own quaternion ends in other last digits


def fresh() -> bytes:
    """What the search starts with (0x1408364D0)."""
    r = bytearray(RESULT)
    for at, kind, value in ((0, 'i', TYPES), (24, 'f', 1.0), (32, 'i', 7), (40, 'i', TYPES), (48, 'f', 2500.0), (224, 'i', 4389)): struct.pack_into('<' + kind, r, at, value)
    return bytes(r)


def more_of_player(b: Bench) -> None:
    """The touch of the clip he plays, others who kick, and what a kick he has behind him left."""
    c, r, a, put = b.c, b.make.r, b.action, b.make.put
    clip, now = get(b.m.read(a + 2784, 2), 0, 'h'), int(c.rate * c.seconds + 0.5)
    touch = c.call(TOUCH_FRAME, c.call(MOTIONS)[0], clip & 0xffff, 0, 0, 0, floats=(None, None, 1.0))[0] & 0xffff if b.make.kicking else 0
    put(a + 2786, 'hh', now, min(touch, 300))
    put(a + 2768, 'I', c.i(a + 2768) & 0xffbfffff | (r.random() < 0.2) << 22)
    put(a + 10066, 'hBBB', r.randrange(TYPES), r.randrange(12), r.randrange(18), r.randrange(2))
    put(a + 32 + 3012, 'f', r.uniform(0, 360))
    put(a + 2844, 'f', c.call(LAST_KMH, a + RUN, 1)[1])      # kept twice: here as the match publishes it
    put(c.abilities(b.i) + 44, 'B', r.randrange(40, 100))
    put(c.abilities(b.i) + 53, 'B', r.randrange(4)), put(c.abilities(b.i) + 14, 'B', r.randrange(20))
    c.made['number'] = r.choice(OWN_MOVEMENTS) if r.random() < 0.15 else 5000
    for p in range(22):
        if r.random() > 0.15: continue
        put(c.action(p) + 1, 'B', r.choice((8, 9, 10)))
        put(c.action(p) + 26, 'HH', now := r.randrange(20), now + r.randrange(-3, 15) & 0xffff)
        put(c.action(p) + 60, 'B', r.random() < 0.3)
    touches = c.m.pointer(c.m.pointer(a + 2744 + 0x3008) + 224) + 1574552
    last = b.m.read(touches, 100)
    b.m.write(touches + 100, last)          # two records of the last touch: here always the same


def around(b: Bench, k: Kick, given: bytes, facts: bytes, theirs: bytes) -> tuple[list[bytes], list[bytes], bytes]:
    """What the port reads: the blocks of the situation, the kick he is in or has behind him, more of the player."""
    m, c, i, a = b.m, b.c, b.i, b.action
    known = kick_facts(m, i)
    m.write(a, given)
    block = lambda address, size: Block(address, bytes(m.read(address, size)))
    adapter = SimpleNamespace(m=m, facts={a: known}, block=block, ball_world=lambda: [Block(0, BALL), block(FRAME_RATE, 4), block(m.pointer(m.pointer(0x1436F3DC8) + ENVIRONMENT) + MODE, 2)])
    kick = [x.data for x in open_kick_blocks(adapter, a)]
    number = c.call(NUMBER, a)[0] & 0xffffffff
    def left_to_touch(p: int) -> int:
        doing = m.read(c.action(p), 64)
        return get(doing, 28, 'H') - get(doing, 26, 'H') - 1 if doing[1] in (8, 9, 10) and doing[60] == 0 else -2**31
    more = struct.pack('<3iIi22i', c.b(c.abilities(i) + 44), get(given, 2788, 'h'), get(given, 2768, 'I') >> 22 & 1, number, c.b(c.abilities(i) + 14), *map(left_to_touch, range(22)))
    blocks = b.blocks(k, given, facts, theirs)
    blocks[5] = theirs
    return blocks, kick, more


def differences(theirs: bytes, mine: bytes) -> dict:
    out = {}
    for at, form, name in SEEN:
        x, y = get(theirs, at, form), get(mine, at, form)
        if x != y and not (name in NEARLY and math.isfinite(x) and abs(x - y) <= NEARLY[name] * max(1.0, abs(x) if name == 'nearest' else 1.0)): out[name] = x, y
    return out


forked = None


def call_forked(numbers) -> tuple: return forked(numbers)


def main() -> None:
    library, exe, image, crt, player, cases = sys.argv[1:7]
    numbers = [int(x) for x in sys.argv[7:] if x.isdigit()]
    seed, tries = numbers[0] if numbers else 1, numbers[1] if len(numbers) > 1 else 8
    only = next(([int(n) for n in x[5:].split(',')] for x in sys.argv if x.startswith('only=')), None) or range(int(cases))
    store = next((x[6:] for x in sys.argv if x.startswith('store=')), '')
    shown = {tuple(map(int, x.split(':'))) for y in sys.argv if y.startswith('show=') for x in y[5:].split(',')}

    def part(numbers: range | list) -> tuple:
        port, b = load_port(library), Bench(exe, image, crt, int(player), seed)
        m, c, i, a = b.m, b.c, b.i, b.action
        way_round = [0]
        m.replace(WAY_ROUND, lambda e: e.reg('rax', way_round[0]))
        for address in (IN_THE_WAY, SECOND_TRY): m.replace(address, lambda e: e.reg('rax', 0))
        m.mu.ctl_flush_tb()
        b.begin()
        result = b.asked + 1024
        good, fits, wrong, left, examples, stored, reasons = 0, 0, collections.Counter(), collections.Counter(), [], [], collections.Counter()
        for n in numbers:                           # each situation has a generator of its own: a single one can be repeated
            b.make.r = r = random.Random('%d %d' % (seed, n))
            way_round[0] = r.randrange(4)
            k, _, facts, run = b.situation(lambda: more_of_player(b))
            if not run.ok:
                left[run.stop[:80]] += tries
                continue
            theirs, given = m.read(b.seen, SITUATION), m.read(a, 15360)
            try: blocks, kick, more = around(b, k, given, facts, theirs)
            except RuntimeError as e:
                left[str(e)[:80]] += tries
                continue
            found = fresh()
            for t in range(tries):
                kind, feet, chases, other = r.randrange(TYPES), r.choice((0, 0, 1, 1, 2, 3)), int(r.random() < 0.3), int(r.random() < 0.3)
                m.write(a, given), m.write(b.seen, theirs), m.write(result, found)
                run = m.call(FIT, kind, feet, b.seen, result, chases, other, max_insns=8_000_000)
                if not run.ok:
                    left[run.stop[:80]] += 1
                    continue
                after = bytearray(m.read(result, RESULT))
                after[264:268] = struct.pack('<I', run.rax & 0xff)
                random_after = m.read(a + GENERATOR, 4)
                mine = blocks[:4] + [given[GENERATOR:GENERATOR + 4]] + blocks[5:] + kick + [found, struct.pack('<4i', kind, feet, chases, other) + more]
                error, done = call_port(port, b'kick_fit', mine)
                if error:
                    left[error] += 1
                    continue
                differs = differences(after, done[21])
                if random_after != done[4]: differs['random numbers'] = random_after.hex(), done[4].hex()
                fits += after[264]
                reasons[get(after, 32, 'i')] += 1
                if (n, t) in shown or differs and len(examples) < 14:
                    examples.append((n, t, dict(type=kind, feet=feet, chases=chases, other=other, run=get(theirs, 44, 'i'), up=theirs[93], moves=theirs[148]), {name: get(after, at, form) for at, form, name in SEEN[:8]} if (n, t) in shown else '', differs))
                if differs:
                    for name in differs: wrong[name] += 1
                    wrong['cases'] += 1
                else:
                    good += 1
                    if store: stored.append(list(zip(mine, done)))
                found = fresh() if after[264] and r.random() < 0.7 else bytes(after[:264]) + bytes(4)
        return good, fits, wrong, left, examples, stored, reasons

    workers = next((int(x[8:]) for x in sys.argv if x.startswith('workers=')), 1)
    if workers == 1: parts = [part(only)]
    else:
        global forked                               # each worker opens the image itself: copies of a running emulator would share its memory
        forked = part
        with multiprocessing.get_context('fork').Pool(workers) as pool: parts = pool.map(call_forked, [only[n::workers] for n in range(workers)], 1)
    good, fits = (sum(x[n] for x in parts) for n in (0, 1))
    wrong, left, reasons = (sum((x[n] for x in parts), collections.Counter()) for n in (2, 3, 6))
    examples, stored = ([e for x in parts for e in x[n]] for n in (4, 5))
    print('%d tries: %d equal (%d fit), %d different, %d not compared' % (len(only) * tries, good, fits, wrong.pop('cases', 0), sum(left.values())), dict(wrong.most_common(30)))
    print('   reasons', dict(sorted(reasons.items())))
    for why, count in left.most_common(5): print('   not compared', count, why)
    for e in examples: print('   case', *e[:3], e[3], {x: y for x, y in list(e[4].items())[:5]})
    if store and stored: write_calls(store, {'kick_fit': stored})


if __name__ == '__main__':
    if len(sys.argv) < 7: sys.exit(__doc__)
    main()
