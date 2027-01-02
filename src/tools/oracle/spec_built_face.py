#!/usr/bin/env python3
"""Spec: the face of a player who has no model of his own, as the original builds it, run in the emulation oracle on the real files.

The program's own code turns the player's row of PlayerAppearance.bin into 76 values (0x141ADA240), which
the constructor of its job (0x14198ED30) keeps within their limits (0x1419DA900), and the job (0x141991260) moves the 1,600 points of the
common face: it mixes the skin's shape and seven parts, sets the bones of the skull, lets them move the points and makes the normals new. Ours are only the
buffer of the points (read, write, lock) and the choice of the files, read in 0x141AD9220 and 0x14198ED30. Writes what tests/engine/built_face_unit_test.cpp
compares with; the file holds material of the game and stays in private-reference/. The file: u32 players, u32 points, the points before (10 floats: place,
normal, tangent); for each player his row (60 bytes), 76 values (float) and whether they are set (76 bytes), then lift and scale (2 floats), the eyes
(3 times 4 floats: left, right, size), the mouth's way (4 floats), the turns of the open lids (4 floats), the ways of the nine bones of the lips (3 floats
each) and the points after.

usage: spec_built_face.py <PES2021.exe> <folder montage> <PlayerAppearance.bin> <out file> [--players N]
"""
from __future__ import annotations

import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from spec_built_head import Head  # noqa: E402
from unicorn.x86_const import UC_X86_REG_XMM1  # noqa: E402

VALUES, LIMITS, NEW_VALUES, JOB, MODEL = 0x141ADA240, 0x1419DA900, 0x1419DA3A0, 0x141991260, 0x1419CD610
GET, GET_COMMON, SET, LOCK, UNLOCK, DIRTY = 0x1423C8740, 0x1423C8290, 0x1423C8920, 0x1423C88B0, 0x1423C8190, 0x1423C8AE0
# Tables that the program copies from its constants at their first use: its once-only mark, then place and source of each row (of 16 bytes).
ONCE = {0x1437CB9B0: {0x1437CB910: 0x142A941D0, 0x1437CB950: 0x142A94220, 0x1437CB970: 0x142A941F0, 0x1437CB920: 0x142A94200, 0x1437CB9A0: 0x142A94210,
                      0x1437CB930: 0x142A94230, 0x1437CB940: 0x142A94240, 0x1437CB960: 0x142A941E0, 0x1437CB980: 0x142A94230, 0x1437CB990: 0x142A94240},
        0x1437CB500: {0x1437CB4F0: 0x142A8BA00, 0x1437CB510: 0x142A8B9E0, 0x1437CB520: 0x142A8B9F0, 0x1437CB530: 0x142A8B9C0, 0x1437CB540: 0x142A8B9A0,
                      0x1437CB550: 0x142A8B980, 0x1437CB560: 0x142A8B9D0, 0x1437CB570: 0x142A8B9B0, 0x1437CB580: 0x142A8B990, 0x1437CB590: 0x142A8B920,
                      0x1437CB5A0: 0x142A8B8E0, 0x1437CB5B0: 0x142A8B910, 0x1437CB5C0: 0x142A8B960, 0x1437CB5D0: 0x142A8B940, 0x1437CB5E0: 0x142A8B900,
                      0x1437CB5F0: 0x142A8B950, 0x1437CB600: 0x142A8B930, 0x1437CB610: 0x142A8B8F0}}


def files_of(row: bytes) -> list[str]:
    w = struct.unpack('<15I', row)[1:]
    colour, kind, up, low = w[8] >> 8 & 7, w[8] >> 11 & 31, w[8] >> 27, w[9] & 15
    cheek, nose, lip, under, chin = w[8] >> 24 & 7, w[10] & 63, w[10] >> 8 & 7, w[10] >> 11 & 7, w[9] >> 21 & 7
    part = lambda n, k: 'FaceParts%s%s.bin' % (n, '%02d' % k if k >= 0 else 'XX')
    return ['skull.bin', 'resetFaceData.bin', 'parts.bin', 'Skin_%d_%02d.bin' % (colour or 1, kind), part('EyelidU', up + 1), part('EyelidL', low + 1),
            part('Cheek', -1 if cheek in (0,) or cheek > 4 else 0 if cheek < 4 else 1), part('Nose', nose if 0 < nose < 8 else -1), part('MouthU', lip - 1), part('MouthB', under - 1),
            part('UnderChin', chin - 1), 'facebonepoint.bin']


class Face(Head):
    def __init__(self, exe: str, folder: str) -> None:
        super().__init__(exe, folder); e = self.e; self.folder, self.kept = folder, {}
        b = open(os.path.join(folder, 'facial.points'), 'rb').read(); self.before = [list(struct.unpack_from('<10f', b, 40 * i)) for i in range(len(b) // 40)]
        for a in (LOCK, UNLOCK, DIRTY, 0x14198BF30): e.replace(a, lambda _: None)
        self.lips = []  # the program keeps them in a growing list: the name's hash, then at +16 how far the bone goes
        e.replace(0x141993D30, lambda _: self.lips.append(e.read(self.u64(e.reg('rdx')) + 16, 12)))
        for mark, rows in ONCE.items():
            e.define(mark, bytes(4), 'once-only mark', 'zero: its table is filled below')
            for to, source in rows.items(): e.define(to, e.read(source, 16), 'table of the face', 'as the once-only part of the function copies it')
        place = {0: (0, 3, 1.0), 3: (3, 3, 0.0), 4: (6, 4, None)}
        def get(points):
            k = place.get(e.reg('r9')); i = e.reg('r8') & 0xffffffff
            if k is None: return e.reg('rax', 0)
            v = points[i][k[0]:k[0] + k[1]]; e.write(e.reg('rdx'), struct.pack('<4f', *(v if k[1] == 4 else v + [k[2]]))); e.reg('rax', 1)
        def put(_):
            k = place[e.reg('r9')]; i = e.reg('r8') & 0xffffffff
            self.points[i][k[0]:k[0] + k[1]] = struct.unpack('<4f', e.read(e.reg('rdx'), 16))[:k[1]]; e.reg('rax', 1)
        e.replace(GET, lambda _: get(self.points)); e.replace(GET_COMMON, lambda _: get(self.before));  # the second reads the model of all faces
        e.replace(SET, put)

    def file(self, name):
        if name not in self.kept:
            b = open(os.path.join(self.folder, name), 'rb').read(); at = self.e.synthetic(name, len(b)); self.e.write(at, b); self.e.unknown.remove_range(at, at + len(b)); self.kept[name] = at, len(b)
        return self.kept[name]

    def build(self, row: bytes) -> bytes:
        e = self.e; zero = lambda n: (lambda a: (e.write(a, bytes(n)), a)[1])(e.alloc(n))
        def run(f, *a):
            r = e.call(f, *a)
            if not r.ok: sys.exit('the oracle stopped in %#x: %s' % (f, r.stop))
        at = zero(64); e.write(at, row[4:] + bytes(8)); values = zero(24); run(NEW_VALUES, values); run(VALUES, values, at); e.mu.reg_write(UC_X86_REG_XMM1, 0); run(LIMITS, values)
        box = self.u64(values + 16); v = e.read(self.u64(box + 8), 608)
        self.points = [list(p) for p in self.before]; mesh = zero(1024); e.write(mesh + 8, struct.pack('<I', 1000)); e.write(mesh + 696, struct.pack('<I', len(self.points)))
        self.lips = []; out, files, turn, model = zero(256), zero(1024), zero(64), zero(64); e.write(out, struct.pack('<2Q', mesh, mesh)); e.write(turn, struct.pack('<16f', *(float(i % 5 == 0) for i in range(16))))
        for i, n in enumerate(files_of(row)): e.write(files + 64 * i + 48, struct.pack('<QI', *self.file(n)))
        run(MODEL, model); run(JOB, out, 0, files, 0, values, 0, 0, turn, model)
        if len(self.lips) != 9: sys.exit('%d bones of the lips instead of nine' % len(self.lips))
        return (row + b''.join(v[8 * i:8 * i + 4] for i in range(76)) + bytes(v[8 * i + 4] for i in range(76)) + e.read(box + 0x14, 8) + e.read(out + 96, 80) + b''.join(self.lips)
                + b''.join(struct.pack('<10f', *p) for p in self.points))


if __name__ == '__main__':
    p = argparse.ArgumentParser(); [p.add_argument(n) for n in ('exe', 'folder', 'appearance', 'out')]; p.add_argument('--players', type=int, default=20); a = p.parse_args()
    f = Face(a.exe, a.folder); b = open(a.appearance, 'rb').read(); n = len(b) // 60; out = []
    for i in range(0, n, max(1, n // a.players)):
        out.append(f.build(b[60 * i:60 * i + 60]))
    far = [max(sum((x - y) ** 2 for x, y in zip(p[:3], q[:3])) ** .5 for p, q in zip(f.points, f.before))]
    open(a.out, 'wb').write(struct.pack('<2I', len(out), len(f.before)) + b''.join(struct.pack('<10f', *p) for p in f.before) + b''.join(out)); print(len(out), 'players; the last one moved up to %.1f mm' % (1000 * far[0]))
