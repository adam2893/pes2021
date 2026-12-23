#!/usr/bin/env python3
"""Spec: the club ranking's std::sort (Sort_RankingEntries 0x140B103F0, comparator 0x1413222E0) under emulation against
competition::msvc_sort: the order of entries, equal ones included. The recursion budget is an argument, so small budgets reach the heap sort that
a table of 555 clubs reaches only on unlucky input.

usage: spec_msvc_sort.py <exe> <oracle_prod> [--cases N]
"""
from __future__ import annotations

import collections
import os
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402

SORT, HIGHER = 0x140B103F0, 0x1413222E0


def main() -> None:
    a = sys.argv[1:]
    cases = int(a[a.index('--cases') + 1]) if '--cases' in a else 400
    if '--cases' in a: del a[a.index('--cases'):a.index('--cases') + 2]
    exe, driver = a
    e = Emu(exe, footprint=False)
    rows, less = e.synthetic('entries', 16 * 600), e.synthetic('comparator', 8)
    e.define(less, struct.pack('<Q', HIGHER), 'comparator', 'the function pointer Competition_Ranking_AssignClubRanks passes')
    rnd, lines, want = random.Random(6), [], []
    for i in range(cases):
        n, budget = rnd.choice((2, 33, 40, 64, 100, 555)), rnd.choice((0, 0, 1, 2, 4, 555))
        values = [rnd.randint(-5, rnd.choice((5, 60, 3000))) for _ in range(n)]
        if i % 3 == 0: values.sort(reverse=bool(i % 2))
        e.define(rows, b''.join(struct.pack('<IIhhI', k, 0, 0, v, 0) for k, v in enumerate(values)), 'entries', 'random values, index as the handle')
        r = e.call(SORT, rows, rows + 16 * n, budget, less)
        if not r.ok: raise RuntimeError(r.stop)
        want.append([struct.unpack_from('<I', e.read(rows, 16 * n), 16 * k)[0] for k in range(n)])
        lines.append('%d %s' % (budget, ' '.join(map(str, values))))
    with tempfile.NamedTemporaryFile('w', suffix='.txt') as f:
        f.write('\n'.join(lines) + '\n'); f.flush()
        p = subprocess.run([driver, 'sort', f.name], capture_output=True, text=True, check=True)
    got = [[int(x) for x in line.split()] for line in p.stdout.splitlines()]
    seen, bad = collections.Counter(), collections.Counter()
    for line, x, y in zip(lines, got, want):
        budget, n = int(line.split()[0]), len(y)
        kind = 'insertion sort' if n <= 32 else 'heap sort from the start' if budget == 0 else 'budget %d' % budget
        seen[kind] += 1
        bad[kind] += x != y
    print('cases', dict(seen), 'mismatches', dict(+bad))
    sys.exit(bool(+bad) or len(got) != cases)


if __name__ == '__main__':
    main()
