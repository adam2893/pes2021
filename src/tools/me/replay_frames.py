#!/usr/bin/env python3
"""Continues a captured match offline (src/tools/oracle/match_frames.py) and compares every frame with the recording of the real game.

usage: replay_frames.py replay <exe> <image.dmp> <ucrtbase.img> <recording prefix> <captured frame> <frames> [<fill> <out.pkl>]
           prints each frame with a difference, and a total. With <fill> (0 to 255) the unused stack is filled and the clock changed, and
           the windows are saved instead of judged.
       replay_frames.py leftovers <a.pkl> <b.pkl>      bytes that differ between two such runs: not state of the match
       replay_frames.py selftest
"""
from __future__ import annotations

import collections
import os
import pickle
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
import recording  # noqa: E402

INTERRUPT_TIME = 0x7FFE0008  # the system clock that Windows maps into every process
# Bytes that are no state of the match. info.state: one protected value, stored with a hash salted from INTERRUPT_TIME (0x140A3CBC0).
# The others are padding that keeps whatever the stack held: found by `leftovers`, except motion +59 (0x140A859D9 writes the two bytes
# before +58, 0x140A859E0 the one at +58, nothing the fourth). The player rows belong to the recordings of 2026-12-23 (me_s5), whose action,
# root, clips, motion and move windows lie at a wrong address; the recorder is corrected, so a newer recording needs `leftovers` again.
NOT_STATE = {'info.state': (44, 45, 46, 47, 49, 50, 53, 54, 57, 58, 61, 62), 'player.action': (9, 10, 11), 'player.root': (9, 10, 11, 45, 46, 47),
             'player.clips': (13, 14, 15, 29, 30, 31, 45, 46, 47, 86, 87, 122, 123), 'player.motion': (17, 18, 19, 59, 66, 67, 69, 70, 71),
             'player.move': (18, 19, 30, 31)}
TWICE = slice(168, 180)  # of player.body: written by the player's step and again by the draw step; the recorder can read in between


def kind(window: str) -> str: return 'player.' + window.split('.')[1] if window.startswith('player') else window


def differences(window: str, got: bytes, want: bytes) -> list[int]:
    if got == want: return []
    ignore = NOT_STATE.get(kind(window), ())
    return [i for i, (a, b) in enumerate(zip(got, want, strict=True)) if a != b and i not in ignore]


def replay(exe: str, image: str, library: str, prefix: str, captured: str, count: str, fill: str = '', out: str = '') -> None:
    from match_frames import MatchFrames
    first, last = int(captured) + 1, int(captured) + int(count)
    at = recording.addresses(prefix)
    m = MatchFrames(exe, image, library)
    early: dict[str, set[bytes]] = {}
    def after_job(job) -> None:
        if job.kind == 'exec':
            for n in bodies: early[n].add(m.read(at[n] + TWICE.start, TWICE.stop - TWICE.start))
    bodies = [n for n in at if kind(n) == 'player.body']
    m.after_job = after_job
    if fill:
        m.leftover = int(fill)
        m.read(INTERRUPT_TIME, 4)
    saved = {}
    frames = (f for f in recording.frames(prefix) if first - 1 <= f.number <= last and f.stable)
    f, compared, moved, wrong, between = next(frames), 0, 0, 0, 0
    if f.number != first - 1: sys.exit('the captured frame %s is not in the recording' % captured)
    for n in at:
        if differences(n, m.read(at[n], len(f[n])), f[n]): sys.exit('image and recording differ at the captured frame: ' + n)
    before, f, began, number = f, next(frames, None), time.monotonic(), first
    for number in range(first, last + 1):
        early = {n: set() for n in bodies}
        if fill: m.write(INTERRUPT_TIME, struct.pack('<I', (0x1234567 * (int(fill) + 1) + number * 166667) & 0xffffffff))
        stop = m.frame()
        if stop != 'returned': sys.exit('frame %d: %s' % (number, stop))
        now = {n: m.read(at[n], w.size) for n, w in before.layout.items()}
        if fill: saved[number] = now
        if f is None or f.number != number: continue
        bad = {n: d for n in now if (d := differences(n, now[n], f[n]))}
        for n in [n for n in bad if n in early and set(bad[n]) <= set(range(TWICE.start, TWICE.stop)) and f[n][TWICE] in early[n]]:
            between += 1
            del bad[n]
        compared += 1
        moved += sum(1 for n in now for i in range(0, len(now[n]) - 3, 4) if f[n][i:i + 4] != before[n][i:i + 4])
        wrong += sum(map(len, bad.values()))
        if bad and not fill: print('frame %d: %s' % (number, {n: d[:8] for n, d in list(bad.items())[:6]}), flush=True)
        before, f = f, next(frames, None)
        if len(m.done) and compared % 100 == 0: print('... %d, %.1f s per frame' % (number, (time.monotonic() - began) / (number - first + 1)), flush=True)
    if fill:
        with open(out, 'wb') as h: pickle.dump(saved, h)
        return
    size = sum(w.size for w in before.layout.values())
    print('frames %d to %d run, %d recorded: %d windows of %d bytes each time; words that changed in the game %d; bytes wrong %d; '
          'read between two steps %d' % (first, number, compared, len(at), size, moved, wrong, between))
    print('left out: %s' % collections.Counter('%#x' % t for t in m.skipped.values()))
    sys.exit(1 if wrong or not compared else 0)


def leftovers(a: str, b: str) -> None:
    with open(a, 'rb') as f, open(b, 'rb') as g: left, right = pickle.load(f), pickle.load(g)
    found: dict[str, set[int]] = collections.defaultdict(set)
    for number in left.keys() & right.keys():
        for n, data in left[number].items(): found[kind(n)] |= {i for i, (x, y) in enumerate(zip(data, right[number][n], strict=True)) if x != y}
    for n, at in sorted(found.items()): print('  %-14s %s%s' % (n, sorted(at), '' if at <= set(NOT_STATE.get(n, ())) else '  NOT IN THE TABLE'))


def selftest() -> None:
    a = bytes(120)
    assert differences('player7.motion', a, a[:59] + b'\xfc' + a[60:]) == []
    assert differences('player7.motion', a, a[:58] + b'\xfc' + a[59:]) == [58]
    assert differences('ball.path', a, a[:59] + b'\xfc' + a[60:]) == [59]
    print('replay_frames selftest ok')


if __name__ == '__main__':
    commands = {'replay': (replay, (6, 8)), 'leftovers': (leftovers, (2,)), 'selftest': (selftest, (0,))}
    if len(sys.argv) < 2 or sys.argv[1] not in commands or len(sys.argv) - 2 not in commands[sys.argv[1]][1]: sys.exit(__doc__)
    commands[sys.argv[1]][0](*sys.argv[2:])
