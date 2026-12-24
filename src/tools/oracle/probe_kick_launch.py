#!/usr/bin/env python3
"""Can the oracle run the original kick launch (0x140874860)? It turns a kick (velocity m/s, spin in turns/s relative to the kick
direction) into the ball's first state. Checks its arithmetic against plain rules, and the shipped constants' forced-kick switch.
Defined inputs, by reading the code that uses them: the constant table 0x1437F4808 -> entry 4 -> +8 (0x141E5CA20), the frame rate
0x14351AE54 (0x141E532D0), the ball record's surface +10141 and its sample 1 (0x140A6CF70). sinf / cosf / acosf are this machine's.

usage: probe_kick_launch.py <exe> <constant_match.raw> <ucrtbase.img> [--kicks N] [--seed S]
"""
from __future__ import annotations

import math
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from spec_ball_motion import CONSTANTS, INERTIA, STATE, Ball, ball_section, f32  # noqa: E402

LAUNCH, ANGLE, TABLE, FRAME_RATE = 0x140874860, 0x14046F230, 0x1437F4808, 0x14351AE54
RECORD, SURFACE, SAMPLE_1 = 10576, 10141, 8 * (5 + 17)
CURVE, KICK_ANGLE, KICK_SPEED, ROLL, ROTATION_CUSTOM, SPEED_CUSTOM = 316, 320, 324, 652, 728, 729
TURN = 2 * math.pi


def main() -> None:
    exe, raw, library = sys.argv[1:4]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    r = random.Random(opt('--seed', 1))
    b = Ball(exe, library)
    e = b.e
    consts, _ = b.load(ball_section(open(raw, 'rb').read()))
    print('shipped: rotationCustom %d, speedCustom %d' % tuple(e.read(consts + ROTATION_CUSTOM, 2)))
    entry, table, holder = (e.synthetic(n, 0x100) for n in ('constant entry', 'constant table', 'constant holder'))
    e.define(entry + 8, struct.pack('<Q', consts), 'ball constants', 'read at 0x141E5CA20')
    e.define(table + 32, struct.pack('<Q', entry), 'entry 4', 'read at 0x141E5CA70')
    e.define(holder, struct.pack('<Q', table), 'table pointer', 'read at 0x141E5CA70')
    e.define(TABLE, struct.pack('<Q', holder), 'constant holder pointer', 'read at 0x140874860')
    e.define(FRAME_RATE, f32(60.0), 'frames per second', 'read at 0x141E532D0')
    ball = e.synthetic('ball record', RECORD)
    e.define(ball + SURFACE, b'\1', 'pitch surface', 'read at 0x140874860')
    e.define(ball + SAMPLE_1, f32(*[0.0] * 9, 1.0), 'sample 1', 'read at 0x140874860')
    args = e.synthetic('kick', 0x100)
    out = e.synthetic('launch state', 0x200)

    def launch(pos, vel, spin) -> list[float]:
        e.define(args, f32(*pos, 0, *vel, 0, *spin), 'kick', 'arguments 4 to 6')
        res = e.call(LAUNCH, out, 0, ball, args, args + 16, args + 32, 1, max_insns=100_000)
        assert res.ok, res.stop
        s = struct.unpack('<9f', e.read(out, 36))
        return [*s[:6], *(c / INERTIA for c in s[6:])]  # the state holds angular momentum

    worst_v = worst_w = worst_a = 0.0
    n = opt('--kicks', 2000)
    for _ in range(n):
        speed, yaw, pitch = r.uniform(1, 40), r.uniform(-math.pi, math.pi), r.uniform(-0.2, 1.3)
        vel = (speed * math.cos(pitch) * math.sin(yaw), speed * math.sin(pitch), speed * math.cos(pitch) * math.cos(yaw))
        spin = [r.uniform(-10, 10) for _ in range(3)]
        got = launch((1.0, 0.2, 3.0), vel, spin)
        # expected: velocity kept; spin turned from the kick's frame into the pitch's, second and third component negated. The turn uses
        # the game's own angle (0x14046F230), whose arctangent is an approximation.
        e.define(args + 64, f32(*vel), 'direction', 'argument 1 of 0x14046F230')
        assert e.call(ANGLE, args + 64, out + 0x100, max_insns=1000).ok
        yaw, true_yaw = math.radians(struct.unpack('<f', e.read(out + 0x100, 4))[0]), yaw
        worst_a = max(worst_a, abs(math.remainder(yaw - true_yaw, TURN)))
        x, y, z = (TURN * spin[0], -TURN * spin[1], -TURN * spin[2])
        want = (math.sin(yaw) * z + math.cos(yaw) * x, y, math.cos(yaw) * z - math.sin(yaw) * x)
        worst_v = max(worst_v, *(abs(a - w) for a, w in zip(got[3:6], vel)))
        worst_w = max(worst_w, *(abs(a - w) for a, w in zip(got[6:9], want)))
    print('%d kicks: largest velocity error %.2g m/s, largest spin error %.2g rad/s against the plain rule' % (n, worst_v, worst_w))
    print("largest error of the game's own direction angle: %.3f deg" % math.degrees(worst_a))

    e.write(consts + ROTATION_CUSTOM, b'\1\1')
    e.write(consts + KICK_SPEED, f32(90.0))
    e.write(consts + KICK_ANGLE, f32(20.0))
    e.write(consts + CURVE, f32(3.0))
    e.write(consts + ROLL, f32(-2.0))
    forced = [launch((0, 0.2, 0), v, (r.uniform(-9, 9), 1, 2)) for v in ((0, 1, 5), (0, 9, 30), (0, 0, 12))]
    same = all(f == forced[0] for f in forced)
    v = forced[0][3:6]
    print('forced kick 90 km/h, 20 deg: speed %.3f km/h, elevation %.3f deg, spin %s turns/s; three different kicks give one state: %s'
          % (3.6 * math.dist(v, (0, 0, 0)), math.degrees(math.atan2(v[1], v[2])), ['%.3f' % (w / TURN) for w in forced[0][6:9]], same))


if __name__ == '__main__': main()
