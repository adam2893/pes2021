#!/usr/bin/env python3
"""How a goalkeeper throws himself at a penalty, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: penalty_dive_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
save_request.h, ask_for_save, for the catch (0x1409D58B0) and the dive to the side that he has guessed (0x1440ECF40) while the match is at a penalty or its shot is on the way; with it save_dive.h.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import SECTION, WORLD, f32, three
from save_request_check import ACTION, GIVEN as REQUEST, ORDER, OUT as SAVED, RESTART, RUNS, SAVING, SINCE, STAGED
from save_ways_check import BOARD, KEEPER, MORE, PLAYER, Ways

CATCHES, DEFLECTS, WALKS, HOPS, PENALTY = 67, 70, 3, 71, 6
GIVEN, OUT = REQUEST + '5i4f', SAVED + '2i6fif'
CLIP = struct.calcsize('<' + KEEPER[1:] + MORE + '3f' + '4i3f') + 4 * 11   # in GIVEN, of him in the board


class Penalties(Ways):
    flights = 'in', 'in', 'in', 'as made'

    def goes_in(self, s: dict) -> None:
        """From the spot, or on its way from there; he stands on his line, or has begun to move along it."""
        r, pick, side = self.r, self.r.choice, s['side']
        half, post = self.half
        place = three(-side * (half - pick((r.uniform(0, 0.6), r.uniform(0, 1.5)))), 0, r.uniform(-1, 1) * pick((0.1, 0.5, 2.5)))
        start, kmh = (-side * (half - pick((11, r.uniform(4, 11)))), pick((0.11, r.uniform(0.11, 1.5))), r.uniform(-1, 1) * pick((0.2, 2))), r.uniform(30, 115)
        end = -side * half, pick((0.11, r.uniform(0.11, 2.4))), r.uniform(-1, 1) * (post + 0.3)
        self.stands(s, start, end, max(2, round(math.dist(start, end) / (kmh / 3.6) * self.bodies.rate)), place, (90 if side < 0 else 270) + r.uniform(-1, 1) * pick((3, 30)))


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Penalties(m, r), [], collections.Counter(), r.choice
    put, works, asked, flip = k.bodies.put, k.made, k.decided, lambda p: int(r.random() < p)
    whole = lambda at, kind='i': struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))
    for _ in range(int(count)):
        given = bytearray(k.situation()[0])
        task, stage = pick((CATCHES, DEFLECTS, DEFLECTS)), pick((0, 0, 0, 2))
        if task == CATCHES and flip(0.1): stage = 5
        # Mostly the shot; else the match still waits for it, or is at its shoot-out.
        phase, restart, state, shot = pick(((1, 0, 0, PENALTY),) * 5 + ((3, PENALTY, 0, 0), (1, 0, 9, PENALTY), (1, 0, 0, 0)))
        if (phase, state, shot) == (3, 0, 0) and task == CATCHES: phase, restart, shot = 1, 0, PENALTY
        put(k.info + 4456, 'i', state), put(k.info + 4460, 'i', phase), put(k.info + 5460, 'i', restart), put(k.log + 28, 'i', shot)
        no_steps = state == 9 or (phase != 1 and restart == PENALTY)
        struct.pack_into('<i', given, RESTART, shot), struct.pack_into('<i', given, STAGED, no_steps)
        action = pick((HOPS, HOPS, HOPS, 3, 3, 2, 58)) if stage == 0 else pick((58, 58, 3))
        clip = pick((1894, 1894, 1642, 1896, 1747)) if action == HOPS else r.randrange(1300, 2100)
        struct.pack_into('<i', given, ACTION, action), struct.pack_into('<i', given, CLIP, clip), struct.pack_into('<i', given, SAVING, action == 58)
        put(k.table(6600, 0) + 1, 'B', action), put(k.table(6600, 0) + 24, 'H', clip), put(k.his + 2761, 'B', action)
        now, = whole(k.info + 4504)
        waits, began, last, chipped, waited = pick((0, 1, r.randrange(0, 60))), max(0, now - r.randrange(0, 9)), max(0, now - pick((0, 1, 3, 20))), flip(0.15), flip(0.3)
        put(k.log + 16, 'i', last), put(k.log + 56, 'I', chipped * 512), struct.pack_into('<i', given, SINCE, now - last)
        point = whole(k.ball + 136 + 40 * pick((r.randrange(0, 60), waits)), '3f')
        off = pick((0.0, 0.0, 0.08, 1.0, 4.0))
        meets = tuple(f32(v + r.uniform(-1, 1) * off) for v in point)
        close, other, beaten, fast, beaten_from, may_hold, frame = flip(0.3), flip(0.3), flip(0.2), flip(0.3), pick((0, r.randrange(0, 40))), flip(0.5), r.randrange(0, 60)
        place = whole(k.data(0) + 1372, '3f')
        guess, way = pick((0, 180)), f32(pick((0, 180, 0, 180, r.uniform(0, 360))))
        towards = three(place[0], place[1], place[2] + (1 if guess == 0 else -1))
        met_last = whole(asked + 6536, '3f')   # as the keeper's view in `given` has it; the dive finds the side of his guess there
        m.write(works, bytes(64)), m.write(asked, bytes(6656))
        put(works + 8, 'i', stage), put(works + 16, '3f', *meets)
        if task == CATCHES: put(works + 28, 'B', may_hold), put(works + 32, 'i', began)
        else: put(works + 28, 'i', began), put(works + 32, 'B', waited), put(works + 36, 'f', way)
        put(asked + 6549, 'B', frame), put(asked + 6550, 'B', close), put(asked + 6552, 'B', other), put(asked + 6555, '2B', beaten, beaten_from), put(asked + 6536, '3f', *(met_last if task == CATCHES else towards))
        put(k.minds[0] + 5008, 'B', fast)
        done = m.call(RUNS[task], works, k.circumstances, asked)
        if not done.ok: sys.exit(f'the original stopped in {task}: ' + done.stop)
        order = asked + ORDER
        does, = whole(order + 4)
        saves = does in (0, 58)
        kind = does or (56 if task == CATCHES else 58)
        got = [saves, kind if saves else 58, *(whole(order + 1906, 'B') if saves else (0,)), *(m.read(order + 1897, 2) if saves else (0, 0)), *whole(order + 1892, 'B'), 0, 0, 0, 0, *whole(order + 1893, 'B'), *whole(works + 8), waits, *whole(works + (32 if task == CATCHES else 28))]
        walk = (*whole(asked + 2196, '3f'), *whole(asked + 2184, '3f')) if does == WALKS else (0.0,) * 6
        if does == WALKS and whole(asked + 2256) != (1,): sys.exit('another pace')
        still = whole(works + 32, 'B')[0] if task == DEFLECTS else waited
        given += struct.pack('<13i3f', task, frame, close, other, 0, beaten, beaten_from, fast, stage, waits, began, may_hold, last, *meets) + struct.pack('<2i3f', 0, 0, 0, 0, 0)
        given += struct.pack('<5i4f', phase, restart, state == 9, chipped, waited, way, *towards)
        now_way, = whole(works + 36, 'f') if task == DEFLECTS else (way,)
        frames.append((bytes(given), struct.pack(OUT, *got, *whole(works + 16, '3f'), does == HOPS, does == WALKS, *walk, still, now_way)))
        what = 'walks' if does == WALKS else 'hops on' if does == HOPS else f'saves {kind}'
        seen[f'{task} at {stage}: {what}'] += 1; seen['leaves'] += got[10]
    print(dict(sorted(seen.items())))
    sections = [open(SECTION, 'rb').read()[77664:77792], m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)]
    return compare(library, 'penalty_dive', [frames], GIVEN, OUT, store, sections)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
