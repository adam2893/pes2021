#!/usr/bin/env python3
"""Spec: ScoutComponent_Step (0x140F1E410) under emulation on probe 66's three captured steps.

Probe 66 (2026-11-29) dumped, at each step's entry: the scout component (0xA50 bytes at its game address), its three scout records
(3 x 0x1E4 at component +0xA48), EditData, and the generator's four words (B66_RNG); at the return, the records and the generator again.
Here the component and records are mapped at their logged addresses, EditData at an arbitrary base (the code reaches it only through
owner +0x48), the generator object (pointer global 0x1437066A8, read by Random_Xorshift128_Next 0x141587690) is set to the entry
words, and the step is called with the logged (idx, mode). Next and Below run natively. Compared: the generator words and the
Next count at the return against the log, and the three records against recs66_N_ret.bin.

Probe 66c adds, per step, the Agent club plan the step copies (FUN_140EE1920 -> FUN_140EE1040 from one source object): the 0x1B0
header (plan66c_N.bin at the logged src) and its vectors A and B (vecA66c_N.bin, vecB66c_N.bin at their logged addresses; B holds
pointers into A only). FUN_140EE1920 is entered as a tail jump to FUN_140EE1040(out, src): the copy itself runs natively.

usage: spec_scout_step.py <exe> <probe out dir> <tag: 66 | 66c> [step ...]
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


def parse_log(path: str, tag: str) -> dict[int, dict]:
    steps, cur, last = {}, None, None
    T = 'B' + tag.upper()
    for line in open(path, errors='replace').read().replace('\r', '').split('\n'):
        line = line.replace(T + ' ', 'B66 ').replace(T + '_RNG', 'B66_RNG')
        m = re.match(r'PLAN n=(\d+) k=\d+ src=(\w+) A=(\w+)\.\.(\w+) B=(\w+)\.\.(\w+)', line)
        if m and int(m[1]) in steps and 'plan' not in steps[int(m[1])]:
            steps[int(m[1])]['plan'] = tuple(int(x, 16) for x in m.groups()[1:]); continue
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


def powf_square(e: Emu):
    """powf(x, 2.0) only: x*x is exact in double (at most 48 significant bits), so one rounding to float is the correctly rounded
    result; a square on a float rounding midpoint (where a non-exact pow could round the other way) is refused, as is any other y.
    Checked indirectly: each step's generator state and records at the return must equal the capture."""
    from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1
    import fractions
    xb = e.mu.reg_read(UC_X86_REG_XMM0) & 0xFFFFFFFF
    x = struct.unpack('<f', struct.pack('<I', xb))[0]
    y = struct.unpack('<f', struct.pack('<I', e.mu.reg_read(UC_X86_REG_XMM1) & 0xFFFFFFFF))[0]
    if y != 2.0: return False
    sq = x * x  # exact in double
    r = struct.unpack('<f', struct.pack('<f', sq))[0]
    lo, hi = sorted((r, struct.unpack('<f', struct.pack('<I', struct.unpack('<I', struct.pack('<f', r))[0] + (1 if sq > r else -1)))[0]))
    if fractions.Fraction(sq) == (fractions.Fraction(lo) + fractions.Fraction(hi)) / 2: return False
    e.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', r))[0])
    POWF_CALLS[0] += 1
    return None


POWF_CALLS = [0]
PTRACE: list[str] = []
TEAMS: dict[int, int] = {}


def run(exe: str, d: str, s: dict, tag: str) -> bool:
    n = s['n']
    f = lambda kind: os.path.join(d, '%s%s_%d%s.bin' % (kind[0], tag, n, kind[1]))
    edit, comp, recs = (open(f((k, '')), 'rb').read() for k in ('edit', 'comp', 'recs'))
    if os.environ.get('SCOUT_THR'):  # diagnostic only: move the value threshold (EditData +0x16ECBF4)
        edit = edit[:0x16ECBF4] + struct.pack('<i', int(os.environ['SCOUT_THR'])) + edit[0x16ECBF8:]
    want = open(f(('recs', '_ret')), 'rb').read()
    e = Emu(exe, footprint=bool(os.environ.get('SCOUT_FP')))
    e.replace_allocator()
    e.import_handlers['qsort'] = qsort_desc_u32
    e.import_handlers['powf'] = powf_square
    map_editdata(e, Capture('probe66 step %d' % n, '', EDIT_BASE, 'arbitrary base (run66.log has no EditData address)'), edit)
    define_mode_manager(e)
    define_static_globals(e)
    e.load('scout component', s['comp'], comp)
    e.load('scout records', s['recs'], recs)
    if os.environ.get('SCOUT_TABLE_FROM'):
        # The component block at +0xA48 continues past the three records: FUN_140F1C880 scans 32 entries of 0x1C bytes at +0x5AC
        # (ref at +0, as in the game's initialiser 0x140F1C8F0: SquadRef_Invalid, 0xD at +8, Date_Invalid at +0x10; +0x14..+0x1C not set there), not dumped by
        # probes 66-66f. Rebuilt from a log's C8 lines (FUN_140F1C880 returns 1 exactly for the refs in the table): membership only,
        # in sorted order (the order is not read by FUN_140F1C880). Stated substitution.
        held = sorted({int(m, 16) for m in re.findall(r'^C8 n=%d ref=([0-9a-f]{16}) al=1' % n,
                       open(os.environ['SCOUT_TABLE_FROM'], errors='replace').read().replace('\r', ''), re.M)})
        assert len(held) <= 32, len(held)
        inv = struct.pack('<HHI', 0xFFFF, 0, 0)
        ents = b''.join((struct.pack('<Q', r) if k < len(held) else inv) + struct.pack('<QI', 0xD, 0x0000FFFF) + bytes(8)
                        for k, r in enumerate(held + [0] * (32 - len(held))))  # 0x1C each: +0 ref, +8 0xD, +0x10 date, +0x14 unknown
        assert len(ents) == 32 * 0x1C
        e.load('scout block tail (C8 table, rebuilt)', s['recs'] + 0x5AC, ents)
    g = e.synthetic('generator', 16)
    e.define(g, struct.pack('<4I', *s['rng_in']), 'generator words', 'run66.log B66_RNG at step %d entry' % n)
    e.define(RNG_GLOBAL, struct.pack('<Q', g), 'generator pointer', 'Random_Xorshift128_Next reads [0x1437066A8] (disassembly)')
    pf = f
    if 'plan' not in s and os.environ.get('SCOUT_PLAN_FROM'):  # 'dir tag n': another capture's plan (same save), stated substitution
        pd, pt, pn = os.environ['SCOUT_PLAN_FROM'].split()
        s['plan'] = parse_log(os.path.join(pd, 'run%s.log' % pt), pt)[int(pn)]['plan']
        pf = lambda kind: os.path.join(pd, '%s%s_%s%s.bin' % (kind[0], pt, pn, kind[1]))
    if 'plan' in s:
        src, a0, a1, b0, b1 = s['plan']
        e.load('club plan header', src, open(pf(('plan', '')), 'rb').read())
        e.load('club plan vector A', a0, open(pf(('vecA', '')), 'rb').read())
        e.load('club plan vector B', b0, open(pf(('vecB', '')), 'rb').read())
        from unicorn.x86_const import UC_X86_REG_RIP
        def plan_copy(em, src=src):  # FUN_140EE1920 -> tail jump into FUN_140EE1040(out = rcx, src)
            TEAMS[em.reg('rdx') & 0xFFFFFFFF] = TEAMS.get(em.reg('rdx') & 0xFFFFFFFF, 0) + 1
            em.reg('rdx', src); em.mu.reg_write(UC_X86_REG_RIP, 0x140EE1040)
        e.on(0x140EE1920, plan_copy)
    cnt = [0]
    seq = []
    def on_next(em):
        cnt[0] += 1
        seq.append((struct.unpack('<Q', em.read(em.reg('rsp'), 8))[0], struct.unpack('<4I', em.read(g, 16))))
    e.on(NEXT, on_next)
    vals = []
    thr = struct.unpack('<i', edit[0x16ECBF4:0x16ECBF8])[0]
    e.on(0x140F1F6DE, lambda em: vals.append(['c5705c0=%d' % (em.reg('rax') & 0xFFFFFFFF)]))
    e.on(0x140F1F6F7, lambda em: vals[-1].append('value=%d thr=%d' % (struct.unpack('<i', struct.pack('<I', em.reg('rax') & 0xFFFFFFFF))[0], thr)))
    def wage(em):
        from unicorn.x86_const import UC_X86_REG_R13
        r13 = em.mu.reg_read(UC_X86_REG_R13); head = struct.unpack('<i', em.read(em.reg('rsp') + 0x60, 4))[0]
        w = struct.unpack('<i', em.read(r13 + 0x15C, 4))[0]
        vals[-1].append('headroom=%d wage15c=%d ref=%016x' % (head, w, struct.unpack('<Q', em.read(r13 + 0x2C, 8))[0]))
    e.on(0x140F1F703, wage)
    if os.environ.get('SCOUT_PTRACE'):  # the same per-player lines as probe 66e (P1 loop head, P2 Lineup_CriterionC1, P3 FUN_1415705C0)
        from unicorn.x86_const import UC_X86_REG_R13
        cur = [0]
        def p1(em):
            r = em.mu.reg_read(UC_X86_REG_R13); cur[0] = struct.unpack('<Q', em.read(r + 0x2C, 8))[0]
            PTRACE.append('P1 ref=%016x f13c=%08x f14a=%02x f150=%02x f160=%08x' % (cur[0], struct.unpack('<I', em.read(r + 0x13C, 4))[0], em.read(r + 0x14A, 1)[0], em.read(r + 0x150, 1)[0], struct.unpack('<I', em.read(r + 0x160, 4))[0]))
        e.on(0x140F1F418, p1)
        def refnow(em):
            return struct.unpack('<Q', em.read(em.mu.reg_read(UC_X86_REG_R13) + 0x2C, 8))[0]
        from unicorn.x86_const import UC_X86_REG_RDX
        e.on(0x140F1F361, lambda em: PTRACE.append('C4F0IN ref=%016x date=%08x' % (refnow(em), struct.unpack('<I', em.read(em.mu.reg_read(UC_X86_REG_RDX), 4))[0])))
        e.on(0x140F1F332, lambda em: PTRACE.append('C8 ref=%016x al=%x' % (refnow(em), em.reg('rax') & 0xFF)))
        e.on(0x140F1F366, lambda em: PTRACE.append('C4F0 ref=%016x eax=%x' % (refnow(em), em.reg('rax') & 0xFFFFFFFF)))
        e.on(0x140F1F40F, lambda em: PTRACE.append('TIER ref=%016x eax=%x' % (refnow(em), em.reg('rax') & 0xFFFFFFFF)))
        e.on(0x140F1F4B8, lambda em: PTRACE.append('P2 ref=%016x eax=%x' % (cur[0], em.reg('rax') & 0xFFFFFFFF)))
        e.on(0x140F1F6DE, lambda em: PTRACE.append('P3 ref=%016x eax=%x' % (cur[0], em.reg('rax') & 0xFFFFFFFF)))
    e.on(0x140F1F720, lambda em: vals[-1].append('PUSH %016x' % struct.unpack('<Q', em.read(em.reg('rdx'), 8))[0]))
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
        print('step %d: stopped: %s; refused %s; return address %#x' % (n, r.stop, e.refused[-3:], struct.unpack('<Q', e.read(e.reg('rsp'), 8))[0])); return False
    if os.environ.get('SCOUT_FP'):
        print('  file .data reads:', sorted('%x' % a for a in r.footprint.file_data_reads)[:60])
    out = struct.unpack('<4I', e.read(g, 16))
    got = e.read(s['recs'], len(want))
    ok_rng, ok_rec = out == s['rng_out'], got == want
    if os.environ.get('SCOUT_SEQ'):
        for k, row in enumerate(vals): print('   V', k, row)
        for k, (ret, st) in enumerate(seq): print('   E %3d ret %x state %s' % (k, ret, ' '.join('%08x' % x for x in st)))
        for k, (kind, site) in enumerate(s['draws']): print('   L %3d %s %x' % (k, kind, site))
    if os.environ.get('SCOUT_PTRACE'):
        open(os.environ['SCOUT_PTRACE'] + '_%d.txt' % n, 'w').write('\n'.join(PTRACE) + '\n'); PTRACE.clear()
    print('  FUN_140EE1920 calls by team:', {'%x' % k: v for k, v in TEAMS.items()}); TEAMS.clear()
    print('  powf(x, 2) calls modelled: %d' % POWF_CALLS[0]); POWF_CALLS[0] = 0
    diff = [i for i in range(len(want)) if got[i] != want[i]]
    print('step %d idx %d mode %d: generator %s (%s vs %s), Next %d (log %d), records %s%s' % (
        n, s['idx'], s['mode'], 'equal' if ok_rng else 'DIFFERS', ' '.join('%08x' % x for x in out), ' '.join('%08x' % x for x in s['rng_out']),
        cnt[0], s['ndraws'], 'equal' if ok_rec else 'DIFFER at %d bytes (first %#x)' % (len(diff), diff[0]), ''))
    return ok_rng and ok_rec


def main() -> None:
    exe, d, tag = sys.argv[1], sys.argv[2], sys.argv[3]
    steps = parse_log(os.path.join(d, 'run%s.log' % tag), tag)
    want = [int(x) for x in sys.argv[4:]] or sorted(steps)
    ok = all([run(exe, d, steps[k], tag) for k in want])
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
