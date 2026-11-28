#!/usr/bin/env python3
"""Spec: the daily sample's post-step phase update (ML_PlayerDevelopment_DailySample 0x141328230, 0x14132899B-0x141328A40) under
emulation vs production ml::phase_after_step (oracle_prod devstep). Game side: PlayerDev_NextPhase(record, 0, 0) (0x141539380, the
step's EDX = R8D = 0) and FUN_141537D80 (the bucket) are emulated; the branch between them (result in 1..0x16: phase = result, bucket
= FUN_141537D80; else a current phase in 1..0x16 whose flag FUN_14153CC90 (row +0x27 of 0x1429848E0) is set takes the bucket when it
differs) is the disassembly's, applied here. Records: every record of probe 64 A with progress capped at 0xFE (a step cannot reach
0xFF), then random records (phase 0..22, pairs -100..100, progress 0..0xFE, bucket 0..3).

usage: spec_dev_step.py <exe> <oracle_prod> [--random N] [--seed S]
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

NEXT_PHASE, BUCKET = 0x141539380, 0x141537D80
PHASE_ROWS = 0x1429848E0  # 23 rows of 0x30; +0x27 the bucket flag (FUN_14153CC90 reads 0x142984907 + phase * 0x30)
PLAYER_SIZE, PLAYER_COUNT = 0x17C, 0xD0BCE8


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    r = random.Random(opt('--seed', 1))
    edit = open(PROBE64_A.edit_path, 'rb').read()
    n = struct.unpack_from('<I', edit, PLAYER_COUNT)[0]
    cases = []
    for i in range(n):
        b = bytearray(edit[i * PLAYER_SIZE + 0x150:i * PLAYER_SIZE + 0x156])
        b[5] = min(b[5], 0xFE)
        cases.append(('captured', bytes(b), struct.unpack_from('<I', edit, i * PLAYER_SIZE + 0x140)[0] >> 30))
    for _ in range(opt('--random', 3000)):
        cases.append(('random', bytes([r.randrange(23)] + [r.randrange(-100, 101) & 0xFF for _ in range(4)] + [r.randrange(0xFF)]),
                      r.randrange(4)))

    e = Emu(exe, footprint=False)
    e.replace_allocator()
    base = map_editdata(e, PROBE64_A)
    define_mode_manager(e)
    define_static_globals(e)
    flags = [e.read(PHASE_ROWS + ph * 0x30 + 0x27, 1)[0] for ph in range(23)]
    rec = base  # record 0, overwritten per case
    word140 = struct.unpack_from('<I', edit, 0x140)[0] & 0x3FFFFFFF
    game = []
    for _, b, bucket in cases:
        e.write(rec + 0x150, b)
        e.write(rec + 0x140, struct.pack('<I', word140 | bucket << 30))
        a = e.call(NEXT_PHASE, rec, 0, 0, 0, max_insns=20_000_000)
        if not a.ok: game.append(None); continue
        res = a.rax & 0xFFFFFFFF
        phase, bk = b[0], bucket
        if 1 <= res <= 0x16:
            e.write(rec + 0x150, bytes([res]))
            k = e.call(BUCKET, rec, max_insns=1_000_000)
            if not k.ok: game.append(None); continue
            phase, bk = res, k.rax & 0xFFFFFFFF
        elif 1 <= phase <= 0x16 and flags[phase]:
            k = e.call(BUCKET, rec, max_insns=1_000_000)
            if not k.ok: game.append(None); continue
            if (k.rax & 0xFFFFFFFF) != bk: bk = k.rax & 0xFFFFFFFF
        game.append((phase, bk))
    os.makedirs('private-reference/oracle/scratch', exist_ok=True)
    with tempfile.TemporaryDirectory(dir='private-reference/oracle/scratch') as tmp:
        p = tmp + '/step.txt'
        open(p, 'w').write(''.join(b.hex() + '%02x\n' % k for _, b, k in cases))
        out = subprocess.run([driver, 'devstep', exe, p], capture_output=True, text=True, check=True).stdout.split('\n')
    prod = [tuple(int(x) for x in l.split()) for l in out if l.strip()]
    tally: dict[str, list] = {}
    for (cls, b, k), g, q in zip(cases, game, prod):
        t = tally.setdefault(cls, [0, 0, 0, 0, []])
        if g is None: t[3] += 1; continue
        t[2] += 1
        t[0] += g == q
        t[1] += g[0] != b[0]
        if g != q and len(t[4]) < 8: t[4].append('%s/%d: game %s, production %s' % (b.hex(), k, g, q))
    for cls, (eq, changed, nn, stopped, ex) in tally.items():
        print('%-9s %d of %d equal (phase changed in %d), %d stopped %s' % (cls, eq, nn, changed, stopped, ex))


if __name__ == '__main__':
    main()
