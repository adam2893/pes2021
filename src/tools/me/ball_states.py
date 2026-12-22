#!/usr/bin/env python3
"""Input for ball_capture_check: the ball's simulation state and launch values of every stable recorded frame.

usage: ball_states.py <out.bin> <cases.bin> <recording prefix>...   (cases.bin of spec_ball_motion.py holds the shipped ball.o section)
Ball object (docs/me/findings.md): launch position, velocity, angular momentum at +100, state after the last computed step at +368.
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import recording  # noqa: E402

LAUNCH, STATE = slice(100, 136), slice(368, 508)


def main() -> None:
    if len(sys.argv) < 4: sys.exit(__doc__)
    cases = open(sys.argv[2], 'rb').read()
    size = struct.unpack_from('<I', cases, 12)[0]
    with open(sys.argv[1], 'wb') as out:
        out.write(struct.pack('<I', size) + cases[16:16 + size])
        for match, prefix in enumerate(sys.argv[3:]):
            rows = [struct.pack('<II', match, f.number) + f['rate'] + f['ball.object'][STATE] + f['ball.object'][LAUNCH]
                    for f in recording.frames(prefix) if f.stable and 'ball.object' in f.layout]
            out.write(b''.join(rows))
            print('match %d: %s, %d frames' % (match, os.path.basename(prefix), len(rows)))


if __name__ == '__main__': main()
