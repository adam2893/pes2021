#!/usr/bin/env python3
"""Spec: the original's own rules for the helper bones of a player (dsk_*), run in the emulation oracle on the real body.skl.

The program reads the skeleton itself (CharacterRig), builds its rules itself and walks them as in every frame. Only the poses of the animated
bones are ours. Writes the poses and the results for tests/engine/helper_bones_golden_test.cpp; the file holds material of the game and stays in
private-reference/. The file: u32 bones, u32 poses; for each pose and bone 12 floats in (scale, turn, place of the animated bones; of a helper bone only its
scale counts), 3 floats "grow", then 10 floats out (scale, turn, place).

usage: spec_helper_bones.py <PES2021.exe> <body.skl> <out file> [--poses N] [--seed S]
"""
from __future__ import annotations

import argparse
import math
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import TEB, Emu  # noqa: E402

RESOURCE, RIG, RULES, WALK, HASH = 0x1419E0CC0, 0x1419F0A70, 0x141A67980, 0x1419F25B0, 0x1403D5150
BONE = 192


def maths(e: Emu) -> None:
    """The C library's functions, as the nearest float to the exact result (the library is within one unit in the last place of it)."""
    from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1
    def get(r): return struct.unpack('<f', struct.pack('<I', e.mu.reg_read(r) & 0xffffffff))[0]
    def one(f):
        def run(emu):
            e.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', f(get(UC_X86_REG_XMM0))))[0])
        return run
    def two(f):
        def run(emu):
            e.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', f(get(UC_X86_REG_XMM0), get(UC_X86_REG_XMM1))))[0])
        return run
    unit = lambda f: lambda v: f(v) if -1 <= v <= 1 else math.nan
    e.import_handlers.update({'sinf': one(math.sin), 'cosf': one(math.cos), 'tanf': one(math.tan), 'asinf': one(unit(math.asin)), 'acosf': one(unit(math.acos)),
                              'atan2f': two(math.atan2), 'atanf': one(math.atan), 'sqrtf': one(math.sqrt), 'fmodf': two(math.fmod),
                              'fminf': two(min), 'fmaxf': two(max), 'fabsf': one(abs), 'floorf': one(math.floor)})


def thread(e: Emu) -> None:
    """One thread whose function statics are not initialised yet; the once-only guards of the C library as they work with one thread."""
    block = e.alloc(0x200)
    e.write(block + 0x84, struct.pack('<i', -2**31))
    slots = e.alloc(8); e.write(slots, struct.pack('<Q', block))
    e.define(0x1437067A0, bytes(4), 'TLS index of the module', 'set by the loader; the one slot leads to our block')
    e.define(TEB + 0x58, struct.pack('<Q', slots), 'TLS pointer of the thread', 'set by the loader')
    e.replace(0x14159F8B0, lambda e: e.write(e.reg('rcx'), struct.pack('<i', -1)))
    e.replace(0x14159F850, lambda e: e.write(e.reg('rcx'), struct.pack('<i', -2**31 + 1)))
    e.replace(0x14159F6C0, lambda e: e.reg('rax', 0))  # atexit


class Body:
    def __init__(self, exe: str, skl: bytes) -> None:
        e = self.e = Emu(exe, footprint=False)
        e.replace_allocator(); maths(e); thread(e)
        self.names = self.names_of(skl)
        self.names_as_themselves()
        file = e.synthetic('body.skl', len(skl)); e.write(file, skl); e.unknown.remove_range(file, file + len(skl))
        at = lambda: e.alloc(16)
        res, rig = at(), at()
        self.run(RESOURCE, res, file, len(skl))
        self.run(RIG, rig, res)
        self.rig = self.u64(rig)
        e.define(0x1437CDC10, bytes(0x120), 'constants of the rules', 'zero at program start; the rules and the start-up function below fill them')
        self.run(0x140213180)
        box = at(); e.write(box, struct.pack('<Q', self.rig)); e.write(self.rig + 8, struct.pack('<I', 1000))
        self.run(RULES, box)
        self.bones, self.count = self.u64(self.rig + 40), self.u64(self.rig + 48)

    def names_as_themselves(self) -> None:
        """The program keeps each name once, in a pool its start-up makes. Here a name is an object of our own; its number is from the program's own function."""
        e, known = self.e, {}
        def made(text: int, number: int) -> int:
            o = e.alloc(32); e.write(o, struct.pack('<QQiI', text, number, 1, 1)); return o
        for n in self.names:
            t = e.alloc(len(n) + 1); e.write(t, n.encode() + b'\0')
            known[n] = self.run(HASH, t).rax & 0xffffffff
        text = lambda at: e.read(at, 64).split(b'\0')[0].decode()
        def number(emu):  # an object for the name that the caller then asks for its number (+16)
            o = e.alloc(32); e.write(o, struct.pack('<QQQ', e.reg('rdx'), 0, known[text(e.reg('rdx'))])); e.write(e.reg('rcx'), struct.pack('<Q', o)); e.reg('rax', e.reg('rcx'))
        e.replace(0x141B32D50, lambda _: e.reg('rax', made(e.reg('rcx'), 0)))
        e.replace(0x141B34820, lambda _: e.reg('rax', e.reg('rdx')))
        e.replace(0x141B34480, lambda _: None)
        e.replace(0x141B33670, lambda _, box=e.alloc(16): (e.write(box, struct.pack('<Q', made(0, 0))), e.reg('rax', box)))
        e.replace(0x1403D2240, number)
        e.replace(0x1403D25A0, lambda _: None)
        self.known = known

    def run(self, va, *a):
        r = self.e.call(va, *a)
        if not r.ok: sys.exit('the oracle stopped in %#x: %s' % (va, r.stop))
        return r

    def u64(self, va): return struct.unpack('<Q', self.e.read(va, 8))[0]

    @staticmethod
    def names_of(b: bytes) -> list[str]:
        rows, n, size, text = struct.unpack_from('<4I', b)
        return [b[o:b.index(b'\0', o)].decode() for o in (struct.unpack_from('<i', b, rows + size * i)[0] for i in range(n))]


    def rules(self):
        at, end = self.u64(self.rig + 184), self.u64(self.rig + 192)
        return [(struct.unpack('<i', self.e.read(x, 4))[0], self.u64(x + 8)) for x in range(at, end, 16)]

    def table(self) -> None:
        """The rules in the order the program walks them: layer, class, own bone, parent, what it keeps."""
        self.run(WALK, self.rig)  # binds them to the bones
        owners = {o: self.u64(o + 88) for _, o in self.rules()}
        for layer, o in self.rules():
            v = self.u64(o); kind = self.e.read(self.u64(v - 8) + 12, 4); name = self.e.read(0x140000000 + struct.unpack('<I', kind)[0] + 16, 60).split(b'\0')[0].decode()
            bone = lambda p: self.names[(p - self.bones) // BONE] if self.bones <= p < self.bones + BONE * self.count else None
            size = self.e._sizes.get(o, 0); keep = []
            for x in range(120, size, 4):
                w = struct.unpack('<I', self.e.read(o + x, 4))[0]
                q = self.u64(o + x) if x % 8 == 0 else 0
                if q in owners: keep.append('+%d=rule(%s)' % (x, bone(owners[q])))
                elif bone(q): keep.append('+%d=%s' % (x, bone(q)))
                elif w and not (x % 8 == 4 and (bone(self.u64(o + x - 4)) or self.u64(o + x - 4) in owners)): f = struct.unpack('<f', struct.pack('<I', w))[0]; keep.append('+%d=%s' % (x, '%.6g' % f if 1e-6 < abs(f) < 1e6 else hex(w)))
            print(layer, name.replace('.?AV', '').split('@')[0].replace('Constraint', ''), bone(self.u64(o + 88)), bone(self.u64(o + 96)), *keep)

    def rest(self, i): return struct.unpack('<12f', self.e.read(self.bones + BONE * i + 64, 48))    # scale, turn, place; each of four
    def parent(self, i):
        p = self.u64(self.bones + BONE * i + 32)
        return (p - self.bones) // BONE if p else -1
    def world(self, i): return struct.unpack('<12f', self.e.read(self.u64(self.bones + BONE * i + 24), 48))
    def put(self, i, t): self.e.write(self.u64(self.bones + BONE * i + 24), struct.pack('<12f', *t))


def turn(axis_angle):
    a = math.sqrt(sum(x * x for x in axis_angle))
    return (0, 0, 0, 1) if a < 1e-9 else tuple(x / a * math.sin(a / 2) for x in axis_angle) + (math.cos(a / 2),)
def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by + ay * bw + az * bx - ax * bz, aw * bz + az * bw + ax * by - ay * bx, aw * bw - ax * bx - ay * by - az * bz)
def conj(q): return (-q[0], -q[1], -q[2], q[3])
def rotate(q, v): return qmul(qmul(q, (*v, 0)), conj(q))[:3]


def helper(n): return n.startswith(('dsk', 'pos', 'tip')) and n != 'dsk_hip'


def pose(b: Body, r: random.Random, size: float, build: float):
    """Every animated bone turned at random against its parent, the whole man somewhere near the middle; scales about 1 as a body build gives them."""
    parents = {'sk_belly': 'dsk_hip', 'sk_thigh_l': 'dsk_hip', 'sk_thigh_r': 'dsk_hip'}
    at, scale, grow = {}, {}, {}
    for i, n in enumerate(b.names):
        scale[i] = tuple(1 + r.uniform(-build, build) for _ in range(3)); grow[i] = tuple(1 + r.uniform(-build, build) / 2 for _ in range(3))
    todo = [i for i, n in enumerate(b.names) if not helper(n)]
    while todo:
        i = todo.pop(0); n = b.names[i]; rest = b.rest(i); p = b.names.index(parents[n]) if n in parents else b.parent(i)
        if p >= 0 and helper(b.names[p]): p = -1
        if p >= 0 and p not in at: todo.append(i); continue
        q, c = rest[4:8], rest[8:11]; t = turn([r.gauss(0, size) for _ in range(3)])
        if p >= 0:
            pr, (pq, pc) = b.rest(p), at[p]
            lq, lc = qmul(conj(pr[4:8]), q), rotate(conj(pr[4:8]), [c[k] - pr[8 + k] for k in range(3)])
            at[i] = (qmul(qmul(pq, lq), t), tuple(x + y for x, y in zip(rotate(pq, [lc[k] * scale[p][k] for k in range(3)]), pc)))
        else: at[i] = (qmul(q, t), tuple(x + r.gauss(0, size) for x in c))
    return at, scale, grow


def walk(b: Body, at, scale, grow):
    for i in range(b.count):
        b.e.write(b.bones + BONE * i + 40, struct.pack('<3f', *grow[i]))
        q, c = at.get(i, (b.rest(i)[4:8], b.rest(i)[8:11])); b.put(i, (*scale[i], 0, *q, *c, 0))
    b.e.write(b.rig + 208, b'\1')  # the rules take the bone's own scale when they are bound
    b.run(WALK, b.rig)
    return [b.world(i) for i in range(b.count)]


def write(b: Body, path: str, poses: int, seed: int) -> None:
    r = random.Random(seed); out = [struct.pack('<2I', b.count, poses)]; first = []
    for k in range(poses):
        # the first at rest, then from small movements to wild ones, half of them with a body build
        one = pose(b, r, 0 if k == 0 else 0.15 + 0.85 * (k % 10) / 9, 0 if k % 2 == 0 else 0.08); got = walk(b, *one); at, scale, grow = one
        if k < 5: first.append((one, got))
        for i in range(b.count):
            q, c = at.get(i, (b.rest(i)[4:8], b.rest(i)[8:11])); w = got[i]
            out.append(struct.pack('<25f', *scale[i], 0, *q, *c, 0, *grow[i], *w[:3], *w[4:8], *w[8:11]))
    worst = max(abs(x - y) for one, got in first for u, v in zip(got, walk(b, *one)) for x, y in zip(u, v))
    print('the first poses again after all others: largest difference', worst)
    with open(path, 'wb') as f: f.write(b''.join(out))


def capture(b: Body, path: str) -> None:
    """The men of a captured picture (a list of {bone: matrix}): their animated bones in, every other bone compared."""
    import json
    import numpy as np
    def turn_of(r):
        w = math.sqrt(max(0, 1 + r[0, 0] + r[1, 1] + r[2, 2])) / 2
        if w > 0.1: return ((r[2, 1] - r[1, 2]) / 4 / w, (r[0, 2] - r[2, 0]) / 4 / w, (r[1, 0] - r[0, 1]) / 4 / w, w)
        k, v = np.linalg.eigh((r + r.T) / 2); x = v[:, 2]; s = np.array([r[2, 1] - r[1, 2], r[0, 2] - r[2, 0], r[1, 0] - r[0, 1]]) @ x
        a = math.acos(max(-1, min(1, (np.trace(r) - 1) / 2))) * (1 if s >= 0 else -1); return (*(x * math.sin(a / 2)), math.cos(a / 2))
    def matrix(t):
        x, y, z, w = t[4:8]; n = x * x + y * y + z * z + w * w; x, y, z, w = (v / math.sqrt(n) for v in (x, y, z, w))
        r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
        m = np.eye(4); m[:3, :3] = r * np.array(t[:3]); m[:3, 3] = t[8:11]; return m
    for man in json.load(open(path)):
        known = {n: np.vstack([np.array(m), [0, 0, 0, 1]]) for n, m in man['bones'].items()}
        for i, n in enumerate(b.names):
            m = known.get(n)
            b.e.write(b.bones + BONE * i + 40, struct.pack('<3f', *man['grow'].get(n, (1, 1, 1))))
            if m is None or (n.startswith('dsk') and n != 'dsk_hip'): b.put(i, (*man['scale'].get(n, (1, 1, 1)), 0, *b.rest(i)[4:])); continue
            w = m @ matrix(b.rest(i)); s = np.linalg.norm(w[:3, :3], axis=0)
            b.put(i, (*s, 0, *turn_of(w[:3, :3] / s), *w[:3, 3], 0))
        b.e.write(b.rig + 208, b'\1')  # the rules take the bone's own scale when they are bound
        b.run(WALK, b.rig)
        row = []
        for i, n in enumerate(b.names):
            if n in known and n.startswith('dsk') and n != 'dsk_hip':
                m = matrix(b.world(i)) @ np.linalg.inv(matrix(b.rest(i))); at = matrix(b.rest(i))[:3, 3]
                row.append((n, np.abs(m[:3, :3] - known[n][:3, :3]).max(), np.abs((m - known[n])[:3] @ np.array([*at, 1])).max()))
        print('man with', len(known), 'animated', sorted(n for n in known if not n.startswith('dsk')), 'dsk_hip' in known)
        print('   ', ' '.join('%s:%.4f/%.4f' % (n[4:], x, y) for n, x, y in row))


if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('exe'); p.add_argument('skl'); p.add_argument('out'); p.add_argument('--poses', type=int, default=200)
    p.add_argument('--seed', type=int, default=1); p.add_argument('--table', action='store_true'); p.add_argument('--capture'); a = p.parse_args()
    b = Body(a.exe, open(a.skl, 'rb').read())
    print(b.count, 'bones, parents of helpers:', sum(b.parent(i) >= 0 for i, n in enumerate(b.names) if n.startswith('dsk')))
    if a.table: b.table()
    if a.capture: capture(b, a.capture)
    if not a.table and not a.capture: write(b, a.out, a.poses, a.seed)
