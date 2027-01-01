#!/usr/bin/env python3
"""Records of a made-up controller for the running original in the lab copy (src/tools/vm/lab/rs_main.txt, docs/me/vm-lab.md): 20 bytes a frame, buttons and both sticks as the game keeps them after reading the pad.

usage: lab_pads.py gestures <out> <seed>            every gesture of the game's table, from a run and from a stand; <out>.marks lists where each begins
       lab_pads.py duel <out> <seed> <frames>       a user among opponents: dribbles this way and that, always the button to press (it counts only without the ball), now and then a slide
       lab_pads.py mix <out> <seed> <frames>        everything: presses and slides, dribbles, passes and shots of any length, gestures, and nothing at all
The debugger script takes the file as text: base64 < <out> > <name>.txt"""
import os
import random
import struct
import sys

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle')]
from command_check import known_gestures, played_gesture  # noqa: E402

STEADY, SPRINT, THROUGH, LONG, SHORT, SHOOT, SLIDE, PRESS = (1 << n for n in (9, 11, 12, 13, 14, 15, 17, 18))


def put(out: list, buttons: int, way: float = 0.0, strength: float = 0.0, way2: float = 0.0, strength2: float = 0.0, frames: int = 1) -> None:
    out.extend([struct.pack('<I4f', buttons, way % 360, strength, way2 % 360, strength2)] * frames)


def gestures(path: str, seed: str) -> list:
    r, rows, out, marks, way = random.Random(int(seed)), known_gestures(), [], [], 90.0
    for stands in (0, 1):
        for i, row in enumerate(rows):
            for side in ((1, -1) if row[0] else (1,)):
                while True:                      # until it is the wanted side
                    ahead = random.Random()
                    ahead.setstate(r.getstate()), ahead.choice([row])
                    if (drawn := ahead.choice((1, 1, -1))) == side: break
                    played_gesture(r, [row])
                played = played_gesture(r, [row])
                put(out, 0, way, 1.0, frames=90)
                if stands: put(out, 0, way, 0.0, frames=50)
                marks.append((len(out), i, drawn, stands, way))
                for buttons, (a, s, a2, s2) in played: put(out, buttons, way + a, s, way + a2, s2)
                put(out, 0, way, 1.0, frames=30)
                way = (way + 180) % 360
    with open(path + '.marks', 'w') as f: f.write('\n'.join(' '.join(map(str, m)) for m in marks))
    return out


def duel(path: str, seed: str, frames: str) -> list:
    r, out, way = random.Random(int(seed)), [], 90.0
    while len(out) < int(frames):
        way = (way + r.choice((0, 45, -45, 90, -90, 135, 180))) % 360
        n, strength, buttons = r.randrange(30, 100), r.choice((1.0, 1.0, 1.0, 0.6, 0.0)), PRESS
        if r.random() < 0.35: buttons |= SPRINT
        slide = r.randrange(n) if r.random() < 0.12 else -1
        for k in range(n): put(out, buttons | SLIDE * (0 <= slide <= k < slide + 4), way, strength)
    return out[:int(frames)]


def mix(path: str, seed: str, frames: str) -> list:
    r, rows, out, way = random.Random(int(seed)), known_gestures(), [], 90.0
    while len(out) < int(frames):
        way = (way + r.choice((0, 0, 30, -30, 45, -45, 90, -90, 135, 180))) % 360
        strength, n = r.choice((1.0, 1.0, 1.0, 1.0, 0.6, 0.0)), r.randrange(30, 110)
        mood = r.choices(('press', 'runs', 'steady', 'kick', 'gesture', 'nothing'), (34, 18, 8, 22, 12, 6))[0]
        buttons = SPRINT if r.random() < 0.35 else 0
        if mood == 'gesture':
            put(out, buttons, way, 1.0, frames=25)
            for held, (a, s, a2, s2) in played_gesture(r, [r.choice(rows)]): put(out, held, way + a, s, way + a2, s2)
            put(out, 0, way, 1.0, frames=25)
            continue
        if mood == 'press': buttons |= PRESS
        if mood == 'steady': buttons = STEADY
        if mood == 'nothing': buttons, strength = 0, 0.0
        tap, what, long = -1, 0, r.randrange(3, 22)
        if mood == 'kick': tap, what = r.randrange(n), r.choices((SHORT, THROUGH, LONG, SHOOT), (55, 15, 15, 15))[0]
        if mood == 'press' and r.random() < 0.15: tap, what, long = r.randrange(n), SLIDE, 4
        for k in range(n + (long if tap >= 0 else 0)): put(out, buttons | (what if 0 <= k - tap < long and tap >= 0 else 0), way, strength)
    return out[:int(frames)]


if __name__ == '__main__':
    kinds = {'gestures': gestures, 'duel': duel, 'mix': mix}
    if len(sys.argv) < 4 or sys.argv[1] not in kinds: sys.exit(__doc__)
    made = kinds[sys.argv[1]](*sys.argv[2:])
    with open(sys.argv[2], 'wb') as f: f.write(b''.join(made))
    print(len(made), 'frames')
