#!/usr/bin/env python3
"""Can the tests of the match engine ports fail? Puts one deliberate fault at a time into a copy of the port, builds the test with it and
expects a mismatch. Criteria P-5 of docs/me/poc-ball-criteria.md and F1-8 of docs/me/f1-math-criteria.md. The tree is never changed.

usage (from the repository root): faults.py ball <cases.bin> <scratch directory>
                                  faults.py math tests/game/crt_math.txt <scratch directory>
                                  faults.py path <calls.bin of port_check.py> <scratch directory>
"""
from __future__ import annotations

import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

MOTION, DECODER = 'src/game/match/ball_motion.cpp', 'src/game/match/ball_constants.cpp'
PATH = 'src/game/match/ball_path.cpp'
CRT, ANGLE = 'src/game/math/crt_math.cpp', 'src/game/math/angle.cpp'
BALL_FAULTS = [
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
    ('contact blends spin with momentum', MOTION, 'target_x * scale * kBallInertia', 'target_x * scale'),
    ('no-spin list taken as spin', MOTION, 'spin = spin_of(ball.no_spin_sequence[static_cast<size_t>(interval) % ball.no_spin_sequence.size()]);',
     'spin = ball.no_spin_sequence[static_cast<size_t>(interval) % ball.no_spin_sequence.size()];'),
    # the inertia in the vertical target is no fault to look for: that target is always 0
    ('two constants swapped', DECODER, 'c.drag_speed_max, c.drag_speed_min', 'c.drag_speed_min, c.drag_speed_max'),
]
PATH_FAULTS = [
    ('none (must pass)', PATH, '', ''),
    ('drops counted from 0.9 m', PATH, 'kDropHeight = 1.0f', 'kDropHeight = 0.9f'),
    ('slow from 26 km/h', PATH, 'kSlowSpeedSquared = 48.22531f', 'kSlowSpeedSquared = 52.16f'),
    ('state after the last step kept, not before it', PATH, '  ball = last;\n', ''),
    ('landing frame one early', PATH, 'std::min(i + 1, BallPath::kPoints - 1)', 'std::min(i, BallPath::kPoints - 1)'),
    ('first step not a launch step', PATH, '.launch_step = i == 0, ', ''),
    ('peak also for a ball that was falling', PATH, 'bool rising = ball.velocity.y >= 0.0f', 'bool rising = true'),
    ('old slow place cleared', PATH, '  path.drop_on_pitch = false;\n  path.slow_frames', '  path.drop_on_pitch = false;\n  path.slow_place = {};\n  path.slow_frames'),
    ('landing at the far end noted after a bounce too', PATH, 'if (!path.bounced && path.bounces', 'if (path.bounces'),
    ('landing at the far end noted for a soft fall', PATH, 'kHardFall = -5.555556f', 'kHardFall = -1.0f'),
    ('countdown below 0', PATH, '    if (f != 0) --f;', '    --f;'),
    ('controlled ball keeps its landings', PATH, 'if (controlled || (', 'if (false || ('),
    ('landings kept below 1 m', PATH, 'path.point(0).position.y < kDropHeight && ', 'false && '),
    ('bounces kept after a bounce', PATH, '      path.bounces = {};\n', ''),
    ('next peak from 0.4 m', PATH, 'kNextPeakHeight = 0.5f', 'kNextPeakHeight = 0.4f'),
    ('velocity taken from the simulation', PATH, 'world.steps_per_second * way', 'ball.path_end.velocity'),
    ('slow frames counted below 2 km/h', PATH, '* 3.6f < 1.0f', '* 3.6f < 2.0f'),
    ('part step: rotation the long way round', PATH, 'const bool turned = dot < 0.0f;', 'const bool turned = false;'),
    ('part step: arc cosine off in the last digit', PATH, '0.0308918804f', '0.0308918904f'),
    ('part step: quarter turns rounded down', PATH, 'std::nearbyint(0.636619747f * angle)', 'std::floor(0.636619747f * angle)'),
    ('part step: straight blend from 0.99', PATH, 'cosine < 0.999000013f', 'cosine < 0.99f'),
    ('spin rate summed in another order', PATH, '(spin.y * spin.y + spin.x * spin.x) + spin.z * spin.z', 'spin.y * spin.y + (spin.x * spin.x + spin.z * spin.z)'),
]
MATH_FAULTS = [
    ('none (must pass)', CRT, '', ''),
    ('two digits missing in a constant of the power function', CRT, '0x1.9999999bac6d4p-7', '0x1.99999bac6d4p-7'),
    ('cosine changes method at the limit of the sine', CRT, 'cosine ? 500000.0 : 16000000.0', 'cosine ? 16000000.0 : 16000000.0'),
    ('sine keeps the sign of a NaN only', CRT, 'return magnitude > kInfinity ? quiet(x) : from(kInvalid);\n  const double d = x, a = std::fabs(d);\n  if (a <= kQuarterPi) {\n    if (a >= 0x1p-7)',
     'return magnitude > kInfinity ? quiet(x) : from(kInvalid & ~kSign);\n  const double d = x, a = std::fabs(d);\n  if (a <= kQuarterPi) {\n    if (a >= 0x1p-7)'),
    # regrouping the tangent's last line is no fault: the full run shows equal results for all 2^32 inputs
    ('tangent: one digit of a coefficient', CRT, '0x1.27e84a3e73a2ep+0', '0x1.27e84a4e73a2ep+0'),
    ('arcsine in double precision', CRT, 'const float r = 0.5F * (1.0F - y), s = std::sqrt(r)', 'const float r = 0.5F * (1.0F - y), s = static_cast<float>(std::sqrt(static_cast<double>(r)) + 1e-9)'),
    ('arccosine tail left out', CRT, '(s * u - tail)', '(s * u)'),
    ('arctangent limit 7/16 -> 6/16', CRT, 'v < 7.0 / 16', 'v < 6.0 / 16'),
    ('arctangent of two values: index rounded down', CRT, '256 * ratio + 0.5', '256 * ratio'),
    ('exponential: small results become 0 early', CRT, 'scaled < -9600.0', 'scaled < -9500.0'),
    ('logarithm: table tail left out', CRT, ' + from(tables::kLnTail[index]))', ')'),
    ('power: negative base with odd exponent', CRT, 'whole & 1 ? Parity::kOdd', 'whole & 2 ? Parity::kOdd'),
    ('remainder of an infinite value', CRT, 'if ((bits(x) & ~kSign) == kInfinity) return from(kInvalid);\n  if ((bits(y)', 'if ((bits(y)'),
    ('game sine: table not rounded', ANGLE, ' * 1e6) / 1e6)', ' * 1e9) / 1e9)'),
    ('game sine: one turn off at 360 only above', ANGLE, 'else if (a >= 360.0F)', 'else if (a > 360.0F)'),
    ('game arctangent: quarter turn is 0 for y = 0', ANGLE, 'return y > 0.0F ? kHalfPi : -kHalfPi;', 'return y > 0.0F ? kHalfPi : y < 0.0F ? -kHalfPi : 0.0F;'),
    ('game arctangent: third as 0.3333', ANGLE, 'third = 0x1.555556p-2F', 'third = 0.3333F'),
]
# suite: sources with faults, the test's own source and what it needs besides, faults, start of the test's command line
SUITES = {'ball': ((MOTION, DECODER), ('tests/game/ball_motion_replay_test.cpp', CRT), BALL_FAULTS, []),
          'path': ((PATH, MOTION), ('tests/game/match_port_test.cpp', 'src/tools/me/match_port.cpp', DECODER, CRT), PATH_FAULTS, []),
          'math': ((CRT, ANGLE), ('src/tools/me/crt_check.cpp',), MATH_FAULTS, ['verify'])}


def run(suite: str, i: int, cases: str, scratch: str) -> tuple[str, bool, str]:
    files, others, faults, command = SUITES[suite]
    name, path, old, new = faults[i]
    d = os.path.join(scratch, 'fault%02d' % i)
    os.makedirs(d, exist_ok=True)
    sources = []
    for p in files:
        text = open(p, encoding='utf-8').read()
        if p == path and old:
            if text.count(old) != 1: return name, False, 'the source no longer contains the text to change exactly once'
            text = text.replace(old, new)
        sources.append(os.path.join(d, os.path.basename(p)))
        open(sources[-1], 'w', encoding='utf-8').write(text)
    exe = os.path.join(d, 'replay')
    b = subprocess.run(['c++', '-std=c++20', '-O2', '-ffp-contract=off', '-Isrc/game', *others, *sources, '-o', exe], capture_output=True, text=True)
    if b.returncode: return name, False, 'does not compile: ' + b.stderr[:300]
    r = subprocess.run([exe, *command, cases], capture_output=True, text=True, timeout=300)
    differ = ' / '.join(l.split(',')[1].split('(')[0].strip()
                        for l in r.stdout.splitlines() if ' states, ' in l) or ' / '.join(' '.join(l.split()) for l in r.stdout.splitlines() if ' calls, ' in l and ', 0 differ' not in l) or ' / '.join(l.split(':')[0][:28] for l in r.stdout.splitlines() if 'blocks differ' in l)
    return name, (r.returncode == 0) == (i == 0) and r.returncode in (0, 1), differ


def main() -> None:
    suite, cases, scratch = sys.argv[1:4]
    faults = SUITES[suite][2]
    with ThreadPoolExecutor(2) as pool: results = list(pool.map(lambda i: run(suite, i, cases, scratch), range(len(faults))))
    for name, good, note in results: print('%-4s %-55s %s' % ('ok' if good else 'BAD', name, note))
    detected = sum(good for _, good, _ in results[1:])
    print('unchanged code passes: %s; faults detected: %d of %d' % (results[0][1], detected, len(faults) - 1))
    sys.exit(0 if all(good for _, good, _ in results) else 1)


if __name__ == '__main__': main()
