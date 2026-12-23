#!/usr/bin/env python3
"""Compares runs of the same match and names the first frame, object and field that differ.

A run is a set of files in the recorder's format: the real game (src/tools/vm/me_record.ps1), the original offline (replay_frames.py) or the
port (ball_capture_check). Only areas and frames that both runs have are compared, bit for bit.

usage: match_report.py <run> <run>...            every run against the first; exit code 1 when anything differs
       match_report.py leftovers <run A> <run B>   bytes that differ between two offline runs with different fills: not state of the match
       match_report.py selftest
"""
from __future__ import annotations

import collections
import os
import re
import struct
import sys
from typing import Iterator, NamedTuple

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import recording  # noqa: E402

# Bytes that are no state of the match. info.state: one protected value, stored with a hash salted from the system clock (0x140A3CBC0).
# The others are padding that keeps whatever the stack held: found by `leftovers`, except motion +59 (0x140A859D9 writes the two bytes
# before +58, 0x140A859E0 the one at +58, nothing the fourth). The player rows belong to the recordings of 2026-12-23 (me_s5), whose action,
# root, clips, motion and move windows lie at a wrong address; the recorder is corrected, so a newer recording needs `leftovers` again.
NOT_STATE = {'info.state': (44, 45, 46, 47, 49, 50, 53, 54, 57, 58, 61, 62), 'player.action': (9, 10, 11), 'player.root': (9, 10, 11, 45, 46, 47),
             'player.clips': (13, 14, 15, 29, 30, 31, 45, 46, 47, 86, 87, 122, 123), 'player.motion': (17, 18, 19, 59, 66, 67, 69, 70, 71),
             'player.move': (18, 19, 30, 31)}
# The same for two starts of the game, measured with the present recorder on six pairs of matches from equal start numbers (19,687 and 18,363 equal frames, two
# with about 2,400 and two with 1,070): bytes that stayed different for more than three frames (the present PATIENCE is five). Memory that nothing writes, the protected value, and in "random" and "pad" numbers that the
# match does not use. A pair with other leftovers may show more.
TWO_STARTS = {
    'info.state': '40-63',
    'pad': '181-183 541-543 901-903 1261-1263 1621-1623 1981-1983 2161 2341-2343 2521 2701-2703 3061-3063 3421-3423 3601 3781-3783 '
        '4141-4143 4321-4323',
    'player.action': '31 38-39',
    'player.body': '189-191 209-211 235 274-275 293-295 319 358-359 429-431 439-443 456-459 464-467 472-475 480-483 505-507 548-551 577-579 '
        '586-587 745-747 800-803 808-811 817-819 838-839 844-847',
    'player.clips': '220-223',
    'player.motion': '12-19 46-47 65-67 76-79 97-99 109-111 116-119',
    'player.move': '21-23 25-27 45-47 66-67',
    'player.type': '5 11',
    'random': '52 65-71 105-108',
    'touch': '312-313 320-324 328 330 332 336-339 344-351 356-361 368-372 376-377 380 384-387 392-400 404-408 416-420 424-426 428 '
        '432-434 436 440 444 448 450 452-456 458 460-468 472-476 480-484 488 492-493 496 500-504 506 508-516 520-524 528-530 532-536 538 541 544 '
        '552-553 556 560 562 564 568-570 572 576-578 584-591',
}
# Written by the object's own step and again by the draw step of the same frame; the recorder can read in between. An offline run keeps the
# first value in "<object>.step".
TWICE = {'player.body': slice(168, 180), 'ball.object': slice(224, 240)}
# Kind of area -> offset of the area in its object, and the fields known by name: offset in the object, size, name (docs/me/findings.md).
BALL_STATE = ((0, 12, 'position'), (12, 12, 'velocity'), (24, 12, 'angular momentum'), (40, 4, 'no-spin time'), (44, 72, 'no-spin list'),
              (116, 1, 'no-spin flag'), (120, 4, 'surface'), (124, 16, 'rotation'))
GENERATOR = ((8, 12, 'channels'),)
FIELDS = {'player.body': (1560, ((1572, 12, 'position'), (1584, 12, 'last position'), (1596, 12, 'velocity'), (1728, 12, 'look or hand target'))),
          'official': (1560, ((1572, 12, 'position'), (1584, 12, 'last position'), (1596, 12, 'velocity'))),
          'ball.object': (0, (*((100 + a, n, name) for a, n, name in BALL_STATE), *((368 + a, n, 'end of path: ' + name) for a, n, name in BALL_STATE))),
          'info.state': (4440, ((4460, 4, 'phase'), (4484, 19, 'protected value'), (4504, 4, 'frame counter'))),
          'info.restart': (5440, ()), 'info.play': (5940, ()), 'player.random': (0, GENERATOR), 'player.kickrandom': (0, GENERATOR),
          'ball.random': (0, GENERATOR), 'sub.random': (0, GENERATOR), 'team.random': (0, GENERATOR), 'team.random2': (0, GENERATOR)}
WHOLE = ('channels', 'phase', 'frame', 'surface')     # fields that are no floats, by the first word of their name
SHOWN = 6
PATIENCE = 5


def kind(window: str) -> str: return re.sub(r'^(player|team|official|touch)\d+', r'\1', window.partition('+')[0])


def shift(window: str) -> int: return int(window.partition('+')[2] or 0)


def differences(window: str, got: bytes, want: bytes, ignore: frozenset[int] | None = None) -> list[int]:
    """`ignore`: bytes that say nothing about the match, as offsets in the area; without it the table for runs from one start of the game counts."""
    if got == want: return []
    if ignore is None: ignore = frozenset(i - shift(window) for i in NOT_STATE.get(kind(window), ()))
    return [i for i, (a, b) in enumerate(zip(got, want, strict=True)) if a != b and i not in ignore]


def pointer_slots(run: str) -> dict[str, set[int]]:
    """Area -> bytes that hold an address in every 50th frame of the run (or zero). The game's heap lies below 4 GB and its objects start at multiples of 8.
    Two starts of the game place them differently, so these bytes cannot be compared."""
    at, found = recording.addresses(run), {}
    for count, f in enumerate(recording.frames(run)):
        if count % 50: continue
        for n, w in f.layout.items(): found.setdefault(n, set(range(-at[n] % 8, w.size - 7, 8)))
        for n in f.layout:
            slots = found[n]
            for i in list(slots):
                value = struct.unpack_from('<Q', f[n], i)[0]
                if value and (value % 8 or not 0x1000000 <= value < 2**32): slots.discard(i)
    return found


def spans(text: str) -> Iterator[int]:
    for x in text.split():
        first, _, last = x.partition('-')
        yield from range(int(first), int(last or first) + 1)


def ignored(a: str, b: str) -> dict[str, frozenset[int]] | None:
    """Area -> bytes that two starts of the game cannot share. None for runs with the same addresses: the original offline and the recording it started from."""
    left, right = recording.addresses(a), recording.addresses(b)
    if all(left[n] == right[n] for n in left.keys() & right.keys()): return None
    left, right = pointer_slots(a), pointer_slots(b)
    return {n: frozenset(i + k for i in left[n] & right[n] for k in range(8)) | {i - shift(n) for i in spans(TWO_STARTS.get(kind(n), ''))} for n in left.keys() & right.keys()}


def field(window: str, offset: int) -> tuple[str, int, int]:
    """Name of the field at this offset of the area, and the 4 bytes to show: start in the area and size."""
    base, known = FIELDS.get(kind(window), (0, ()))
    at = base + shift(window) + offset
    for start, size, name in known:
        if start <= at < start + size:
            word = (at - start) // 4
            axis = ' ' + 'xyzw'[word] if size in (12, 16) and name != 'channels' else ' %d' % word if size > 4 else ''
            return name + axis, offset - (at - start) % 4, min(4, size)
    return 'unnamed', offset - at % 4 if offset >= at % 4 else offset, 4


def value(data: bytes, name: str) -> str:
    number = int.from_bytes(data, 'little')
    if len(data) == 4 and name.split()[0] not in WHOLE and (0x30000000 <= number & 0x7fffffff < 0x4f000000): return '%.9g' % struct.unpack('<f', data)
    return str(number)


def describe(window: str, offset: int, got: bytes, want: bytes) -> str:
    name, start, size = field(window, offset)
    base = FIELDS.get(kind(window), (None,))[0]
    where = '%s +%d' % (window.partition('+')[0], offset + shift(window)) if base is None else '%s, object +%d' % (window.partition('+')[0], base + shift(window) + start)
    return '%s (%s): %s instead of %s' % (name, where, value(got[start:start + size], name), value(want[start:start + size], name))


def owner(window: str) -> str: return re.sub(r'(\d+)$', r' \1', window.partition('+')[0].partition('.')[0]).replace('info', 'match information')


def checksum(f: recording.Frame) -> int | None:
    """The recorded part of the checksum that an online match compares once per second (0x142161B90, sums by 0x142172D80): places of players and
    officials, the players' generators, the ball. Not recorded, so left out: energy, statistics, score, substitutions, first point of the path."""
    need = [*('player%d.%s' % (i, n) for i in range(22) for n in ('body', 'random')), *('official%d' % i for i in range(3)), 'ball.object']
    if any(n not in f.layout for n in need): return None
    single = lambda x: struct.unpack('<f', struct.pack('<f', x))[0]
    place = lambda n: struct.unpack_from('<f4xf', f[n], 12)
    places = [x for i in range(22) for x in place('player%d.body' % i)] + [*place('official0'), *(single(a + b) for a, b in zip(place('official1'), place('official2')))]
    sums = [0.0, 0.0, 0.0]
    for i, x in enumerate(places): sums[i // 22] = single(sums[i // 22] + x)
    numbers = 0
    for i in range(22):
        a, b, c, d = struct.unpack_from('<4I', f['player%d.random' % i], 8)
        numbers += a ^ b ^ c ^ d
    ball = struct.unpack('<176I', f['ball.object'])
    for at in (100, 368): numbers += 2 * ball[at // 4] + ball[at // 4 + 2] + sum(ball[at // 4 + 31:at // 4 + 35])
    words = struct.unpack('<4I', struct.pack('<4f', *sums, single(numbers & 0xffffffff)))
    total = sum(words) & 0xffffffff
    return (total ^ total >> 16) & 0xffff


class Report(NamedTuple):
    frames: int                                     # in both runs
    windows: int
    moved: int                                      # words that changed from one frame to the next in the first run
    between: int                                    # values read between the two steps that write them
    healed: int                                     # differences of an area that were gone within `patience` frames
    wrong: int                                      # frames with a difference
    first: tuple[int, dict[str, list[int]]] | None  # frame, area -> offsets
    first_of: dict[str, int]                        # area -> its first frame with a difference
    lines: list[str]                                # what differs in the first such frame
    checksum_at: int | None                         # the frame in which the online check would have noticed


def pairs(a: Iterator[recording.Frame], b: Iterator[recording.Frame]) -> Iterator[tuple[recording.Frame, recording.Frame]]:
    left, right = (filter(lambda f: f.stable, run) for run in (a, b))
    f, g = next(left, None), next(right, None)
    while f and g:                                  # the frame counter rises in both
        if f.number < g.number: f = next(left, None)
        elif g.number < f.number: g = next(right, None)
        else:
            yield f, g
            f, g = next(left, None), next(right, None)


def part(f: recording.Frame, window: str) -> bytes | None:
    """The area, or the piece of it that the other run calls "<area>+<offset>"."""
    if window in f.layout: return f[window]
    whole = window.partition('+')[0]
    return f[whole][shift(window):] if whole in f.layout else None


def compare(a: Iterator[recording.Frame], b: Iterator[recording.Frame], ignore: dict[str, frozenset[int]] | None = None, patience: int = 0) -> Report:
    """`patience`: a difference counts only if the area also differs in this many frames after it. For two recordings of the real game: the recorder
    can read an object in the middle of its step, and that heals with the next frame. A match that went another way never becomes equal again."""
    frames = moved = between = wrong = healed = 0
    first, first_of, lines, names, noticed, before = None, {}, [], set(), None, {}
    waiting: collections.deque[tuple[recording.Frame, recording.Frame, dict[str, list[int]]]] = collections.deque()

    def judge() -> None:
        nonlocal wrong, healed, noticed, first
        want, got, found = waiting.popleft()
        bad = {n: at for n, at in found.items() if all(n in later for _, _, later in waiting)}
        healed += len(found) - len(bad)
        if noticed is None and want.number % 54 == 0 and (sums := (checksum(want), checksum(got))) and None not in sums and sums[0] != sums[1]:
            if len(bad) or not found: noticed = want.number
        if not bad: return
        wrong += 1
        for n in bad: first_of.setdefault(n, want.number)
        if first: return
        first = want.number, bad
        for n, offsets in bad.items():
            fields = list(dict.fromkeys(describe(n, i, got[n], part(want, n)[:len(got[n])]) for i in offsets))
            lines.append('%s: %s%s' % (owner(n), fields[0], ' and %d more' % (len(fields) - 1) if len(fields) > 1 else ''))

    for want, got in pairs(a, b):
        frames += 1
        bad: dict[str, list[int]] = {}
        for n in got.layout:
            data = part(want, n)
            if data is None or n.endswith('.step'): continue
            mine = got[n]
            data = data[:len(mine)]
            names.add(n)
            if n in before and before[n] != data: moved += sum(before[n][i:i + 4] != data[i:i + 4] for i in range(0, len(data) - 3, 4))
            before[n] = data
            found = differences(n, mine, data, ignore and ignore.get(n, frozenset()))
            step = n.partition('.')[0] + '.step'
            if found and (twice := TWICE.get(n if n in TWICE else kind(n))) and step in got.layout and set(found) <= set(range(twice.start, twice.stop)) and got[step] == data[twice]:
                between += 1
            elif found: bad[n] = found
        waiting.append((want, got, bad))
        if len(waiting) > patience: judge()
    while waiting: judge()
    return Report(frames, len(names), moved, between, healed, wrong, first, first_of, lines, noticed)


def show(name: str, against: str, r: Report) -> bool:
    print('%s against %s: %d frames and %d areas in both; %d words moved' % (name, against, r.frames, r.windows, r.moved))
    if r.between: print('  %d values were read between the two steps that write them; both values are right' % r.between)
    if r.healed: print('  %d areas differed for at most %d frames: read in the middle of a step' % (r.healed, PATIENCE))
    if not r.frames or not r.windows: print('  NOTHING TO COMPARE')
    elif not r.first: print('  no difference')
    else:
        print('  FIRST DIFFERENCE in frame %d; %d frames differ' % (r.first[0], r.wrong))
        for line in r.lines[:SHOWN]: print('    ' + line)
        if len(r.lines) > SHOWN: print('    and %d more areas' % (len(r.lines) - SHOWN))
        later = [(at, n) for n, at in r.first_of.items() if at > r.first[0]]
        for at, n in sorted(later)[:2 * SHOWN]: print('    later: %s from frame %d' % (n, at))
        print('  the online check of the game (recorded part) would %s' % ('notice in frame %d' % r.checksum_at if r.checksum_at else 'not notice'))
    return bool(r.frames and r.windows and not r.first)


def leftovers(a: str, b: str) -> None:
    found: dict[str, set[int]] = collections.defaultdict(set)
    for f, g in pairs(recording.frames(a), recording.frames(b)):
        for n in f.layout.keys() & g.layout.keys():
            if f[n] != g[n]: found[kind(n)] |= {i for i, (x, y) in enumerate(zip(f[n], g[n], strict=True)) if x != y}
    for n, at in sorted(found.items()): print('  %-14s %s%s' % (n, sorted(at), '' if at <= set(NOT_STATE.get(n, ())) else '  NOT IN THE TABLE'))


def selftest() -> None:
    a = bytes(120)
    assert differences('player7.motion', a, a[:59] + b'\xfc' + a[60:]) == []
    assert differences('player7.motion', a, a[:58] + b'\xfc' + a[59:]) == [58]
    assert differences('ball.path', a, a[:59] + b'\xfc' + a[60:]) == [59]
    assert differences('ball.path', a, a[:59] + b'\xfc' + a[60:], frozenset(range(56, 64))) == []
    assert list(spans('5 11-13')) == [5, 11, 12, 13] and TWO_STARTS.keys() <= {'info.state', 'pad', 'random', 'touch'} | {'player.' + n for n in ('action', 'body', 'clips', 'motion', 'move', 'type')}
    assert field('player7.body', 20) == ('position z', 20, 4) and field('ball.object+100', 13) == ('velocity x', 12, 4)
    assert field('ball.object', 502) == ('end of path: rotation z', 500, 4) and field('player7.body', 41)[0] == 'velocity y'
    assert field('player7.random', 13) == ('channels 1', 12, 4) and field('touch3', 7) == ('unnamed', 4, 4)
    layout = {'player3.body': recording.Window(0, 180), 'player3.step': recording.Window(180, 12)}
    make = lambda number, changes: recording.Frame(number, True, 0, bytes(changes.get(i, 0) for i in range(192)), layout)
    base = [make(n, {}) for n in range(1, 6)]
    assert compare(iter(base), iter(base)).first is None
    r = compare(iter(base), (make(n, {13: 1} if n == 4 else {}) for n in range(1, 6)))
    assert r.first == (4, {'player3.body': [13]}) and r.wrong == 1 and r.lines == ['player 3: position x (player3.body, object +1572): 256 instead of 0'], r
    r = compare(iter(base), (make(n, {170: 1} if n == 2 else {}) for n in range(1, 6)))
    assert (r.between, r.first) == (1, None), 'the value of the first step is accepted'
    r = compare(iter(base), (make(n, {170: 1, 182: 1} if n == 2 else {}) for n in range(1, 6)))
    assert r.first and r.first[0] == 2, 'neither of the two values'
    r = compare(iter(base), (make(n, {13: 1} if n == 2 else {}) for n in range(1, 6)), patience=2)
    assert (r.healed, r.first) == (1, None), 'gone in the next frame'
    r = compare(iter(base), (make(n, {13: 1} if n >= 2 else {}) for n in range(1, 6)), patience=2)
    assert (r.healed, r.first[0], r.wrong) == (0, 2, 4), 'a lasting difference counts from its first frame'
    print('match_report selftest ok')


def main() -> None:
    arguments = sys.argv[1:]
    if arguments == ['selftest']: return selftest()
    if len(arguments) == 3 and arguments[0] == 'leftovers': return leftovers(*arguments[1:])
    if len(arguments) < 2: sys.exit(__doc__)
    first, *others = arguments
    good = []
    for p in others:
        ignore = ignored(first, p)
        good.append(show(os.path.basename(p), os.path.basename(first), compare(recording.frames(first), recording.frames(p), ignore, PATIENCE if ignore else 0)))
    sys.exit(0 if all(good) else 1)


if __name__ == '__main__': main()
