#!/usr/bin/env python3
"""Kicks of the original game under changed conditions, offline: one text file in, one table out. Research tool on match_frames.py.

usage: kick_experiment.py <exe> <image> <ucrtbase> <experiment.txt> [<part> <parts>]     (part 1 of 2, for two runs side by side)
       kick_experiment.py selftest

The file, one setting per line, # starts a comment. Every combination of the listed values is one run from the captured frame:
    kick SHOOT              SHORT_PASS, THROUGH_PASS, LONG_PASS, CENTERING or SHOOT; or CAPTURED: no button, the image was taken when the
                            player had already begun to play the ball (me_record.ps1 -DumpKind), then without degrees and power
    player 5                the player with the ball; a controller must steer him
    degrees 245             direction of the stick
    power 0.5               0 to 1
    finishing 40 65 99      live ability of the kicking player; also low_pass, lofted_pass, heading, curl, weak_foot (0 to 3)
    kick_seed 7919 15838    seeds of the generator that makes the kick error; without this line the captured one is used
The ball is measured in the frame of the contact. A run without a kick, or one that stops, is written down as such. Evidence: docs/me/findings.md.
"""
from __future__ import annotations

import itertools
import math
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))

CAPTURED = 'CAPTURED'
KICKS = ('LONG_PASS', 'SHORT_PASS', 'THROUGH_PASS', 'SHOOT', 'CENTERING')
SETTINGS = {'player': (0, 21), 'degrees': (0, 360), 'power': (0, 1), 'kick_seed': (0, 2**32 - 3)}
ABILITIES = {'finishing': (26, 40, 99), 'low_pass': (27, 40, 99), 'lofted_pass': (28, 40, 99), 'heading': (29, 40, 99), 'curl': (33, 40, 99), 'weak_foot': (38, 0, 3)}
LIVE, LIVE_NEXT = 9720 - 8, 0x15C0                  # reference to the players' state with the live abilities; its second copy
ACTION_OBJECT, KICK_GENERATOR = 2008, 13008
BALL_CONTROL_BALL, BALL_STATE = 32, 100             # ball control -> ball; position, velocity, angular momentum
LONGEST = 40                                        # frames


def parse(text: str) -> list[dict[str, str | float]]:
    values: dict[str, list[str | float]] = {}
    for line in text.splitlines():
        words = line.split('#')[0].split()
        if not words: continue
        name, given = words[0], words[1:]
        low, high = SETTINGS.get(name) or ABILITIES.get(name, (0, 0, 0))[1:]
        good = (all(v in KICKS for v in given) or given == [CAPTURED]) if name == 'kick' else (name in SETTINGS or name in ABILITIES) and all(low <= float(v) <= high for v in given)
        if not given or not good or name in values: raise ValueError('not understood: ' + line)
        values[name] = given if name == 'kick' else [float(v) if name == 'power' else int(v) for v in given]
    captured, button = values.get('kick') == [CAPTURED], {'degrees', 'power'}
    if captured and button & values.keys(): raise ValueError('a captured kick has its own direction and power')
    if missing := ({'kick', 'player'} | (set() if captured else button)) - values.keys(): raise ValueError('missing: ' + ', '.join(sorted(missing)))
    return [dict(zip(values, combination)) for combination in itertools.product(*values.values())]


def prepare(m, case: dict[str, str | float]) -> None:
    """Back to the captured frame, with the settings of this run in place; the button is released in the next frame."""
    import match_frames
    m.rewind()
    player = case['player']
    live = m.pointer(m.pointer(m.pointer(match_frames.ACTIONS[0]) + LIVE + 40 * player) + 16) + 8 + 112
    for name, (index, _, _) in ABILITIES.items():
        if name in case:
            for copy in (0, LIVE_NEXT): m.write(live + index + copy, bytes([case[name]]))
    if 'kick_seed' in case:
        generator = m.pointer(m.pointer(match_frames.PLAYERS + 8 * player) + ACTION_OBJECT) + KICK_GENERATOR
        m.write(generator + 8, struct.pack('<3I', *(case['kick_seed'] + i for i in range(3))))
    if case['kick'] != CAPTURED: m.messages[0] = match_frames.kick(getattr(match_frames, case['kick']), player, case['degrees'], case['power'])


def run(m, case: dict[str, str | float]) -> str:
    prepare(m, case)
    player = case['player']
    ball = m.pointer(m.objects()['ballcontrol'] + BALL_CONTROL_BALL) + BALL_STATE
    for frame in range(1, LONGEST + 1):
        if (stop := m.frame()) != 'returned': return 'stopped in frame %d: %s' % (frame, stop)
        action = m.action(player)
        if (action.kind in (8, 9, 10) or case['kick'] == CAPTURED) and action.frame == action.contact:
            x, y, z, *spin = struct.unpack('<6f', m.read(ball + 12, 24))
            return '%d\t%.3f\t%.3f\t%.3f\t%s' % (frame, 3.6 * math.hypot(x, y, z), math.degrees(math.atan2(z, x)), math.degrees(math.atan2(y, math.hypot(x, z))),
                                                 '\t'.join('%.5f' % v for v in spin))
    return 'no kick in %d frames' % LONGEST


def selftest() -> None:
    text = 'kick SHOOT SHORT_PASS\nplayer 5\ndegrees 245 # stick\n\npower 0.5\nfinishing 40 99\n'
    cases = parse(text)
    assert len(cases) == 4 and cases[1] == {'kick': 'SHOOT', 'player': 5, 'degrees': 245, 'power': 0.5, 'finishing': 99}, cases
    assert parse('kick CAPTURED\nplayer 5\nheading 40 99\n') == [{'kick': 'CAPTURED', 'player': 5, 'heading': v} for v in (40, 99)]
    for bad in ('power 2', 'finishing 39', 'speed 90', 'player', 'kick LOB', 'finishing 50', 'kick CAPTURED'):
        try: parse(text.replace('power 0.5', bad) if bad == 'power 2' else text.replace('kick SHOOT SHORT_PASS', bad) if bad == 'kick CAPTURED' else text + bad)
        except ValueError: continue
        raise AssertionError('accepted: ' + bad)
    print('kick_experiment selftest ok')


def main() -> None:
    if sys.argv[1:] == ['selftest']: return selftest()
    if len(sys.argv) not in (5, 7): sys.exit(__doc__)
    from match_frames import MatchFrames
    cases = parse(open(sys.argv[4]).read())
    part, parts = map(int, sys.argv[5:7]) if len(sys.argv) == 7 else (1, 1)
    m = MatchFrames(*sys.argv[1:4])
    print('\t'.join([*cases[0], 'frame', 'km/h', 'direction', 'height', 'momentum x', 'momentum y', 'momentum z']), flush=True)
    for case in cases[part - 1::parts]: print('\t'.join(str(v) for v in case.values()) + '\t' + run(m, case), flush=True)


if __name__ == '__main__': main()
