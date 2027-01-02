#!/usr/bin/env python3
"""Spec: how the original goes from the turned joints of a player to where they are drawn, with the build of his body, run in the emulation oracle.

The function at 0x141EBFF60 takes the turns of a frame (16-bit numbers), places every joint on the one before with the build's sizes, and lifts soles that are
below the ground by bending the leg. The functions for the build (weight, sizes of each bone, size of the whole man) run beside it. Parents and places at rest of
the joints, which the program reads from body_render_skel.ask when it starts, are written from that file. The output holds material of the game and stays in
private-reference/. The file: u32 bones of body.skl, u32 poses; for each pose: height, kilograms, 14 sliders; 19 turns and the hips' place as the program has
them after unpacking; then out: weight, size, 19 times turn and place, and for each bone of body.skl three sizes (carries, drawn, grow).

usage: spec_player_joints.py <PES2021.exe> <body.skl> <body_render_skel.ask> <out file> [--poses N] [--seed S]
"""
from __future__ import annotations

import argparse
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from spec_helper_bones import Body, conj, qmul, turn  # noqa: E402

JOINTS, WEIGHT, CARRIES, DRAWN, GROW, SIZE = 0x141EBFF60, 0x14195C580, 0x14195C710, 0x14195C830, 0x14195C950, 0x14195CA70
PARENTS, PLACES = 0x1437F4CD0, 0x1437F4D20
ORDER = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 0]  # of the joints in this function, as numbers in the file; the root last


def main() -> None:
    from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM3
    p = argparse.ArgumentParser(); p.add_argument('exe'); p.add_argument('skl'); p.add_argument('ask'); p.add_argument('out')
    p.add_argument('--poses', type=int, default=300); p.add_argument('--seed', type=int, default=1); a = p.parse_args()
    ask = open(a.ask, 'rb').read(); rest = []
    for j in range(20):
        _, _, on, x, y, z, _, *q = struct.unpack_from('<3i3f5f', ask, 8 + 44 * j); rest.append((on, (x, y, z), tuple(q)))
    skl = open(a.skl, 'rb').read(); body = Body(a.exe, skl); e, names = body.e, body.names

    # The lists of sizes: the program fills them when it starts, in the functions of this range (the one left out is another module's).
    e.define(0x1437C9000, bytes(0x2000), 'lists of sizes', 'zero at program start; the start-up functions below fill them')
    for f in e._fstarts:
        if 0x14020C130 <= f <= 0x14020DBD0 and f != 0x14020C5D0: body.run(f)

    def run(va, *args):
        r = e.call(va, *args)
        if not r.ok: sys.exit('the oracle stopped in %#x: %s' % (va, r.stop))
        return r
    bits = lambda f: struct.unpack('<I', struct.pack('<f', f))[0]
    number = lambda u: struct.unpack('<f', struct.pack('<I', u & 0xffffffff))[0]

    # The parts of the program around the function: the lock does nothing, and the frame it may write to is ours.
    e.replace(0x1403DC850, lambda e: (e.write(e.reg('rdx'), struct.pack('<i', -1)), e.reg('rax', e.reg('rdx'))))
    frame, rows = e.alloc(64), e.alloc(32 * 20); e.write(frame + 16, struct.pack('<Q', rows))
    e.replace(0x14195D010, lambda e: e.reg('rax', frame))
    yes = 0x1403D5190 + 0x1000000  # never executed: replaced below by "yes"
    table, man = e.alloc(64), e.alloc(1200); e.write(table, struct.pack('<8Q', *[yes] * 8)); e.write(man, struct.pack('<Q', table))
    e.replace(yes, lambda e: e.reg('rax', 1))
    note = 'filled by the program at its start from body_render_skel.ask (0x141EBC990)'
    e.define(PARENTS, struct.pack('<20i', *[ORDER.index(rest[j][0]) if rest[j][0] >= 0 else -1 for j in ORDER]), 'parents of the joints', note)
    e.define(PLACES, b''.join(struct.pack('<4f', *rest[j][1], 0) for j in ORDER), 'places of the joints', note)

    hashes = [body.known[n] for n in names]
    build, one, packed = man + 16, e.alloc(16), e.alloc(300)
    r = random.Random(a.seed); out = [struct.pack('<2I', len(names), a.poses)]; lifted = 0
    for k in range(a.poses):
        height = 180 if k == 0 else r.choice([r.randint(150, 210), r.randint(165, 200)])
        kilograms = 71 if k == 0 else r.randint(40, 120); sliders = [0 if k < 2 else r.randint(-7, 7) / 7 for _ in range(14)]
        e.mu.reg_write(UC_X86_REG_XMM0, bits(height)); weight = number(run(WEIGHT, 0, kilograms).xmm0)
        e.write(build, struct.pack('<16fI', height, weight, *sliders, 0))
        size = number(run(SIZE, build).xmm0); sizes = []
        for h in hashes:
            for f in (CARRIES, DRAWN, GROW): run(f, build, one, h); sizes += struct.unpack('<3f', e.read(one, 12))
        # each joint turned at random on the one before; the hips at heights from crouching to standing
        wild = 0 if k == 0 else r.choice([0.05, 0.2, 0.5]); world = {0: (0, 0, 0, 1)}
        for j in range(1, 20): on = rest[j][0]; world[j] = qmul(qmul(world[on], qmul(conj(rest[on][2]) if on else (0, 0, 0, 1), rest[j][2])), turn([r.gauss(0, wild) for _ in range(3)]))
        h16 = lambda v: max(-32767, min(32767, round(v)))
        root = [r.uniform(-.2, .2), rest[0][1][1] - (0 if k == 0 else r.choice([0, r.uniform(0, .05), r.uniform(0, .4)])), r.uniform(-.2, .2)]
        turns = [[h16(v * s) for v, s in zip(world[j], (32767, 32767, 32767, 10430.06))] for j in ORDER]; at = [h16(v * 256) for v in root]
        e.write(packed, b''.join(struct.pack('<4h', *t) for t in turns) + struct.pack('<3h', *at))
        e.mu.reg_write(UC_X86_REG_XMM3, 0); run(JOINTS, man, packed, packed)
        got = [struct.unpack('<7f', e.read(rows + 32 * i, 28)) for i in range(19)]
        real = [[t[0] / 32767, t[1] / 32767, t[2] / 32767, t[3] / 10430.06] for t in turns]; hips = [u / 256 + v for u, v in zip(at, rest[1][1])]
        lifted += sum(abs(x - y) > 1e-3 for i in (1, 4) for x, y in zip(got[i][:4], real[i])) > 0
        out.append(struct.pack('<%df' % (16 + 76 + 3 + 2 + 133 + len(sizes)), height, kilograms, *sliders, *[v for t in real[:19] for v in t], *hips, weight, size, *[v for g in got for v in g], *sizes))
    with open(a.out, 'wb') as f: f.write(b''.join(out))
    print(a.poses, 'poses, in', lifted, 'a sole was lifted')


if __name__ == '__main__':
    main()
