#!/usr/bin/env python3
"""Spec: ScoutComponent_Step (0x140F1E410) under emulation on probe 66's three captured steps.

Probe 66 (2026-11-29) dumped, at each step's entry: the scout component (0xA50 bytes at its game address), its three scout records
(3 x 0x1E4 at component +0xA48), EditData, and the generator's four words (B66_RNG); at the return, the records and the generator again.
Here the component and records are mapped at their logged addresses, EditData at an arbitrary base (the code reaches it only through
owner +0x48), the generator object (pointer global 0x1437066A8, read by Random_Xorshift128_Next 0x141587690) is set to the entry
words, and the step is called with the logged (idx, mode). Next and Below run natively. Compared: the generator words and the
Next count at the return against the log, and the three records against recs66_N_ret.bin.

usage: spec_scout_step.py <exe> <probe66 out dir> [step ...]
"""
from __future__ import annotations

import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

STEP, NEXT = 0x140F1E410, 0x141587690
RNG_GLOBAL = 0x1437066A8
RATING_DESC = 0x14152CB10  # comparator of Team_GetRatingValue's qsort: mov eax,[rdx]; sub eax,[rcx]; ret (descending int)


def qsort_desc_u32(e: Emu):
    """qsort with RATING_DESC on 4-byte ints: a descending sort; equal ints cannot be told apart, so the result does not depend on
    qsort's algorithm. Any other comparator or size is refused (the run stops)."""
    base, n, size, cmp = e.reg('rcx'), e.reg('rdx'), e.reg('r8'), e.reg('r9')
    if cmp != RATING_DESC or size != 4: return False
    v = sorted(struct.unpack('<%di' % n, e.read(base, 4 * n)), reverse=True)
    e.write(base, struct.pack('<%di' % n, *v))
    return None
EDIT_BASE = 0x7FF4DA380010  # arbitrary: the step reaches EditData only through owner +0x48


def parse_log(path: str) -> dict[int, dict]:
    steps, cur, last = {}, None, None
    for line in open(path, errors='replace').read().replace('\r', '').split('\n'):
        m = re.match(r'B66 Step_entry n=(\d+) idx=(\d+) mode=(\d+) date=(\w+) comp=(\w+) recs=(\w+)', line)
        if m:
            cur = {'n': int(m[1]), 'idx': int(m[2]), 'mode': int(m[3]), 'comp': int(m[5], 16), 'recs': int(m[6], 16), 'draws': []}
            steps[cur['n']] = cur; last = 'entry'; continue
        m = re.match(r'B66 Step_return n=(\d+) draws=(\d+)', line)
        if m and cur: cur['ndraws'] = int(m[2]); last = 'ret'; continue
        m = re.match(r'B66_RNG (\w+) (\w+) (\w+) (\w+)', line)
        if m and cur:
            cur['rng_in' if last == 'entry' else 'rng_out'] = tuple(int(x, 16) for x in m.groups()); last = None; continue
        m = re.match(r'([DN]) .*?([0-9a-f]{16})', line)
        if m and cur and 'ndraws' not in cur: cur['draws'].append((m[1], int(m[2], 16)))
    return steps


def run(exe: str, d: str, s: dict) -> bool:
    n = s['n']
    edit = open(os.path.join(d, 'edit66_%d.bin' % n), 'rb').read()
    comp = open(os.path.join(d, 'comp66_%d.bin' % n), 'rb').read()
    recs = open(os.path.join(d, 'recs66_%d.bin' % n), 'rb').read()
    want = open(os.path.join(d, 'recs66_%d_ret.bin' % n), 'rb').read()
    e = Emu(exe, footprint=False)
    e.replace_allocator()
    e.import_handlers['qsort'] = qsort_desc_u32
    map_editdata(e, Capture('probe66 step %d' % n, '', EDIT_BASE, 'arbitrary base (run66.log has no EditData address)'), edit)
    define_mode_manager(e)
    define_static_globals(e)
    e.load('scout component', s['comp'], comp)
    e.load('scout records', s['recs'], recs)
    g = e.synthetic('generator', 16)
    e.define(g, struct.pack('<4I', *s['rng_in']), 'generator words', 'run66.log B66_RNG at step %d entry' % n)
    e.define(RNG_GLOBAL, struct.pack('<Q', g), 'generator pointer', 'Random_Xorshift128_Next reads [0x1437066A8] (disassembly)')
    cnt = [0]
    e.on(NEXT, lambda em: cnt.__setitem__(0, cnt[0] + 1))
    if os.environ.get('SCOUT_DIAG'):  # diagnostic only (never a comparison): stub the Agent-component reads to find the next blocker
        e.replace(0x140EE1920, lambda em: em.write(em.reg('rcx'), bytes(0x1B0)))
        e.replace(0x140EE1C40, lambda em: em.reg('rax', int(os.environ['SCOUT_DIAG'])))
        e.on(0x140B51C90, lambda em: print('Lineup_CriterionC1 reached'))
    if os.environ.get('SCOUT_TRACE'):  # who reaches the Agent component accessor (runtime state, not captured)
        e.on(0x140B50120, lambda em: print('agent accessor from %#x' % struct.unpack('<Q', em.read(em.reg('rsp'), 8))[0]))
    a = e.alloc(16); e.write(a, struct.pack('<I', s['idx']))
    b = e.alloc(16); e.write(b, struct.pack('<B', s['mode']))
    r = e.call(STEP, s['comp'], a, b, max_insns=400_000_000)
    if not r.ok:
        print('step %d: stopped: %s' % (n, r.stop)); return False
    out = struct.unpack('<4I', e.read(g, 16))
    got = e.read(s['recs'], len(want))
    ok_rng, ok_rec = out == s['rng_out'], got == want
    diff = [i for i in range(len(want)) if got[i] != want[i]]
    print('step %d idx %d mode %d: generator %s (%s vs %s), Next %d (log %d), records %s%s' % (
        n, s['idx'], s['mode'], 'equal' if ok_rng else 'DIFFERS', ' '.join('%08x' % x for x in out), ' '.join('%08x' % x for x in s['rng_out']),
        cnt[0], s['ndraws'], 'equal' if ok_rec else 'DIFFER at %d bytes (first %#x)' % (len(diff), diff[0]), ''))
    return ok_rng and ok_rec


def main() -> None:
    exe, d = sys.argv[1], sys.argv[2]
    steps = parse_log(os.path.join(d, 'run66.log'))
    want = [int(x) for x in sys.argv[3:]] or sorted(steps)
    ok = all([run(exe, d, steps[k]) for k in want])
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
