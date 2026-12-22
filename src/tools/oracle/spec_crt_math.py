#!/usr/bin/env python3
"""Spec: is the fast reference run of the maths comparison (src/tools/me/crt_check.cpp, original code run natively under Rosetta) the
original? Runs the same bytes in the emulation oracle, an independent implementation of the processor, and compares the results bit for
bit. Criterion F1-4 of docs/me/f1-math-criteria.md. Inputs: special values, random bit patterns, values in the range the game uses.

usage: spec_crt_math.py <directory with ucrtbase.img and game_math.img> <x86-64 build of crt_check> [--inputs N] [--seed S]
"""
from __future__ import annotations

import argparse
import os
import random
import struct
import subprocess
import sys

from unicorn import UcError

sys.path.insert(0, os.path.dirname(__file__))
from winmaths import FUNCTIONS, Code, WindowsMaths  # noqa: E402

GAME = {'table_sine': 0xc80, 'rough_atan2': 0xd40}
bits = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]


def inputs(n: int, r: random.Random) -> list[tuple[int, int]]:
    centres = (0, 0x00800000, 0x39000000, 0x3c000000, 0x3f000000, 0x3f490fdb, 0x3f800000, 0x3fc90fdb, 0x42b17218, 0x43340000, 0x43b40000, 0x48f42400,
               0x4b000000, 0x4b742400, 0x7f7fffff, 0x7f800000, 0x7fc00000)
    special = [((c + d) & 0x7fffffff) | s for c in centres for d in (-1, 0, 1) for s in (0, 0x80000000)]
    out = [(a, b) for a in special for b in special]
    r.shuffle(out)
    out = out[:n // 4] + [(a, special[i % len(special)]) for i, a in enumerate(special)]
    while len(out) < n:
        k = len(out) % 3
        out.append((r.getrandbits(32), r.getrandbits(32)) if k == 0 else (bits(r.uniform(-4, 4)), bits(r.uniform(-4, 4))) if k == 1 else
                   (bits(r.uniform(-400, 400)), bits(r.uniform(-120, 120))))
    return out


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument('images')
    p.add_argument('crt_check')
    p.add_argument('--inputs', type=int, default=20000)
    p.add_argument('--seed', type=int, default=1)
    a = p.parse_args()
    library, game = WindowsMaths(os.path.join(a.images, 'ucrtbase.img')), Code(open(os.path.join(a.images, 'game_math.img'), 'rb').read())
    bad = 0
    for name, at in {**FUNCTIONS, **GAME}.items():
        pairs = inputs(a.inputs, random.Random(a.seed))
        file = 'game_math.img' if name in GAME else 'ucrtbase.img'
        native = subprocess.run([a.crt_check, 'list', 'orig', name, os.path.join(a.images, file)], input=b''.join(struct.pack('<II', *x) for x in pairs),
                                capture_output=True, check=True).stdout
        native = struct.unpack('<%dI' % len(pairs), native)
        try: oracle = [(game if name in GAME else library).call(at, *x) for x in pairs]
        except UcError as e: sys.exit('%s: the oracle stopped: %s' % (name, e))
        if name in GAME: oracle = [0x7fc00000 if v & 0x7fffffff > 0x7f800000 else v for v in oracle]
        differ = [(x, o, v) for x, o, v in zip(pairs, oracle, native) if o != v]
        print('%-12s %d inputs, %d differ %s' % (name, len(pairs), len(differ), ['%08x %08x: oracle %08x native %08x' % (*x, o, v) for x, o, v in differ[:3]] or ''))
        bad += bool(differ)
    sys.exit(bad)


if __name__ == '__main__': main()
