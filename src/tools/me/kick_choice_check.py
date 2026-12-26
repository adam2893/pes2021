#!/usr/bin/env python3
"""The port of the whole search for the movement of a kick (0x1408364D0), against the original's, with the made-up situations of kick_check.py.
Research tool.

Taken out in both: opponents in the way (0x14082C5D0: nobody), the second try for types 11 and 13 (0x14082D2D0: no) and getting in the way of an
opponent's kick (0x140824CE0: not tried); given to both: on which side he goes round an opponent (0x1406D9A90).

usage: kick_choice_check.py <library> <exe> <image> <ucrtbase.img> <player> <situations> [seed] [workers=<n>] [only=<situation>,...] [store=<file>]
only: also prints the types that the original has tried.
"""
from __future__ import annotations

import collections
import math
import multiprocessing
import random
import struct
import sys

from kick_check import KEEPER, SEEN as ASKED, SITUATION, WAY_ROUND, Bench, call_port
from kick_fit_check import FIT, IN_THE_WAY, RESULT, SECOND_TRY, SEEN, around, differences, fresh, more_of_player
from dribble_check import load_port
from move_check import GENERATOR, INFO, get
from port_check import by_goal, pitch_block, write_calls

CHOICE, OTHERS_KICK, NEVER_MISSES = 0x1408364D0, 0x140824CE0, 0x140A641D0
WITHOUT_LOOK = 4522
FEINTED = (8, 9, 10, 11, 53, 54, 55, 56, 57, 58, 73, 75, 78, 1, 151)


def more_of_match(b: Bench) -> None:
    """What only the whole search reads: the lines of the teams, how the others run, the distance to the goal, a kick that he has feinted."""
    more_of_player(b)
    c, r, a, put, i = b.c, b.make.r, b.action, b.make.put, b.i
    w24 = c.m.pointer(c.m.pointer(a + INFO + 0x3008) + 24)
    if not b.make.kicking and r.random() < 0.15: put(a + 2761, 'B', 18)
    put(a + 2812, 'h', r.choice(FEINTED))
    if r.random() < 0.1: c.made['number'] = WITHOUT_LOOK
    c.made['way round'], c.made['own'] = r.randrange(4), r.random() < 0.3
    put(c.path + 10532, 'B', r.random() < 0.3)
    for t in (0, 1):
        side = get(c.m.read(c.m.pointer(c.registry + 40 * 0xA1 + 40 * t) + 596, 1), 0, 'b')
        middle, ahead, behind = r.uniform(-25, 25), r.uniform(5, 20), r.uniform(5, 20)
        put(w24 + 56 + 20 * t, '3f', middle + side * ahead, middle, middle - side * behind)
        goal = by_goal(c.m, w24, side)
        if (t == 1) == (i > 10):
            at = goal + 8 * (c.b(goal + 178 + i) + (11 if i > 10 else 0)) + 4
            put(at, 'f', (b.make.place[0] - 52.5 * side) ** 2 + b.make.place[2] ** 2)
    for p in range(22):
        act, gait = c.action(p), r.randrange(1, 6)
        put(act + 64, 'B', gait), put(c.player_data(p) + 1456, 'i', gait)
        put(act + 84, 'f', get(c.moves[p], 32, 'f'))
        if c.b(act + 1) not in (8, 9, 10):
            if r.random() < 0.2: put(act + 1, 'B', 7), put(act + 26, 'HH', r.randrange(20), r.randrange(20))
            put(act + 60, 'B', r.choice((0, 1, 13, 13)))
    put(a + 2824, 'i', c.i(c.player_data(i) + 1456))


forked = None


def call_forked(numbers) -> tuple: return forked(numbers)


def main() -> None:
    library, exe, image, crt, player, cases = sys.argv[1:7]
    seed = next((int(x) for x in sys.argv[7:] if x.isdigit()), 1)
    option = lambda name, otherwise: next((x.split('=', 1)[1] for x in sys.argv if x.startswith(name + '=')), otherwise)
    only, store, workers = [int(n) for n in option('only', '').split(',') if n], option('store', ''), int(option('workers', '1'))

    def part(numbers: range | list) -> tuple:
        port, b = load_port(library), Bench(exe, image, crt, int(player), seed)
        m, c, i, a = b.m, b.c, b.i, b.action
        state = m.pointer(a + INFO + 0x3008)
        m.replace(WAY_ROUND, lambda e: e.reg('rax', c.made['way round']))
        m.replace(NEVER_MISSES, lambda e: e.reg('rax', c.made['own']))
        for address in (IN_THE_WAY, SECOND_TRY, OTHERS_KICK): m.replace(address, lambda e: e.reg('rax', 0))
        tried = []
        if only: m.on(FIT, lambda e: tried.append((m.reg('rcx') & 0xffff, m.reg('rdx') & 0xff, m.read(m.reg('rsp') + 0x28, 1)[0], m.read(m.reg('rsp') + 0x30, 1)[0])))
        m.mu.ctl_flush_tb()
        b.begin()
        result = b.asked + 1024
        good, wrong, left, examples, stored, types = 0, collections.Counter(), collections.Counter(), [], [], collections.Counter()
        for n in numbers:
            b.make.r = random.Random('%d %d' % (seed, n))
            k, _, facts, run = b.situation(lambda: more_of_match(b))
            if not run.ok:
                left[run.stop[:80]] += 1
                continue
            theirs, given = m.read(b.seen, SITUATION), m.read(a, 15360)
            try:
                blocks, kick, more = around(b, k, given, facts, theirs)
                doing = [m.read(c.action(p), 64) for p in range(22)]
                side = 1 if get(theirs, 69, 'b') == 1 else -1
                goal = by_goal(m, m.pointer(state + 24), side)
                more += struct.pack('<22i22i', *(get(d, 26, 'H') < get(d, 28, 'H') for d in doing), *(d[60] for d in doing))
                more += struct.pack('<f4i', c.f(goal + 8 * (c.b(goal + 178 + i) + (11 if i > 10 else 0)) + 4), c.made['takes'], c.call(KEEPER, state, 1 if i < 11 else 0)[0] & 0xffff,
                                    get(given, 2812, 'h'), c.made['own'])
                pitch = pitch_block(m, m.pointer(state + 24)).data
            except RuntimeError as e:
                left[str(e)[:80]] += 1
                continue
            m.write(a, given), m.write(b.seen, theirs), m.write(result, bytes(RESULT))
            tried.clear()
            run = m.call(CHOICE, result, a, b.seen, max_insns=100_000_000)
            if not run.ok:
                left[run.stop[:80]] += 1
                continue
            after, asked, random_after = bytearray(m.read(result, RESULT)), m.read(b.seen, SITUATION), m.read(a + GENERATOR, 4)
            for at, none in ((4, 12), (8, 18), (12, 2)):                   # the original's numbers for "none"; the port has zero there
                if get(after, at, 'i') == none: struct.pack_into('<i', after, at, 0)
            mine = blocks[:4] + [given[GENERATOR:GENERATOR + 4]] + blocks[5:] + kick + [fresh(), more, pitch]
            if only:
                print('situation', n, {name: get(theirs, at, form) for at, form, name in ASKED if name in ('action', 'wish', 'foot', 'right-footed', 'turn', 'length', 'distance', 'shot km/h', 'style', 'runs up', 'may begin', 'squeezed', 'ball moves', 'ball way side', 'opponent to ball', 'weak foot', 'flicks')})
                print('  original tried', *('%d:%d%s%s' % (t, f, 'c' * x, 'o' * y) for t, f, x, y in tried), flush=True)
            error, done = call_port(port, b'kick_choice', mine)
            if error:
                left[error] += 1
                continue
            differs = differences(bytes(after[:264]) + bytes(4), done[21][:264] + bytes(4))
            for at, form, name in ASKED:
                x, y = get(asked, at, form), get(done[5], at, form)
                if x != y and not (form == 'f' and math.isfinite(x) and abs(x - y) < 1e-4): differs['asked ' + name] = x, y
            if random_after != done[4]: differs['random numbers'] = random_after.hex(), done[4].hex()
            types[get(after, 0, 'i')] += 1
            if differs:
                for name in differs: wrong[name] += 1
                wrong['cases'] += 1
                examples.append((n, dict(action=k.action, wish=get(theirs, 4, 'i'), does=given[2761], up=theirs[93], moves=theirs[148]), differs))
            else:
                good += 1
                if store: stored.append(list(zip(mine, done)))
        return good, wrong, left, examples, stored, types

    wanted = only or range(int(cases))
    if workers == 1: parts = [part(wanted)]
    else:
        global forked                               # each worker opens the image itself: copies of a running emulator would share its memory
        forked = part
        with multiprocessing.get_context('fork').Pool(workers) as pool: parts = pool.map(call_forked, [wanted[n::workers] for n in range(workers)], 1)
    good = sum(x[0] for x in parts)
    wrong, left, types = (sum((x[n] for x in parts), collections.Counter()) for n in (1, 2, 5))
    examples, stored = ([e for x in parts for e in x[n]] for n in (3, 4))
    print('%d situations: %d equal, %d different, %d not compared' % (len(wanted), good, wrong.pop('cases', 0), sum(left.values())), dict(wrong.most_common(12)))
    print('   found', len(types), 'types', dict(types.most_common(12)))
    for why, count in left.most_common(5): print('   not compared', count, why)
    for n, what, differs in sorted(examples, key=lambda e: e[0])[:14]: print('   case', n, *what.values(), {x: y for x, y in list(differs.items())[:(99 if only else 4)]})
    if store and stored: write_calls(store, {'kick_choice': stored})


if __name__ == '__main__':
    if len(sys.argv) < 7: sys.exit(__doc__)
    main()
