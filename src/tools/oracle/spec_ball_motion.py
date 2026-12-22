#!/usr/bin/env python3
"""Spec: the ball between two contacts. Runs the original integrator (0x140876360), simulation loop (0x140873EE0) and constants loader
(0x141E73720) under emulation and records their results for tests/game/ball_motion_replay_test.cpp, which compares the port with them.
Criteria: docs/me/poc-ball-criteria.md. Defined inputs, by reading the code that uses them: the registry pointer 0x1436F3DC8 -> +0x2C0
match environment -> u16 +26 match mode. The state holds angular momentum; the ball's inertia and its inverse (0x14349F740, 0x14349F780)
are 1.0 in the file and are set by the start-up initializer 0x140875F20, which runs here first. A running game holds the same values.
sqrtf, sinf and cosf run the bytes of the Windows library the game uses (winmaths.py).

usage: spec_ball_motion.py <exe> <constant_match.raw> <ucrtbase.img> <out.bin> [--steps N] [--launches N] [--seed S]
"""
from __future__ import annotations

import math
import os
import random
import struct
import sys

from capstone import CS_ARCH_X86, CS_MODE_64, Cs

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from winmaths import WindowsMaths  # noqa: E402
from unicorn import UC_HOOK_BLOCK, UC_HOOK_CODE  # noqa: E402
from unicorn.x86_const import UC_X86_REG_MXCSR, UC_X86_REG_XMM0  # noqa: E402

STEP, AIR, LOOP, LOADER, SET_INERTIA = 0x140876360, 0x140874470, 0x140873EE0, 0x141E73720, 0x140875F20
INERTIA = struct.unpack('<f', struct.pack('<I', 0x3B05277E))[0]
CODE = {'step': (STEP, 0x140877490), 'air': (AIR, 0x1408747EF)}
REGISTRY, ENV_SLOT, ENV_MODE = 0x1436F3DC8, 0x2C0, 26
STATE, USED, CONSTANTS = 268, 140, 740
BALL_SECTION = b'ball.o'
FRICTION_RATES = (0x6C, 0x70, 0x74)  # above 1 the ball gains speed at every contact, without limit
INTEGERS = (0x1C, 0x84, 0xC8)  # percentage, grounder probability per surface, pitch condition
DRAG_SPEEDS = (0x64, 0x68)  # with the upper one above twice the lower one, drag turns negative and the ball gains speed in the air
RADIUS = struct.unpack('<f', struct.pack('<f', 0.10868593))[0]

f32 = lambda *v: struct.pack('<%df' % len(v), *v)
bits = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]


def ball_section(raw: bytes) -> bytes:
    """constant_match: (length, name offset, data offset) triples; the data of entry i starts where entry i-1's offset says."""
    table = [struct.unpack_from('<III', raw, 12 * i) for i in range(len(raw) // 12)]
    for i, (n, name, end) in enumerate(table):
        if 0 < name < len(raw) and raw[name:name + len(BALL_SECTION) + 1] == BALL_SECTION + b'\0' and end >= n: return raw[end - n:end]
    sys.exit('no ball.o section')


def vary(section: bytes, r: random.Random) -> bytes:
    """The shipped section with every number scaled on its own, so a value read from the wrong place changes the result."""
    b = bytearray(section)
    for at in range(0, 0x104, 4):
        w = struct.unpack_from('<I', b, at)[0]
        if at == 0xF0: continue
        spots = [w + 4 * k for k in range(6)] if 0x104 <= w < len(b) else [at]
        for s in spots:
            if at in INTEGERS: struct.pack_into('<I', b, s, r.randint(1, 9))
            else:
                v = struct.unpack_from('<f', b, s)[0]
                scale = r.uniform(*(0.9, 1.0) if at in FRICTION_RATES else (0.95, 1.05) if at in DRAG_SPEEDS else (0.75, 1.25))
                struct.pack_into('<f', b, s, v * scale if v else r.choice((0.0, r.uniform(0.0, 8.0))))
    return bytes(b)


def state(pos, vel, spin, surface=1, no_spin=False, timer=0.0, table=None, quat=(0.0, 0.0, 0.0, 1.0)) -> bytes:
    """spin and table in rad/s; the state keeps them as angular momentum"""
    table = table or [(0.0, 0.0, 0.0)] * 6
    momentum = lambda v: f32(*(c * INERTIA for c in v))
    b = f32(*pos) + f32(*vel) + momentum(spin) + bytes(4) + f32(timer) + b''.join(momentum(t) for t in table)
    b += struct.pack('<B3xI', no_spin, surface) + f32(*quat)
    assert len(b) == USED
    return b + bytes(STATE - USED)


def random_state(r: random.Random, kind: str) -> bytes:
    u = r.uniform
    surface = r.choice((0, 1, 2, 3, 4, 5, 6, 0xFFFFFFFF))
    spin = r.choice(((0.0, 0.0, 0.0), (u(-70, 70), u(-70, 70), u(-70, 70)), (u(-3, 3), u(-3, 3), u(-3, 3)), (u(-70, 70), 0.0, 0.0)))
    speed = r.choice((u(0, 3), u(2, 12), u(8, 42)))
    a = u(-math.pi, math.pi)
    x, z = r.choice((u(-58, 58), u(-66, 66), 0.005 * r.randint(-9000, 9000))), r.choice((u(-38, 38), u(-46, 46)))
    vx, vz = speed * math.cos(a), speed * math.sin(a)
    q = [r.gauss(0, 1) for _ in range(4)]
    n = math.sqrt(sum(c * c for c in q)); q = [c / n for c in q]
    if kind == 'flight': y, vy = u(0.5, 12), u(-15, 20)
    elif kind == 'bounce': y, vy = RADIUS + u(0, 0.05), r.choice((u(-25, -3), u(-6, 0), u(-1, 0)))
    elif kind == 'flat': y, vy = RADIUS + u(0, 0.004), r.choice((0.0, u(-0.6, 0)))
    elif kind == 'roll': y, vy = RADIUS, r.choice((0.0, 0.0, u(-0.2, 0.1)))
    elif kind == 'rest': return state((x, RADIUS, z), (0.0, 0.0, 0.0), r.choice(((0.0, 0.0, 0.0), (0.0, u(-1, 1), 0.0))), surface, quat=q)
    elif kind == 'low': y, vy = u(-2.6, -2.3), u(-9, 0)
    no_spin = r.random() < 0.25
    table = [(u(-20, 20), u(-20, 20), u(-20, 20)) for _ in range(6)]
    return state((x, y, z), (vx, vy, vz), spin, surface, no_spin, r.choice((0.0, u(0, 2.4), u(2.4, 30), u(-3, 0))), table,
                 r.choice((q, q, (0.0, 0.0, 0.0, 0.0))))


class Ball:
    def __init__(self, exe: str, library: str) -> None:
        self.e = e = Emu(exe, footprint=False)
        WindowsMaths(library).install(e)
        assert e.call(SET_INERTIA).ok and e.read(0x14349F740, 4) == struct.pack('<I', 0x3B05277E)
        registry = e.synthetic('match registry', 0x400)
        self.env = e.synthetic('match environment', 0x100)
        e.define(REGISTRY, struct.pack('<Q', registry), 'registry pointer', 'read at 0x140876798')
        e.define(registry + ENV_SLOT, struct.pack('<Q', self.env), 'environment pointer', 'read at 0x14087679f')
        e.define(self.env + ENV_MODE, struct.pack('<H', 0), 'match mode', 'compared with 10 in 0x140876360')
        self.s, self.out, self.observers = e.alloc(STATE + 16), e.alloc(STATE + 16), e.alloc(96)

    def load(self, section: bytes) -> tuple[int, bytes]:
        p, d = self.e.alloc(len(section)), self.e.alloc(8 + CONSTANTS)
        self.e.write(p, section)
        r = self.e.call(LOADER, d, p)
        assert r.ok and r.rax & 0xFF == 1, r.stop
        return d + 8, self.e.read(d + 8, CONSTANTS)

    def mode(self, edge: bool) -> None: self.e.write(self.env + ENV_MODE, struct.pack('<H', 10 if edge else 0))

    def step(self, s: bytes, consts: int, dt: float, simplified: bool, rotate: bool, first: bool, edge: bool) -> bytes:
        self.mode(edge)
        self.e.write(self.s, s)
        self.e.mu.reg_write(UC_X86_REG_XMM0, bits(dt))
        r = self.e.call(STEP, 0, simplified, rotate, self.s, consts, first, max_insns=100_000)
        assert r.ok, r.stop
        o = self.e.read(self.s, STATE)
        assert o[USED:] == s[USED:], 'the step wrote beyond the known state'
        return o[:USED]


def instructions(exe: str) -> dict[int, int]:
    e, md, out = Emu(exe, footprint=False), Cs(CS_ARCH_X86, CS_MODE_64), {}
    for lo, hi in CODE.values():
        for i in md.disasm(e.read(lo, hi - lo), lo): out[i.address] = i.size
    return out


def main() -> None:
    exe, raw, library, path = sys.argv[1:5]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    r = random.Random(opt('--seed', 1))
    b = Ball(exe, library)
    mu = b.e.mu
    section = ball_section(open(raw, 'rb').read())
    # The last set has a friction curve from -1 to 0 km/h on every surface: a ball without horizontal speed then sits exactly on a corner
    # of the curve, the only way into the block at 0x140876943.
    corner = bytearray(section)
    for field, v in ((0x7C, 0.0), (0x80, -1.0)):
        struct.pack_into('<6f', corner, struct.unpack_from('<I', corner, field)[0], *[v] * 6)
    sections = [section] + [vary(section, r) for _ in range(5)] + [bytes(corner)]
    loaded = [b.load(s) for s in sections]
    out = bytearray(b'BALLORC1' + struct.pack('<I', len(sections)))
    for s, (_, c) in zip(sections, loaded): out += struct.pack('<I', len(s)) + s + c

    seen: set[tuple[int, int]] = set()
    hooks = [mu.hook_add(UC_HOOK_BLOCK, lambda uc, a, n, ud: seen.add((a, n)), begin=lo, end=hi - 1) for lo, hi in CODE.values()]
    kinds = ('flight', 'bounce', 'flat', 'roll', 'rest', 'low')
    n = opt('--steps', 12000)
    out += struct.pack('<I', n)
    flushed = 0
    for i in range(n):
        kind = kinds[i % len(kinds)]
        s, k = random_state(r, kind), r.randrange(len(sections))
        if k == len(sections) - 1 and kind == 'bounce': s = s[:12] + f32(0.0) + s[16:20] + f32(0.0) + s[24:]
        dt = r.choice((1 / 60, 1 / 60, 1 / 30, 1 / 120, 1 / 64, -1 / 60, r.uniform(0.002, 0.05)))
        flags = (r.random() < 0.15, r.random() < 0.9, r.random() < 0.15, kind == 'low' or r.random() < 0.1)
        o = b.step(s, loaded[k][0], dt, *flags)
        if i % 4 == 0:  # the same step with denormals flushed (FTZ and DAZ): does the float mode matter on these states?
            mu.reg_write(UC_X86_REG_MXCSR, 0x9FC0)
            flushed += b.step(s, loaded[k][0], dt, *flags) != o
            mu.reg_write(UC_X86_REG_MXCSR, 0x1F80)
        out += struct.pack('<I4Bf', k, *flags, dt) + s[:USED] + o
    for h in hooks: mu.hook_del(h)

    # whole trajectories through the original loop; its own state after every step is read at the instruction behind the call
    m, steps = opt('--launches', 240), 250
    trace: list[bytes] = []
    after = next(a + 5 for a in range(LOOP, LOOP + 0x400) if b.e.read(a, 1) == b'\xe8'
                 and a + 5 + struct.unpack('<i', b.e.read(a + 1, 4))[0] == STEP)
    mu.hook_add(UC_HOOK_CODE, lambda uc, a, z, ud: trace.append(bytes(uc.mem_read(b.out, USED))), begin=after, end=after)
    out += struct.pack('<II', m, steps)
    contacts = 0
    for i in range(m):
        k, rate, first, edge = i % len(sections), r.choice((60.0, 60.0, 30.0, 64.0)), r.random() < 0.7, i % 8 == 7
        s = random_state(r, ('flight', 'bounce', 'roll', 'flat')[i % 4])
        b.mode(edge)
        b.e.write(b.s, s)
        trace.clear()
        res = b.e.call(LOOP, b.observers, b.out, b.s, loaded[k][0], bits(rate), first, steps, max_insns=20_000_000)
        assert res.ok and len(trace) == steps and res.rax == b.out, (res.stop, len(trace))
        out += struct.pack('<I2B2xf', k, first, edge, rate) + s[:USED] + b''.join(trace)
        contacts += sum(1 for t in trace if t[4:8] == f32(RADIUS))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'wb').write(out)

    insns = instructions(exe)
    done = {a for a, z in seen for a in range(a, a + z) if a in insns}
    missed = sorted(set(insns) - done)
    runs = []
    for a in missed:
        if runs and runs[-1][1] == a: runs[-1][1] = a + insns[a]
        else: runs.append([a, a + insns[a]])
    print('constant sets %d; single steps %d; trajectories %d x %d (%d ground contacts)' % (len(sections), n, m, steps, contacts))
    print('steps that change when denormals are flushed: %d of %d' % (flushed, (n + 3) // 4))
    print('instructions reached: %d of %d; not reached: %s' % (len(done), len(insns), ', '.join('%x-%x' % tuple(x) for x in runs) or 'none'))
    print('wrote %s (%d bytes)' % (path, len(out)))


if __name__ == '__main__': main()
