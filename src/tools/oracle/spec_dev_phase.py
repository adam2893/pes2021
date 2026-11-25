#!/usr/bin/env python3
"""Spec: PlayerDev_NextPhase (0x141539380, third argument 1) and the bucket rule FUN_141537D80 under emulation against production
ml::next_phase / ml::dev_bucket (oracle_prod devphase), on the player records' development bytes +0x150..+0x155: every record of probe
64 A as captured, then random records (phase 0..22, the four pair scores -100..100, progress 0..255) written into one record.

usage: spec_dev_phase.py <exe> <oracle_prod> [--random N] [--seed S]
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
PLAYER_SIZE, PLAYER_COUNT = 0x17C, 0xD0BCE8


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    r = random.Random(opt('--seed', 1))
    edit = open(PROBE64_A.edit_path, 'rb').read()
    n = struct.unpack_from('<I', edit, PLAYER_COUNT)[0]
    cases = [('captured', edit[i * PLAYER_SIZE + 0x150:i * PLAYER_SIZE + 0x156]) for i in range(n)]
    for _ in range(opt('--random', 3000)):
        cases.append(('random', bytes([r.randrange(23)] + [r.randrange(-100, 101) & 0xFF for _ in range(4)] + [r.randrange(256)])))

    e = Emu(exe, footprint=False)
    e.replace_allocator()
    base = map_editdata(e, PROBE64_A)
    define_mode_manager(e)
    define_static_globals(e)
    rec = base  # record 0: its development bytes are overwritten per case
    game = []
    for _, b in cases:
        e.write(rec + 0x150, b)
        a = e.call(NEXT_PHASE, rec, 0, 1, 0, max_insns=20_000_000)
        k = e.call(BUCKET, rec, max_insns=1_000_000)
        game.append(None if not (a.ok and k.ok) else (a.rax & 0xFF, k.rax & 0xFFFFFFFF))
    with tempfile.TemporaryDirectory(dir='private-reference/oracle/scratch') as tmp:
        p = tmp + '/dev.txt'
        open(p, 'w').write(''.join(b.hex() + '\n' for _, b in cases))
        out = subprocess.run([driver, 'devphase', exe, p], capture_output=True, text=True, check=True).stdout.split('\n')
    prod = [tuple(int(x) for x in l.split()) for l in out if l.strip()]
    tally: dict[str, list] = {}
    for (cls, b), g, q in zip(cases, game, prod):
        t = tally.setdefault(cls, [0, 0, 0, 0, []])
        if g is None: t[3] += 1; continue
        t[0] += g[0] == q[0]
        t[1] += g[1] == q[1]
        t[2] += 1
        if (g[0] != q[0] or g[1] != q[1]) and len(t[4]) < 8: t[4].append('%s: game %d/%d, production %d/%d' % (b.hex(), g[0], g[1], q[0], q[1]))
    for cls, (np_, nb, nn, stopped, ex) in tally.items():
        print('%-9s next phase %d of %d equal, bucket %d of %d equal, %d stopped %s' % (cls, np_, nn, nb, nn, stopped, ex))


if __name__ == '__main__':
    main()
