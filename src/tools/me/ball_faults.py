#!/usr/bin/env python3
"""Can the ball replay test fail? Puts one deliberate fault at a time into a copy of ball_motion.cpp / ball_constants.cpp, builds the
replay test with it and expects a mismatch. Criterion P-5 of docs/me/poc-ball-criteria.md. The sources in the tree are never changed.

usage: ball_faults.py <cases.bin> <scratch directory>      (run from the repository root)
"""
from __future__ import annotations

import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

MOTION, DECODER = 'src/game/match/ball_motion.cpp', 'src/game/match/ball_constants.cpp'
TEST = 'tests/game/ball_motion_replay_test.cpp'
FAULTS = [
    ('none (must pass)', MOTION, '', ''),
    ('gravity off by one unit in the last place', MOTION, 'kGravity = 9.80665f', 'kGravity = 9.806651f'),
    ('drag sign', MOTION, 'c.air_resist_normal * -0.5f', 'c.air_resist_normal * 0.5f'),
    ('Magnus product regrouped', MOTION, 'magnus_speed * c.magnus_rate * kPi * kPi', 'magnus_speed * c.magnus_rate * (kPi * kPi)'),
    ('position uses the old velocity', MOTION, 'dt * ball.velocity.x + p.x', 'dt * v.x + p.x'),
    ('rolling limit 8 -> 9 km/h', MOTION, 'kRollingSpeed = 2.2222223f', 'kRollingSpeed = 2.5f'),
    ('air force limit inclusive', MOTION, 'kAirForceSpeedSquared = 7.7160487f', 'kAirForceSpeedSquared = 7.8f'),
    ('falling ramp as 1 - rising ramp', MOTION, 'return (x - to) / (from - to);', 'return 1.0f - (x - from) / (to - from);'),
    ('unknown surface counts as 0', MOTION, 'start.surface : 1;', 'start.surface : 0;'),
    ('no-spin timer not advanced', MOTION, 'ball.no_spin_time = dt + ball.no_spin_time;', ''),
    ('bounce keeps the no-spin mode', MOTION, 'ball.no_spin = false;', ''),
    ('negative step treated as positive', MOTION, 'if (dt > 0.0f) v.y = -least', 'if (true) v.y = -least'),
    ('top spin ignored', MOTION, 'rolling || top_spin ? 1.0f : spin_blend', 'rolling ? 1.0f : spin_blend'),
    ('roll speed limit one-sided', MOTION, '(-limit > v ? -limit : v)', 'v'),
    ('raised pitch edge ignored on z', MOTION, ' || std::fabs(p.z) > kRaisedPitchHalfWidth', ''),
    ('launch step ignored', MOTION, 'options.launch_step && ', 'false && '),
    ('stop speed ignored', MOTION, 'if (stop * stop > v.z * v.z + v.x * v.x)', 'if (false)'),
    ('rotation direction', MOTION, 'q.z * r.y - q.y * r.z', 'q.y * r.z - q.z * r.y'),
    ('two constants swapped', DECODER, 'c.drag_speed_max, c.drag_speed_min', 'c.drag_speed_min, c.drag_speed_max'),
]


def run(i: int, cases: str, scratch: str) -> tuple[str, bool, str]:
    name, path, old, new = FAULTS[i]
    d = os.path.join(scratch, 'fault%02d' % i)
    os.makedirs(d, exist_ok=True)
    sources = []
    for p in (MOTION, DECODER):
        text = open(p, encoding='utf-8').read()
        if p == path and old:
            if text.count(old) != 1: return name, False, 'the source no longer contains the text to change exactly once'
            text = text.replace(old, new)
        sources.append(os.path.join(d, os.path.basename(p)))
        open(sources[-1], 'w', encoding='utf-8').write(text)
    exe = os.path.join(d, 'replay')
    b = subprocess.run(['c++', '-std=c++20', '-O1', '-ffp-contract=off', '-Isrc/game', TEST, *sources, '-o', exe], capture_output=True, text=True)
    if b.returncode: return name, False, 'does not compile: ' + b.stderr[:300]
    r = subprocess.run([exe, cases], capture_output=True, text=True, timeout=300)
    differ = ' / '.join(l.split(',')[1].split('(')[0].strip() + ', rotation ' + l.rsplit(',', 1)[1].split()[0]
                        for l in r.stdout.splitlines() if ' states, ' in l)
    return name, (r.returncode == 0) == (i == 0) and r.returncode in (0, 1), differ


def main() -> None:
    cases, scratch = sys.argv[1:3]
    with ThreadPoolExecutor(2) as pool: results = list(pool.map(lambda i: run(i, cases, scratch), range(len(FAULTS))))
    for name, good, note in results: print('%-4s %-45s %s' % ('ok' if good else 'BAD', name, note))
    detected = sum(good for _, good, _ in results[1:])
    print('unchanged code passes: %s; faults detected: %d of %d' % (results[0][1], detected, len(FAULTS) - 1))
    sys.exit(0 if all(good for _, good, _ in results) else 1)


if __name__ == '__main__': main()
