#!/usr/bin/env python3
"""Spec: Date_DaysBetween (0x140AC53D0) under emulation vs the production port ml::days_between (ml/date.h), on date-word pairs.

Classes of inputs: valid dates (month 1-12, day 1 to the month's length, February 28), the exact Date_Invalid word 0x0000FFFF, other
words with year 0xFFFF (for example 0xFFFFFFFF, the cleared loan end some dumps hold), day 0, day past the month's end, month 0 and
month 13. Results are tallied per class; mismatches are listed (first 5 per class).
Needs only the exe and the static global Date_Invalid (state.define_static_globals); no capture.

usage: spec_date_days.py <exe> <oracle_prod> [--pairs N] [--seed S]
"""
from __future__ import annotations

import os
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import define_static_globals  # noqa: E402

DAYS_BETWEEN = 0x140AC53D0
LEN = {2: 28, 4: 30, 6: 30, 9: 30, 11: 30}


def word(y: int, m: int, d: int) -> int: return (y & 0xFFFF) | (m & 0xFF) << 16 | (d & 0xFF) << 24


def valid(r: random.Random) -> int:
    m = r.randrange(1, 13)
    return word(r.randrange(2018, 2025), m, r.randrange(1, LEN.get(m, 31) + 1))


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    r = random.Random(opt('--seed', 1))
    n = opt('--pairs', 300)
    pairs: list[tuple[str, int, int]] = []
    for _ in range(n): pairs.append(('valid', valid(r), valid(r)))
    for _ in range(50): pairs.append(('valid, same year', *(lambda y: (word(y, r.randrange(1, 13), 1), word(y, r.randrange(1, 13), 28)))(2021)))
    for v in (valid(r) for _ in range(30)): pairs += [('Date_Invalid', 0x0000FFFF, v), ('Date_Invalid', v, 0x0000FFFF)]
    # Year 0xFFFF words other than Date_Invalid, paired within year 0xFFFF: the game counts the days one by one, so a pair with a
    # 20xx date would take about 24 million steps (that case is decided by the same branch: the word is not Date_Invalid).
    for odd in (0xFFFFFFFF, word(0xFFFF, 8, 31), word(0xFFFF, 1, 1), word(0xFFFF, 1, 0)):
        pairs += [('year 0xFFFF, not Date_Invalid', odd, word(0xFFFF, 3, 15)), ('year 0xFFFF vs Date_Invalid', odd, 0x0000FFFF)]
    for v in (valid(r) for _ in range(20)):
        pairs.append(('day 0', word(2020, r.randrange(1, 13), 0), v))
        m = r.choice([2, 4, 6, 9, 11])
        pairs.append(('day past month end', word(2020, m, LEN[m] + 1), v))
        pairs.append(('month 0', word(2020, 0, r.randrange(1, 29)), v))
        pairs.append(('month 13', word(2020, 13, r.randrange(1, 29)), v))

    e = Emu(exe, footprint=False)
    define_static_globals(e)
    a, b = e.alloc(8), e.alloc(8)
    game = []
    for _, x, y in pairs:
        e.write(a, struct.pack('<I', x))
        e.write(b, struct.pack('<I', y))
        res = e.call(DAYS_BETWEEN, a, b, max_insns=2_000_000)  # a valid 7-year span (about 2,600 day steps) needs far fewer
        print('.', end='', file=sys.stderr, flush=True)
        game.append(res.rax & 0xFFFFFFFF if res.ok else 'stopped: %s' % res.stop)
    with tempfile.TemporaryDirectory(dir='private-reference/oracle/scratch') as tmp:
        p = tmp + '/pairs.txt'
        open(p, 'w').write(''.join('%x %x\n' % (x, y) for _, x, y in pairs))
        prod = [int(s) & 0xFFFFFFFF for s in subprocess.run([driver, 'days', p], capture_output=True, text=True, check=True).stdout.split()]
    # A run stopped by the instruction limit is not a mismatch: the game gave no result to compare.
    tally: dict[str, list] = {}
    for (cls, x, y), g, q in zip(pairs, game, prod):
        t = tally.setdefault(cls, [0, 0, 0, []])
        if isinstance(g, str): t[2] += 1
        elif g == q: t[0] += 1
        else:
            t[1] += 1
            if len(t[3]) < 5: t[3].append('%08x %08x: game %s, production %d' % (x, y, g, q))
    for cls, (ok, bad, stopped, ex) in tally.items():
        print('%-32s %5d equal, %4d differ, %4d stopped (instruction limit) %s' % (cls, ok, bad, stopped, ex))


if __name__ == '__main__':
    main()
