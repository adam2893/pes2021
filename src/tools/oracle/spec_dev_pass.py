#!/usr/bin/env python3
"""Spec: the setup's development-phase pass under emulation against production (oracle_prod), in two parts.

1. PlayerDev_ComputeRecord (0x1415396D0) with its third argument 1 on record 0 of probe 64 A, its inputs written into the record (fame
   +0x13C bits 6-17, age +0x1C bits 0-5, field 0x30 +0x18 bits 28-30, the skill flag of skill_ids[0x26]) and the four fame bounds as
   arguments: the progress byte (+5 of the output) against ml::compute_progress. Cases: random, plus the edges (equal global and team
   ranges, the NaN paths; team bounds 0 / 0xFFFFFFFF; ages 0..63; field 0x30 0..7; fames at the bounds), which also exercise the byte
   wraparound.
2. The whole MLSetup_DevPhasePass (0x141329EF0) on probe 64 A with every record's development bytes put back to the team load's values
   (phase 0x13 kept, else 0; pairs, progress, the +0x140 phase mark and bucket 0): every record's phase, bucket, progress, pair bytes and
   mark against ml::creation_dev_pass on the same state (oracle_prod devpass). Probe 64 A is at the remap's entry: the pass's inputs
   (squads, captains, fame, abilities, states) are the ones it saw, or the remap's, the same for both sides.

usage: spec_dev_pass.py <exe> <oracle_prod> [--random N] [--seed S] [--skip1]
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
from state import PROBE64_A, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

COMPUTE, PASS = 0x1415396D0, 0x141329EF0
P, PLAYER_COUNT = 0x17C, 0xD0BCE8
SKILL_IDS = 0x142979100


def u32(b: bytes, o: int) -> int: return struct.unpack_from('<I', b, o)[0]


def reset_dev(edit: bytearray) -> None:
    for i in range(u32(edit, PLAYER_COUNT)):
        p = i * P
        if edit[p + 0x150] != 0x13: edit[p + 0x150] = 0
        edit[p + 0x151:p + 0x156] = b'\0' * 5
        struct.pack_into('<I', edit, p + 0x140, u32(edit, p + 0x140) & 0x3FFFFF80)


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    r = random.Random(opt('--seed', 1))
    edit = bytearray(open(PROBE64_A.edit_path, 'rb').read())
    e = Emu(exe, footprint=False)
    e.replace_allocator()
    base = map_editdata(e, PROBE64_A)
    define_mode_manager(e)
    define_static_globals(e)
    tmpdir = 'private-reference/oracle/scratch'

    bad = []
    if '--skip1' not in sys.argv:
    # ---- part 1: the progress byte ----
        skill = struct.unpack('<i', bytes(e.read(SKILL_IDS + 4 * 0x26, 4)))[0]
        word, bit = (9, skill - 0x40) if skill < 0x60 else (10, skill - 0x60)
        cases = []
        for fame, amax, amin, tmax, tmin in [(0, 0, 0, 0, 0xFFFFFFFF), (5, 5, 5, 5, 5), (7, 9, 3, 7, 7), (3, 9, 3, 0, 0xFFFFFFFF),
                                             (4095, 4095, 0, 4095, 0), (0, 4095, 0, 4095, 0), (100, 100, 100, 0, 7), (100, 200, 0, 7, 0xFFFFFFFF)]:
            for f30 in (0, 4, 7):
                for age in (0, 14, 15, 16, 25, 40, 63):
                    for sk in (0, 1): cases.append((fame, amax, amin, tmax, tmin, f30, sk, age))
        for _ in range(opt('--random', 3000)):
            amin = r.randrange(0, 4096); amax = r.randrange(amin, 4096); fame = r.randrange(amin, amax + 1)
            if r.random() < 0.2: tmax, tmin = 0, 0xFFFFFFFF
            else:
                tmin = r.randrange(amin, fame + 1); tmax = r.randrange(fame, amax + 1)
                if r.random() < 0.1: tmin = tmax = fame
            cases.append((fame, amax, amin, tmax, tmin, r.randrange(8), r.randrange(2), r.randrange(64)))
        rec, out = base, base + 0x1700000  # record 0; an output buffer inside EditData that the pass does not use here
        orig = bytes(e.read(rec, P))
        game = []
        for fame, amax, amin, tmax, tmin, f30, sk, age in cases:
            b = bytearray(orig)
            struct.pack_into('<I', b, 0x13C, (u32(b, 0x13C) & ~(0xFFF << 6)) | fame << 6)
            struct.pack_into('<I', b, 0x1C, (u32(b, 0x1C) & ~0x3F) | age)
            struct.pack_into('<I', b, 0x18, (u32(b, 0x18) & ~(7 << 28)) | f30 << 28)
            struct.pack_into('<I', b, 4 * word, (u32(b, 4 * word) & ~(1 << bit)) | sk << bit)
            e.write(rec, bytes(b))
            res = e.call(COMPUTE, out, rec, 1, amax, amin, tmax, tmin, max_insns=5_000_000)
            game.append(e.read(out + 5, 1)[0] if res.ok else None)
        e.write(rec, orig)
        with tempfile.TemporaryDirectory(dir=tmpdir) as tmp:
            pth = tmp + '/progress.txt'
            open(pth, 'w').write(''.join(' '.join(str(x) for x in c) + '\n' for c in cases))
            prod = [int(x) for x in subprocess.run([driver, 'progress', pth], capture_output=True, text=True, check=True).stdout.split()]
        bad = [(c, g, q) for c, g, q in zip(cases, game, prod) if g != q]
        print('ComputeRecord progress byte: %d cases, %d stopped, %d differ' % (len(cases), sum(g is None for g in game), len(bad)))
        for b in bad[:8]: print('  ', b)

    # ---- part 2: the whole pass ----
    reset_dev(edit)
    e2 = Emu(exe, footprint=False)
    e2.replace_allocator()
    base2 = map_editdata(e2, PROBE64_A)
    define_mode_manager(e2)
    define_static_globals(e2)
    n = u32(edit, PLAYER_COUNT)
    e2.write(base2, bytes(edit[:n * P]))
    # Team_IdOfHandle (stub 0x1415185E0) jumps to a relocated body (0x144ADC120, class ordinary, 12 instructions), which the emulator never
    # runs. Its read logic, substituted at the stub: the handle at [rcx]; Team_InvalidHandle (0x14351AE44) -> 0x7FFF, else rcx = handle >> 14
    # and a tail jump to Team_IdFromHandle (0x1414BDB20, ordinary code, executed as is).
    from unicorn import UC_HOOK_CODE
    from unicorn.x86_const import UC_X86_REG_RAX, UC_X86_REG_RCX, UC_X86_REG_RIP, UC_X86_REG_RSP
    invalid = u32(bytes(e2.read(0x14351AE44, 4)), 0)

    def team_id_of_handle(uc, addr, size, ud):
        h = u32(bytes(uc.mem_read(uc.reg_read(UC_X86_REG_RCX), 4)), 0)
        if (h ^ invalid) & 0x3FFF == 0 and (h ^ invalid) & 0xFFFFC000 == 0:
            sp = uc.reg_read(UC_X86_REG_RSP)
            uc.reg_write(UC_X86_REG_RAX, 0x7FFF)
            uc.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0])
            uc.reg_write(UC_X86_REG_RSP, sp + 8)
        else:
            uc.reg_write(UC_X86_REG_RCX, h >> 14)
            uc.reg_write(UC_X86_REG_RIP, 0x1414BDB20)
    e2.mu.hook_add(UC_HOOK_CODE, team_id_of_handle, begin=0x1415185E0, end=0x1415185E0)
    print('substitution: Team_IdOfHandle thunk (relocated body read, 2026-11-26)')
    res = e2.call(PASS, 0, max_insns=0)
    print('MLSetup_DevPhasePass: %s, %d instructions' % (res.stop, res.instructions))
    after = bytes(e2.read(base2, n * P))
    gbytes = []
    for i in range(n):
        p = i * P
        w = u32(after, p + 0x140)
        gbytes.append((after[p + 0x150], w >> 30, after[p + 0x155]) + tuple(struct.unpack_from('<4b', after, p + 0x151)) + (w & 0x7F,))
    with tempfile.TemporaryDirectory(dir=tmpdir) as tmp:
        pth = tmp + '/edit.bin'
        open(pth, 'wb').write(edit)
        lines = subprocess.run([driver, 'devpass', exe, pth], capture_output=True, text=True, check=True).stdout.split('\n')
    qbytes = [tuple(int(x) for x in l.split()) for l in lines if l.strip()]
    names = ['phase', 'bucket', 'progress', 'pair0', 'pair1', 'pair2', 'pair3', 'mark']
    present = [i for i in range(n) if u32(edit, i * P + 0x30)]
    for k, nm in enumerate(names):
        print('  %-8s %d of %d equal' % (nm, sum(gbytes[i][k] == qbytes[i][k] for i in present), len(present)))
    diff = [i for i in present if gbytes[i] != qbytes[i]]
    for i in diff[:8]: print('  record %d: game %s production %s' % (i, gbytes[i], qbytes[i]))
    sys.exit(1 if bad or diff or not res.ok else 0)


if __name__ == '__main__':
    main()
