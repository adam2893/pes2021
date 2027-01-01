#!/usr/bin/env python3
"""Cuts a recording of all 22 players (me_record.ps1 -Follow 0,1,...,21) into scenes for contact_follow.py: every stretch of open play in which the user steers one man, 231 frames long, a new one every 160 frames, with the opponent who was
nearest to him most often.

usage: live_cuts.py <prefix of the recording> <folder>
Files: <first frame>_<user's man>_<opponent>.gz, with .told.gz beside it."""
import collections
import math
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import recording  # noqa: E402

LENGTH, EVERY, SHORTEST = 231, 160, 30


def users_man(cursors: bytes) -> int | None:
    entries = (cursors[116 * i:116 * (i + 1)] for i in range(24))
    return next((who for e in entries if e[13] == 0 and (who := struct.unpack_from('<I', e, 32)[0]) <= 21), None)


def stretches(prefix: str) -> list:
    """(man, first frame, last frame, how often each opponent was near) of open play without a missing frame."""
    done, now, before = [], None, None
    for f in recording.frames(prefix):
        man = users_man(f['follow.cursors']) if 'follow.cursors' in f.layout else None
        good = f.stable and man is not None and struct.unpack_from('<I', f['info.state'], 20)[0] == 1 and f'follow{man}.object' in f.layout
        if now and (not good or now[0] != man or f.number != before + 1): done.append(now); now = None
        before = f.number
        if not good: continue
        now = now or [man, f.number, f.number, collections.Counter()]
        now[2] = f.number
        place = lambda p: struct.unpack_from('<3f', f[f'follow{p}.object'], 8)
        away, who = min((math.dist(place(man), place(p)), p) for p in (range(11, 22) if man < 11 else range(11)) if f'follow{p}.object' in f.layout)
        now[3][who] += 1 if away < 3 else 0.01
    return done + ([now] if now else [])


def main(prefix: str, folder: str) -> int:
    for man, first, last, near in stretches(prefix):
        if last - first < SHORTEST + 15: continue
        other = near.most_common(1)[0][0]
        for at in range(first + 2, last - SHORTEST, EVERY):
            made = subprocess.run([sys.executable, os.path.join(HERE, 'contact_follow.py'), 'live', prefix, str(man), str(other), str(at), str(min(last, at + LENGTH)), os.path.join(folder, f'{at:05d}_{man}_{other}')], capture_output=True, text=True)
            print(at, man, other, (made.stdout + made.stderr).strip()[-160:], flush=True)
    return 0


if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
