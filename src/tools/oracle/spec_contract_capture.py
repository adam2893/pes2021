#!/usr/bin/env python3
"""Spec (K7, chain level, independent captures): probe 64 dumped the game at MLSetup_RemapContracts entry (A), its loop 1 exit (B) and
its return (C), and at MLSetup_NormalizeLoanEnds entry (D) and return (E), in one session on one thread. Checks:
  1. the port's remap loop 1 on A vs B, generator included (dependency answers from the game's functions under emulation on A);
  2. the emulated game on A vs B: the oracle itself, dependency functions included, against the real game;
  3. what loop 2 wrote (B vs C), and the emulated full remap on A vs C;
  4. C vs D, then the port's and the emulated normalisation on D (drop flag from D's rcx) vs E;
  5. assumptions: the .data bytes the oracle reads from the file image vs the runtime .data at A (footprint run on a short table), and
     the floating-point control state logged at A and B.

usage: spec_contract_capture.py <exe> <oracle_prod> [--skip-footprint]
"""
from __future__ import annotations

import os
import re
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from spec_contract_remap import P_COUNT, P_SIZE, REMAP, Oracle, diff, run_port, u32  # noqa: E402
from state import EDITDATA_SIZE, P64, PROBE64_A, PROBE64_DATA, PROBE64_RNG  # noqa: E402


def ranges(a: bytes, b: bytes, limit: int = 12) -> list[str]:
    """Differing byte ranges as 'start-end' EditData offsets (merged when under 64 bytes apart)."""
    out, start, last = [], None, None
    for o in range(len(a)):
        if a[o] != b[o]:
            if start is None: start = o
            elif o - last > 64:
                out.append((start, last))
                start = o
            last = o
    if start is not None: out.append((start, last))
    return ['%#x-%#x (%d)' % (s, e, e - s + 1) for s, e in out[:limit]] + (['... %d ranges' % len(out)] if len(out) > limit else [])


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    t0 = time.time()
    ed = {k: open(P64 + 'edit64_%s.bin' % k.lower(), 'rb').read() for k in 'ABCDE'}
    log = open(P64 + 'run64.log', errors='replace').read()
    drop = int(re.search(r'^D tid=\w+ ret=\w+ rcx=(\w+)', log, re.M).group(1), 16) & 0xFF
    n = u32(ed['A'], P_COUNT)
    print('probe 64: %d players; logged FP state %s; NormalizeLoanEnds drop flag %d' % (
        n, re.findall(r'^[AB]_FP .*$', log, re.M), drop))

    o = Oracle(exe, footprint=False, cap=PROBE64_A)
    env = o.env(ed['A'], PROBE64_RNG['A'], n)
    open('private-reference/oracle/k7_env64.txt', 'w').write(env)
    # 1. port, loop 1
    pe, prng = run_port(driver, ['remap'], ed['A'], env)
    print('1. port loop 1 on A vs B: %s; generator %s' % (
        'identical' if pe == ed['B'] else diff(pe, ed['B'], n), 'equal' if prng == PROBE64_RNG['B'] else (prng, PROBE64_RNG['B'])))
    # 2. emulated game, loop 1
    (oe, orng), _ = o.remap_loop1(ed['A'], PROBE64_RNG['A'])
    print('2. emulated loop 1 on A vs B: %s; generator %s' % (
        'identical' if oe == ed['B'] else diff(oe, ed['B'], n), 'equal' if orng == PROBE64_RNG['B'] else (orng, PROBE64_RNG['B'])))
    # 3. loop 2
    print('3. B vs C (loop 2 writes): %s' % (ranges(ed['B'], ed['C']) or 'none'))
    o.halt_at_loop1 = False
    o.set_state(ed['A'], PROBE64_RNG['A'])
    r = o.e.call(REMAP)
    full = o.e.read(o.base, EDITDATA_SIZE)
    print('   emulated full remap on A: %s; vs C: %s' % (r.stop, ranges(full, ed['C']) or 'identical'))
    o.halt_at_loop1 = True
    # 4. normalisation
    print('4. C vs D: %s' % (ranges(ed['C'], ed['D']) or 'identical'))
    pn, _ = run_port(driver, ['normalize', str(drop)], ed['D'], env)
    print('   port normalisation (drop %d) on D vs E: %s' % (drop, 'identical' if pn == ed['E'] else diff(pn, ed['E'], n)))
    on = o.normalize(ed['D'], drop)
    print('   emulated normalisation on D vs E: %s' % ('identical' if on == ed['E'] else diff(on, ed['E'], n)))
    print('   D vs E: %s' % diff(ed['D'], ed['E'], n))
    print('   (%.0fs)' % (time.time() - t0), flush=True)
    # 5. file-image .data assumptions
    if '--skip-footprint' not in sys.argv:
        short = bytearray(ed['A'])
        struct.pack_into('<I', short, P_COUNT, 400)
        of = Oracle(exe, footprint=True, cap=PROBE64_A)
        (_, _), res = of.remap_loop1(bytes(short), PROBE64_RNG['A'])
        reads = set(res.footprint.file_data_reads)
        path, va = PROBE64_DATA
        rt = open(path, 'rb').read()
        differ = sorted(a for a in reads if of.e.X[of_file_offset(of, a)] != rt[a - va])
        print('5. .data bytes read from the file image (remap loop 1, 400 players): %d; differing from the runtime .data at A: %d %s' % (
            len(reads), len(differ), [hex(a) for a in differ[:8]]))
        print('   addresses: %s' % sorted({hex(a & ~7) for a in reads}))


def of_file_offset(o: Oracle, va: int) -> int:
    """File offset of an image address (section table of the exe)."""
    rva = va - 0x140000000
    for s in o.e.secs:
        vsize, vaddr, rawsize, rawptr = s[1], s[2], s[3], s[4]
        if vaddr <= rva < vaddr + max(vsize, rawsize):
            if rva - vaddr >= rawsize: raise ValueError('%#x is past the raw data of its section' % va)
            return rawptr + rva - vaddr
    raise ValueError('%#x is not in the image' % va)


if __name__ == '__main__':
    main()
