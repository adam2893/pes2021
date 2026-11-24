#!/usr/bin/env python3
"""Spec: Team_AutoSelectLineup (0x1414FF0E0) as MLSetup_RebuildLineupsByKind (0x1413338C0) calls it, on the probe 56 snapshot.

The call (read 2026-11-21, emu_autoselect.py): a 0x9D0-byte context zeroed by the caller, Lineup_Context_Init (0x141504050) run under
emulation, then context +4 = mode 3 and byte +8 = 7; rcx = team record, rdx = its formation record, r8 = context, r9 = 0xFFFF.
The run starts from the load-order slot map (0..n-1, then 0xFF), the state the setup pass starts from (probe 54: 669 of 669).

Outputs per club of the rebuild kinds (oracle_prod kinds): the 40 slot bytes, compared with the snapshot. With --old, each club is also
run through the original bespoke tool (src/tools/oracles/emu_autoselect.py --snapshot --reset) and the two outputs must be identical.

usage: spec_autoselect.py <exe> <oracle_prod> [--old] [--limit N]
"""
from __future__ import annotations

import os
import re
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu, footprint_text, load_snapshot  # noqa: E402

SNAPSHOT = 'private-reference/probe56'
AUTOSELECT, CONTEXT_INIT, BENCH_ENTRY_LESS = 0x1414FF0E0, 0x141504050, 0x141505C30
TEAMS, TEAM_SIZE, TEAM_COUNT, FORMS, FORM_SIZE = 0xADF4BC, 0x690, 0xD0BCEC, 0xC4CA0C, 600


def qsort_bench_entries(e: Emu):
    """qsort with Lineup_BenchEntryLess (0x141505C30), read from its disassembly: entries {player, registered position, value} of 12
    bytes; player 0xFF last, then registered position ascending, then player ascending. A total order on distinct players, so the result
    does not depend on qsort's algorithm. Any other comparator or entry size is refused (the run stops)."""
    base, n, size, cmp = e.reg('rcx'), e.reg('rdx'), e.reg('r8'), e.reg('r9')
    if cmp != BENCH_ENTRY_LESS or size != 12: return False
    es = [e.read(base + 12 * i, 12) for i in range(n)]
    key = lambda b: (1, 0, 0) if struct.unpack_from('<I', b, 0)[0] == 0xFF else (0, struct.unpack_from('<I', b, 4)[0], struct.unpack_from('<I', b, 0)[0])
    e.write(base, b''.join(sorted(es, key=key)))
    return None


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    limit = int(sys.argv[sys.argv.index('--limit') + 1]) if '--limit' in sys.argv else 10**9
    kinds = {int(x) for x in subprocess.run([driver, 'kinds', exe], check=True, capture_output=True, text=True).stdout.split()}
    t0 = time.time()
    e = Emu(exe)
    ranges = load_snapshot(e, SNAPSHOT)
    e.replace_allocator()
    e.import_handlers['qsort'] = qsort_bench_entries
    ebase = ranges['editdata'][0]
    edit = e.read(ebase, 0x1877068)
    u32 = lambda o: struct.unpack_from('<I', edit, o)[0]
    teams = []
    for i in range(u32(TEAM_COUNT)):
        t = TEAMS + i * TEAM_SIZE
        if edit[t + 0x41C] & 0x7F in kinds: teams.append((u32(t) >> 14, t))
    teams = teams[:limit]
    setup = time.time() - t0
    res = {}
    first = None
    for tid, t in teams:
        e.write(ebase, edit)  # every club starts from the same snapshot
        f = FORMS + (u32(t + 0x28C) & 0xFFFF) * FORM_SIZE
        n = u32(t + 0x424) >> 16 & 0x7F
        e.write(ebase + f + 0x220, bytes(k if k < n else 0xFF for k in range(40)))
        ctx = e.alloc(0x9D0)
        r = e.call(CONTEXT_INIT, ctx)
        if r.ok:
            e.write(ctx + 4, struct.pack('<I', 3))
            e.write(ctx + 8, bytes([7]))
            r = e.call(AUTOSELECT, ebase + t, ebase + f, ctx, 0xFFFF)
        if first is None: first = footprint_text(r)
        got = e.read(ebase + f + 0x220, 40)
        res[tid] = (r.ok, r.stop, got, got == edit[f + 0x220:f + 0x248])
    run = time.time() - t0 - setup
    ok = sum(1 for v in res.values() if v[0])
    eq = sum(1 for v in res.values() if v[0] and v[3])
    print('clubs %d (kinds %s); returned %d; all 40 slots equal to the snapshot %d; setup %.0fs, run %.0fs' %
          (len(res), sorted(kinds), ok, eq, setup, run))
    for tid, v in res.items():
        if not v[0]: print('  stopped', tid, v[1])
    print(first)
    if '--old' in sys.argv:
        same, diff, t1 = 0, [], time.time()
        for tid, v in res.items():
            out = subprocess.run([sys.executable, '-I', 'src/tools/oracles/emu_autoselect.py', exe, str(tid), '--snapshot', SNAPSHOT,
                                  '--reset'], capture_output=True, text=True).stdout
            m = re.search(r'emulated slots \[([^\]]*)\]', out)
            old = bytes(int(x) for x in m.group(1).split(',')) if m else None
            if old == v[2]: same += 1
            else: diff.append(tid)
        print('old tool: identical slot output for %d of %d clubs (%.0fs); differing %s' % (same, len(res), time.time() - t1, diff[:10]))


if __name__ == '__main__':
    main()
