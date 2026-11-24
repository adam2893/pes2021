#!/usr/bin/env python3
"""Chain level (K7): does the port, run on the setup's own inputs, give the contracts and loans the game stored? Checked against the
independent captures of probe 61 (no emulation of the remap itself).

The remap's input state is not captured (it runs inside Competition_MLSetup_BuildRankings, between the MLSetup_Run-entry dump and the
BuildSeason-entry dump). The MLSetup_Run-entry dump is not that input either: it holds 18,452 file records (17,289 at BuildSeason), every
team0 (+0x12C) is 0xFFFFFFFF, no loan flag (+0x148 bit 16) is set, and +0x160 holds a club handle without slot (61470: 023b4000; at
BuildSeason its team0 is 023b418d). Only the contract (+0x138, same date encoding in both) is restored from it, by player id (+0x30).
Everything else, loans included, is as at BuildSeason entry (after normalisation). So this checks contracts only:
  - kept years (contract valid and after the season start): exact expected, except where team0 or loans changed after the remap;
  - drawn years: the generator at the remap is not captured; reported separately, not counted as matches or mismatches.
The dependency answers come from the game's functions under emulation on that state (as in spec_contract_remap.py).

usage: spec_contract_chain.py <exe> <oracle_prod>
"""
from __future__ import annotations

import os
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from spec_contract_remap import DRAWN, P_COUNT, P_SIZE, SEASON_START, Oracle, run_port, u32  # noqa: E402

ML = 'private-reference/probe61/edit61_ml.bin'
BS = 'private-reference/probe61/edit61_bs.bin'


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    t0 = time.time()
    ml, bs = open(ML, 'rb').read(), open(BS, 'rb').read()
    by_id = {u32(ml, i * P_SIZE + 0x30): i for i in range(u32(ml, P_COUNT)) if u32(ml, i * P_SIZE + 0x30)}
    n = u32(bs, P_COUNT)
    pre = bytearray(bs)
    restored = 0
    for i in range(n):
        p = i * P_SIZE
        j = by_id.get(u32(bs, p + 0x30))
        if j is None: continue
        q = j * P_SIZE
        pre[p + 0x138:p + 0x13C] = ml[q + 0x138:q + 0x13C]
        restored += 1
    pre = bytes(pre)
    o = Oracle(exe, footprint=False)
    env = o.env(pre, DRAWN, n)
    after_remap, _ = run_port(driver, ['remap'], pre, env)
    out, _ = run_port(driver, ['normalize', '1'], after_remap, env)
    season = u32(bs, SEASON_START)
    def before_or_equal(a, b):  # date words: year, month, day
        return (a & 0xFFFF, a >> 16 & 0xFF, a >> 24) <= (b & 0xFFFF, b >> 16 & 0xFF, b >> 24)
    stats: dict[str, dict[str, list[int]]] = {}
    kept_mismatch = []
    def count(field, kind, ok):
        k = stats.setdefault(field, {})
        k.setdefault(kind, [0, 0])[0 if ok else 1] += 1
    for i in range(n):
        p = i * P_SIZE
        if u32(bs, p + 0x2C + 4) == 0: continue
        c0 = u32(pre, p + 0x138)
        kind = ('drawn' if c0 == 0xFFFF or before_or_equal(c0, season) else 'kept') + \
               ('/loan' if u32(bs, p + 0x148) & 0x10000 else '')
        ok = u32(out, p + 0x138) == u32(bs, p + 0x138)
        count('contract +0x138', kind, ok)
        if kind.startswith('kept') and not ok: kept_mismatch.append(i)
        count('+0x168', 'all', u32(out, p + 0x168) == u32(bs, p + 0x168))
    print('pre-remap contracts: %d of %d players restored from the MLSetup_Run-entry dump (%.0fs)' % (restored, n, time.time() - t0))
    for f, kinds in stats.items():
        print('  %-30s %s' % (f, '  '.join('%s %d/%d' % (k, v[0], v[0] + v[1]) for k, v in sorted(kinds.items()))))
    # A file record with +0x160 set names the parent club of a file loan; its loan state at the remap is not reconstructable here.
    file_loan = [i for i in kept_mismatch if u32(ml, by_id[u32(bs, i * P_SIZE + 0x30)] * P_SIZE + 0x160) != 0xFFFFFFFF]
    print('  kept mismatches: %d, of which file-loan players (+0x160 set in the MLSetup_Run-entry dump): %d' % (
        len(kept_mismatch), len(file_loan)))
    for i in [k for k in kept_mismatch if k not in file_loan][:12]:
        p = i * P_SIZE
        print('  kept mismatch id %d team0 %08x pre %08x port %08x game %08x' % (
            u32(bs, p + 0x30), u32(bs, p + 0x12C), u32(pre, p + 0x138), u32(out, p + 0x138), u32(bs, p + 0x138)))
    for pid in (61470, 117642):
        i = next(k for k in range(n) if u32(bs, k * P_SIZE + 0x30) == pid)
        p = i * P_SIZE
        print('  player %d: port contract %08x loan %08x flag %d | game %08x %08x %d' % (
            pid, u32(out, p + 0x138), u32(out, p + 0x16C), u32(out, p + 0x148) >> 16 & 1,
            u32(bs, p + 0x138), u32(bs, p + 0x16C), u32(bs, p + 0x148) >> 16 & 1))


if __name__ == '__main__':
    main()
