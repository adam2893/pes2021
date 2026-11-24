#!/usr/bin/env python3
"""Spec (K7, function level): the contract remap's first loop (MLSetup_RemapContracts 0x14156B980, observed at its exit 0x14156BCEA)
and MLSetup_NormalizeLoanEnds (0x141574A20), each against the research port (research/k7, through oracle_prod), on the same state.

Function-level equivalence only: the dependency answers (wage, confederation, league regulation, calendar type, window dates) are taken
from the game's own dependency functions run under emulation on the same state, and handed to the port as its RemapEnv. Whether those
dependencies, and the setup state before the remap, are reproduced by the constructor is the separate chain-level question.

Comparison: every byte of EditData and the generator state. Differences are reported per player-record offset.
Inputs: the probe 61 BuildSeason-entry state (a valid world; its contracts are already remapped, which the function treats as input), and
valid mutations of it (contract dates and states, ages, fields 0x30, loans, team slots, the setup setting, the user ref, the generator).

usage: spec_contract_remap.py <exe> <oracle_prod> [--mutations N] [--seed S] [--players N] [--footprint]
"""
from __future__ import annotations

import os
import random
import struct
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu, footprint_text  # noqa: E402
from state import EDITDATA_SIZE, PROBE61_BS, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

REMAP, REMAP_LOOP1_EXIT, NORMALIZE = 0x14156B980, 0x14156BCEA, 0x141574A20
CONFEDERATION, LEAGUE_REG, CALENDAR_TYPE, WAGE, EVENT_DATE = 0x1415111C0, 0x141510280, 0x1415762A0, 0x1415683B0, 0x141575680
RNG_PTR = 0x1437066A8
P_SIZE, P_COUNT = 0x17C, 0xD0BCE8
INVALID_TEAM = 0xFFFFFFFF
INVALID_REF = 0xFFFF            # .data 0x14351AE30 file image: u16 0xFFFF, id 0 (not a runtime capture; flagged in the report)
SEASON_START, SETTING, USER_REF = 0x178946C, 0x1795D20, 0x1819540
DRAWN = 0x27E1D783, 0x98D0810E, 0x257AF57C, 0x634E0808  # probe 61 S0 words: a valid generator state used as an input


def u32(b, o): return struct.unpack_from('<I', b, o)[0]


class Oracle:
    def __init__(self, exe: str, footprint: bool, cap=PROBE61_BS) -> None:
        self.e = Emu(exe, footprint=footprint)
        self.e.replace_allocator()
        self.base = map_editdata(self.e, cap)
        self.halt_at_loop1 = True
        define_mode_manager(self.e)
        define_static_globals(self.e)
        self.rng = self.e.synthetic('rng state', 16)
        self.e.define(self.rng, struct.pack('<4I', *DRAWN), 'rng state', 'input state (any valid xorshift state)')
        self.e.define(RNG_PTR, struct.pack('<Q', self.rng), 'rng state ptr', 'Random_Xorshift128_StatePtr 0x1437066A8')
        self.scratch = self.e.alloc(64)
        self.exit_state = None
        self.e.on(REMAP_LOOP1_EXIT, self._loop1_exit)

    def _loop1_exit(self, e: Emu) -> None:
        self.exit_state = (e.read(self.base, EDITDATA_SIZE), struct.unpack('<4I', e.read(self.rng, 16)))
        if self.halt_at_loop1: e._halt('loop 1 exit')

    def set_state(self, edit: bytes, rng: tuple) -> None:
        self.e.write(self.base, edit)
        self.e.write(self.rng, struct.pack('<4I', *rng))

    def call(self, fn, *args):
        r = self.e.call(fn, *args)
        if not r.ok: raise RuntimeError('%#x: %s' % (fn, r.stop))
        return r.rax

    def env(self, edit: bytes, rng: tuple, n: int) -> str:
        """The dependency answers for the port, from the game's own functions on this state."""
        self.set_state(edit, rng)
        s, h = self.scratch, struct.pack
        lines = ['global %x %x %x 9 %x %x' % (u32(edit, SEASON_START), u32(edit, SETTING), struct.unpack_from('<Q', edit, USER_REF)[0],
                                              INVALID_REF, INVALID_TEAM),
                 'rng %x %x %x %x' % rng]
        for t in (5, 8, 0xF, 0x11):
            self.e.write(s + 8, h('<I', t))
            self.call(EVENT_DATE, s, s + 8)
            lines.append('event %x %x' % (t, u32(self.e.read(s, 4), 0)))
        teams, regs = set(), set()
        for i in range(n):
            p = i * P_SIZE
            teams.update((u32(edit, p + 0x12C), u32(edit, p + 0x160)))
        for t in sorted(teams):
            self.e.write(s, h('<II', t, 0))
            conf = self.call(CONFEDERATION, s) & 0xFFFFFFFF
            self.e.write(s, h('<II', t, 0))
            reg = struct.unpack('<h', h('<H', self.call(LEAGUE_REG, s, s + 4) & 0xFFFF))[0]
            regs.add(reg)
            lines.append('team %x %x %x' % (t, conf, reg & 0xFFFF))
        for r in sorted(regs):
            lines.append('calendar %x %x' % (r & 0xFFFF, self.call(CALENDAR_TYPE, r & 0xFFFF) & 0xFFFFFFFF))
        for i in range(n):
            p = i * P_SIZE
            ref = struct.unpack_from('<Q', edit, p + 0x2C)[0]
            if ref >> 32 == 0: continue  # invalid ref: the remap skips the record
            team = u32(edit, p + 0x12C)
            lines.append('wage %x %x %x' % (ref, team, self.call(WAGE, ref, team) & 0xFFFFFFFF))
        self.set_state(edit, rng)
        return '\n'.join(lines) + '\n'

    def remap_loop1(self, edit: bytes, rng: tuple):
        self.set_state(edit, rng)
        self.exit_state = None
        r = self.e.call(REMAP)
        if self.exit_state is None: raise RuntimeError('remap did not reach the loop 1 exit: %s' % r.stop)
        return self.exit_state, r

    def normalize(self, edit: bytes, drop: int) -> bytes:
        self.set_state(edit, DRAWN)
        self.call(NORMALIZE, drop)
        return self.e.read(self.base, EDITDATA_SIZE)


def run_port(driver: str, cmd: list[str], edit: bytes, env: str) -> tuple[bytes, tuple | None]:
    d = 'private-reference/oracle/scratch'
    with tempfile.TemporaryDirectory(dir=d) as tmp:
        ep, vp, op = tmp + '/in.bin', tmp + '/env.txt', tmp + '/out.bin'
        open(ep, 'wb').write(edit)
        open(vp, 'w').write(env)
        args = [driver, cmd[0], ep, vp] + cmd[1:] + [op]
        out = subprocess.run(args, capture_output=True, text=True)
        if out.returncode != 0: raise RuntimeError('port failed: ' + out.stderr.strip())
        rng = None
        for line in out.stdout.split('\n'):
            if line.startswith('rng '): rng = tuple(int(x, 16) for x in line.split()[1:])
        return open(op, 'rb').read(), rng


def diff(a: bytes, b: bytes, n: int) -> dict:
    """Differing bytes: per player-record offset (records 0..n-1), else per EditData offset."""
    out = {}
    if a == b: return out
    for o in range(len(a)):
        if a[o] != b[o]:
            key = 'player+%#x' % (o % P_SIZE) if o < n * P_SIZE else 'edit+%#x' % o
            out[key] = out.get(key, 0) + 1
    return out


def mutate(edit: bytearray, rng: random.Random, n: int) -> list[str]:
    """Valid changes: real dates (days inside their month), contract states 0..5, ages and fields 0x30 at the rule boundaries, loans
    to real clubs or none, players without a club, the setup setting and the user ref."""
    def date():
        k = rng.random()
        if k < 0.3:  # rule boundaries around the 2020-08-01 season start and the window dates
            return rng.choice([0x010807E4, 0x1F0707E4, 0x020807E4, 0x1F0C07E4, 0x010107E5, 0x1E0607E4, 0x1F0807E5, 0x1C0207E5,
                               0x0000FFFF])
        y, m = rng.randrange(2018, 2027), rng.randrange(1, 13)
        dl = 28 if m == 2 else 30 if m in (4, 6, 9, 11) else 31
        return y | m << 16 | rng.randrange(1, dl + 1) << 24
    clubs = sorted({u32(edit, i * P_SIZE + 0x12C) for i in range(n)} - {INVALID_TEAM})
    notes = []
    for _ in range(rng.randrange(1, 40)):
        i = rng.randrange(n)
        p = i * P_SIZE
        k = rng.choice(['contract', 'state', 'age', 'f30', 'loan', 'loan_end', 'no_club'])
        if k == 'contract': struct.pack_into('<I', edit, p + 0x138, date())
        elif k == 'state': struct.pack_into('<I', edit, p + 0x13C, (u32(edit, p + 0x13C) & ~0xF) | rng.randrange(6))
        elif k == 'age':
            w = u32(edit, p + 28)
            struct.pack_into('<I', edit, p + 28, (w & ~0x3F) | rng.choice([16, 23, 24, 25, 29, 30, 34, 35, 38]))
        elif k == 'f30':
            w = u32(edit, p + 24)
            struct.pack_into('<I', edit, p + 24, (w & ~(7 << 28)) | rng.randrange(8) << 28)
        elif k == 'loan':
            w = u32(edit, p + 0x148) | 0x10000
            struct.pack_into('<I', edit, p + 0x148, w)
            struct.pack_into('<I', edit, p + 0x160, rng.choice(clubs + [INVALID_TEAM, u32(edit, p + 0x12C)]))
        elif k == 'loan_end': struct.pack_into('<I', edit, p + 0x16C, date())
        else: struct.pack_into('<I', edit, p + 0x12C, INVALID_TEAM)
        notes.append('%s@%d' % (k, i))
    if rng.random() < 0.3:
        v = rng.choice([0, 1, 2, 3])
        struct.pack_into('<I', edit, SETTING, v)
        notes.append('setting=%d' % v)
    if rng.random() < 0.2:
        i = rng.randrange(n)
        struct.pack_into('<Q', edit, USER_REF, struct.unpack_from('<Q', edit, i * P_SIZE + 0x2C)[0])
        notes.append('user_ref=%d' % i)
    return notes


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    nmut, seed = opt('--mutations', 0), opt('--seed', 1)
    edit0 = bytearray(open(PROBE61_BS.edit_path, 'rb').read())
    n = u32(edit0, P_COUNT)
    if '--players' in sys.argv:  # a shorter player table (the loops' own bound): used for the footprint run only
        n = opt('--players', n)
        struct.pack_into('<I', edit0, P_COUNT, n)
    edit0 = bytes(edit0)
    t0 = time.time()
    o = Oracle(exe, footprint='--footprint' in sys.argv)
    rngp = random.Random(seed)
    tally = {'remap equal': 0, 'remap mismatch': 0, 'normalize equal': 0, 'normalize mismatch': 0, 'stopped': 0, 'invalid': 0}
    for m in range(nmut + 1):
        edit = bytearray(edit0)
        rng = DRAWN
        notes = ['captured state']
        if m > 0:
            notes = mutate(edit, rngp, n)
            rng = tuple(rngp.getrandbits(32) | 1 for _ in range(4))
        edit = bytes(edit)
        try:
            env = o.env(edit, rng, n)
            (oe, orng), res = o.remap_loop1(edit, rng)
            if m == 0 and '--footprint' in sys.argv: print(footprint_text(res))
            pe, prng = run_port(driver, ['remap'], edit, env)
            d = diff(oe, pe, n)
            if d or orng != prng:
                tally['remap mismatch'] += 1
                print('REMAP MISMATCH %d %s: %s rng %s' % (m, notes[:6], dict(list(d.items())[:8]), 'equal' if orng == prng else (orng, prng)))
            else: tally['remap equal'] += 1
            for drop in (0, 1):
                oe2 = o.normalize(edit, drop)
                pe2, _ = run_port(driver, ['normalize', str(drop)], edit, env)
                d2 = diff(oe2, pe2, n)
                if d2:
                    tally['normalize mismatch'] += 1
                    print('NORMALIZE MISMATCH %d drop %d %s: %s' % (m, drop, notes[:6], dict(list(d2.items())[:8])))
                else: tally['normalize equal'] += 1
        except RuntimeError as ex:
            tally['stopped'] += 1
            print('STOPPED %d %s: %s' % (m, notes[:6], ex))
        if m == 0: print('captured state done (%.0fs): %s' % (time.time() - t0, tally), flush=True)
    print('total (%.0fs): %s' % (time.time() - t0, tally))
    print('powf calls refused: %d' % len(o.e.refused), o.e.refused[:3])


if __name__ == '__main__':
    main()
