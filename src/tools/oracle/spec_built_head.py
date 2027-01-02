#!/usr/bin/env python3
"""Spec: how the original shapes the head of a player without a face of his own, run in the emulation oracle on the real files.

The program reads the skull, the places of its bones and the parts itself (MontageSkullJob, second step) and works out one matrix for each bone from
27 pairs of numbers and a few sizes. Only those numbers are ours. Writes them and the matrices for tests/engine/built_head_unit_test.cpp; the file holds
material of the game and stays in private-reference/. The file: u32 heads, u32 bones, names of 32 bytes; for each head 54 floats (pairs), 7 floats (sizes),
then 16 floats a bone (x, y, z and place as columns) and 2 floats (the head's own size and its opposite).

usage: spec_built_head.py <PES2021.exe> <folder montage> <out file> [--heads N] [--seed S] [--show]
"""
from __future__ import annotations

import argparse
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_helper_bones import maths, thread  # noqa: E402

JOB, READY = 0x14198B570, 0x14198D3D0
FILES = ['skull.bin', 'resetFaceData.bin', 'baseFaceData1.bin', 'parts.bin', 'FacePartsEyelidU01.bin', 'FacePartsEyelidL01.bin', 'FacePartsNose01.bin', 'FacePartsMouthU01.bin', 'FacePartsMouthB01.bin']
ORDER = 0x143516EE8     # 44 rows of 32 bytes: number of the value that a row takes
SIZES = [1, 0, 1, 0, 0, 1, 0]   # at +604 (head), +608, +612 (eyeballs), +616, +620, +624, +628


class Head:
    def __init__(self, exe: str, folder: str) -> None:
        e = self.e = Emu(exe, footprint=False)
        e.replace_allocator(); maths(e); thread(e); self.names()
        e.replace(READY, lambda e: e.reg('rax', 0))  # 0: read already
        # posix_memalign of the program's memory library (address of the result, alignment, size)
        e.replace(0x14038E3E0, lambda e: (e.write(e.reg('rcx'), struct.pack('<Q', e.alloc(e.reg('r8'), max(16, e.reg('rdx'))))), e.reg('rax', 0)))
        e.replace(0x14038E6F0, lambda e: e.free(e.reg('rcx')) if e.reg('rcx') else None)
        def string(at): return bytes(e.read(at, 128)).split(b'\0')[0]
        def find(_): i = string(e.reg('rcx')).find(string(e.reg('rdx'))); e.reg('rax', e.reg('rcx') + i if i >= 0 else 0)
        def order(_): x, y = string(e.reg('rcx')), string(e.reg('rdx')); e.reg('rax', (x > y) - (x < y) & 2**64 - 1)
        e.import_handlers.update({'strstr': find, 'strcmp': order})
        e.define(0x1437CB9C0, bytes(0x1790), 'limits and constants of the eyes', 'zero at program start; the start-up functions below fill them')
        for made in (0x14020ED30, 0x14020F2F0, 0x14020F7E0, 0x14020FCD0, 0x14020FCE0, 0x14020FCF0, 0x14020FD00, 0x14020FD10, 0x14020FD20, 0x14020FD30):
            r = e.call(made)
            if not r.ok: sys.exit('start-up function %#x: %s' % (made, r.stop))
        # they turn the two sizes of the head into shares of a range (-1 to 1); we want the sizes themselves
        for share in (0x14195C390, 0x14195C330): e.replace(share, lambda _: None)
        self.files = []
        for n in FILES:
            b = open(os.path.join(folder, n), 'rb').read(); at = e.synthetic(n, len(b)); e.write(at, b); e.unknown.remove_range(at, at + len(b)); self.files.append((at, len(b)))
        b = open(exe, 'rb').read(); self.order = [struct.unpack('<i', e.read(ORDER + 32 * i, 4))[0] for i in range(44)]

    def names(self) -> None:
        """Names as the program keeps them: each text once, an object whose first field leads to the text."""
        e, known = self.e, {}
        def text(at): 
            b = e.read(at, 64); return b.split(b'\0')[0]
        def made(t):
            if t not in known:
                p = e.alloc(len(t) + 1); e.write(p, t + b'\0'); known[t] = e.alloc(32); e.write(known[t], struct.pack('<QQiI', p, len(t), 1, 1))
            return known[t]
        e.replace(0x141B32D50, lambda _: e.reg('rax', made(text(e.reg('rcx')))))
        e.replace(0x141B34820, lambda _: e.reg('rax', e.reg('rdx')))
        e.replace(0x141B34480, lambda _: None)
        e.replace(0x141B33670, lambda _, box=e.alloc(16): (e.write(box, struct.pack('<Q', made(b''))), e.reg('rax', box)))

    def u64(self, at): return struct.unpack('<Q', self.e.read(at, 8))[0]

    def shape(self, pairs, sizes):
        e = self.e; job = e.alloc(1024); out = e.alloc(64)
        e.write(job, bytes(1024)); e.write(out, bytes(64)); e.write(job + 8, struct.pack('<I', 1)); e.write(job + 592, struct.pack('<Q', out))
        for i, (at, size) in enumerate(self.files): e.write(job + 16 + 64 * i + 48, struct.pack('<QI', at, size))
        e.write(job + 604, struct.pack('<7f', *sizes)); e.write(job + 652, struct.pack('<54f', *pairs))
        r = e.call(JOB, job)
        if not r.ok: sys.exit('the oracle stopped: ' + r.stop)
        box = self.u64(self.u64(out + 16) + 16); count = struct.unpack('<I', e.read(box + 8, 4))[0]
        names = [bytes(e.read(self.u64(self.u64(self.u64(box + 24) + 8 * i)), 32)).split(b'\0')[0].decode() for i in range(count)]
        mats = struct.unpack('<%df' % (16 * count), e.read(self.u64(box + 16), 64 * count))
        return names, [mats[16 * i:16 * i + 16] for i in range(count)], struct.unpack('<2f', e.read(out + 32, 8))[::-1]

    def rest(self):
        """Where the bones of the 27 pairs stand in resetFaceData.bin: pairs that change nothing."""
        b = self.e.read(*self.files[1]); text = lambda o: b[o:b.index(b'\0', o)].decode()
        at = {text(n): struct.unpack_from('<2f', b, m + 48) for n, m in (struct.unpack_from('<2I', b, 12 + 8 * i) for i in range(struct.unpack_from('<I', b, 4)[0]))}
        at['nose_l'], at['nose_r'] = ((side * 0.033255 / 2, at['bone_16'][1]) for side in (-1, 1))  # only a head's own values have them; the width that changes nothing
        out = [0.0] * 54
        for row, k in enumerate(self.order):
            if k >= 0: out[2 * k:2 * k + 2] = at[bytes(self.e.read(self.u64(ORDER + 32 * row - 16), 32)).split(b'\0')[0].decode()]
        return out


if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('exe'); p.add_argument('folder'); p.add_argument('out'); p.add_argument('--heads', type=int, default=200)
    p.add_argument('--seed', type=int, default=1); p.add_argument('--show', action='store_true'); a = p.parse_args()
    h = Head(a.exe, a.folder); r = random.Random(a.seed); rest = h.rest(); out = []
    for k in range(a.heads):
        wild = 0 if k == 0 else 0.0005 * (1 + k % 10)   # the first at rest, then from 1 mm to 5 mm
        sizes = [1.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0] if k == 0 else [r.uniform(0.9, 1.1), r.uniform(-1, 1), r.uniform(0.95, 1.06), r.uniform(-0.003, 0.003), r.uniform(-0.003, 0.003), r.uniform(0.8, 1.2), r.choice((0, r.uniform(0.8, 1.2)))]
        pairs = [x + r.gauss(0, wild) for x in rest]; names, mats, size = h.shape(pairs, sizes)
        if k == 0: out.append(struct.pack('<2I', a.heads, len(names)) + b''.join(n.encode().ljust(32, b'\0') for n in names))
        if a.show and k < 2:
            print(size)
            for n, m in zip(names, mats): print(n, ' '.join('%.4f' % x for x in m))
        out.append(struct.pack('<61f', *pairs, *sizes) + b''.join(struct.pack('<16f', *m) for m in mats) + struct.pack('<2f', *size))
    open(a.out, 'wb').write(b''.join(out)); print(a.heads, 'heads,', len(names), 'bones')
