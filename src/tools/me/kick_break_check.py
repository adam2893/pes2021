#!/usr/bin/env python3
"""Who spoils a kick (kick_break.h) and when a player's movement has him in the air (is_in_the_air) against the original's rules 0x140718950 and 0x1406F9B70, with made-up players and a ball inside
a frame of a match. Research tool.

usage: kick_break_check.py break|air <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame, pesemu
from contact_check import Bodies
from duel_check import CLIP, IN_THE_AIR, SIZE, around, f32, path, three
from match_frames import PLAYERS

BREAKS, HAS_MOVEMENT, KEEPER, WHO, LAST_TOUCH, KICKS = 0x140718950, 0x140724740, 0x140A638C0, 0x140A62EA0, 0x140A3E190, 0x14344E380
STARTS_FRAME = 0x1406F9B70
PLAYER, KICKER, CONTACT, MATCH = '6i2f15f', '14i5f13f', '3i2f', '6if'
GIVEN = '<' + 22 * PLAYER + KICKER + CONTACT + MATCH + 11 * 'i2f' + '192f'
JOINTS = (0, 2, 3, 5, 6, 7, 8, 10, 14, 18)
SCENES = ('any', 'changed', 'changed', 'feet', 'feet', 'feet', 'leg', 'leg', 'leg', 'first', 'first', 'first', 'first', 'hands', 'carried')


def break_(library: str, exe: str, image: str, crt: str, count: int, seed: int, store: str | None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(seed)
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, rate, registry, shared = bodies.put, r.choice, bodies.rate, bodies.registry, bodies.shared
    lists, ball, info = m.pointer(shared + 24), m.pointer(registry + 64), m.pointer(registry + 624)
    kinds = {t: struct.unpack('<2b', m.read(KICKS + 16 * t + 12, 2)) for t in range(1, 151)}
    swings = [t for t, (technique, group) in kinds.items() if 2 <= technique <= 4 and 1 <= group <= 2]
    headers = [t for t, (technique, _) in kinds.items() if technique <= 1]
    jumps = [c for c in range(1750, 2500) if m.call(0x1406AFBC0, m.call(0x1406B0ED0).rax, c, 4).rax & 0xFFFFFFFF]
    m.replace(HAS_MOVEMENT, lambda e: m.reg('rax', made['movement'])), m.replace(KEEPER, lambda e: m.reg('rax', int(m.reg('rdx') & 0xFFFFFFFF in made['keepers'])))
    m.replace(WHO, lambda e: m.reg('rax', made['toucher'])), m.mu.ctl_flush_tb()
    touched = m.call(LAST_TOUCH, m.pointer(shared + 224), 0).rax
    for _ in range(count):
        scene, me = pick(SCENES), r.randrange(1, 11) + pick((0, 11))
        frames_of = lambda n: int(rate * n / 60 + 0.5)
        kind = pick(headers) if r.random() < 0.2 else pick(swings) if r.random() < 0.85 else pick((-1, *range(1, 151)))
        if r.random() < 0.05: kind = pick((73, 126, 135, 136, 137, 148, 149))
        size, action = f32(r.randint(165, 200) / 180), pick((8, 9, 9, 10))
        played, left = r.randrange(0, 30), r.randrange(-3, 14) if r.random() < 0.3 else r.randrange(2, 9)
        touch, step, height = max(0, played + left), pick((1, 2, 3, 5, 8, 8, 10)), pick((0, 0, 1, 2, 2, 3, 4, 4, 5))
        clip, mirrored, facing = pick(jumps) if kind in headers and r.random() < 0.7 else r.randrange(1750, 2480), r.random() < 0.5, f32(r.uniform(0, 360))
        place = three(r.uniform(-45, 45), 0, r.uniform(-28, 28))
        before = tuple(f32(v - w) for v, w in zip(place, around((0, 0, 0), facing + r.uniform(-40, 40), r.uniform(0, 0.12))))
        ball_at = around(place, facing + r.uniform(-40, 40), r.uniform(0.3, 0.9) if r.random() < 0.9 else r.uniform(1.5, 2.5))
        points = path(r, ball_at, r.uniform(0, 360), pick((0, 3, 10, r.uniform(0, 40))), 0.11, rate)
        for n, p in enumerate(points): put(ball + 136 + 40 * n, '3f', *p)
        limb = pick((3, 6, 3, 6, 3, 6, 10, 8, 19, 4))
        head, pelvis = f32(size * r.uniform(1.4, 1.75)) if r.random() < 0.9 else f32(r.uniform(0.3, 2.5)), f32(size * r.uniform(0.8, 1.05)) if r.random() < 0.9 else f32(r.uniform(0.2, 1.7))
        if r.random() < 0.3: head = f32(head + 0.5)
        behind = around(points[max(0, left) + 1], facing + 180 + r.uniform(-40, 40), r.uniform(0.4, 1.0))
        limb_at = (behind[0], f32(r.uniform(0.05, 0.6)), behind[2])
        has_joint = limb in JOINTS
        carried = around((0, 0, 0), r.uniform(0, 360), r.uniform(0.4, 0.6) if scene == 'carried' else r.uniform(0, 0.2))
        run_up, skipped = pick((0, 0, f32(r.uniform(0, 0.4)))), pick((0, 0, f32(r.uniform(0, 0.2))))
        air, side = r.random() < 0.06, 1 if me < 11 else -1
        now = r.randrange(1000, 9000)
        since = r.randrange(0, 8) if scene == 'changed' else pick((played + 20, played + r.randrange(-3, 40)))
        toucher, touch_kind = pick((me, (me + 5) % 22, (me + 11) % 22)) if scene == 'changed' else me, pick((1, 1, 3, 4, 5, 7, 13))
        made.update(movement=int(r.random() < 0.95), toucher=toucher, keepers=pick(((0, 11), (0, 11), ((me + 11) % 22, 0))))
        put(info + 4504, 'i', now), put(touched, 'i', touch_kind), put(touched + 16, 'i', now - since)
        # the others
        near, one = pick([p for p in range(22) if (p > 10) != (me > 10)]), r.randrange(22)
        given, places, squares = b'', {}, {}
        for p in range(22):
            of = lambda table: m.pointer(registry + table + 40 * p)
            his, act = of(40 * 0xBF), of(6600)
            at = place if p == me else around(ball_at if p == near else place, r.uniform(0, 360), r.uniform(0.2, 1.0) if p == near else r.uniform(0.5, 4) if r.random() < 0.3 else r.uniform(4, 30))
            faces = facing if p == me else f32(r.uniform(0, 360))
            goes = three(r.uniform(-0.12, 0.12), 0, r.uniform(-0.12, 0.12))
            does = action if p == me else pick((2, 3, 2)) if p not in (one, near) else pick((2, 4, 5, 7, 7, 7, 8, 9, 10, 11, 12, 13, 13, 18, 20, 56, 57, 58, 61, 69, 72))
            first = scene == 'first' and p == one
            frame = r.randrange(0, 20)
            to_touch = max(1, left + r.randrange(-14, 4)) if first else r.randrange(-5, 30)
            tip = 0 if does in (2, 3) or r.random() < 0.1 else max(0, frame + to_touch)
            his_limb, holds, late = pick((3, 6, 8, 8, 10, 19)), scene == 'hands' and p == one, r.random() < 0.05
            comes = points[min(63, max(0, tip - frame + 1))]
            if first and r.random() < 0.8: at = around(comes, r.uniform(0, 360), r.uniform(0.1, 1.5))
            aim = around(comes, r.uniform(0, 360), pick((0.05, 0.2, 0.3)))
            legs = [around((0, 0, 0), r.uniform(0, 360), r.uniform(0.05, 0.6)) for _ in 'lr']
            if p == near and scene == 'feet':       # his foot is somewhere between the kicker's foot and the ball
                share, way = r.uniform(0, 1), points[max(0, left) + 1]
                spot = tuple(limb_at[i] + share * (way[i] - limb_at[i]) + r.uniform(-0.15, 0.15) - at[i] - goes[i] for i in range(3))
                legs[r.randrange(2)] = three(*spot)
            feet = [three(*(a + b for a, b in zip(at, leg))) for leg in legs]
            put(his + 1364, 'f', faces), put(his + 1372, '3f', *at), put(his + 1396, '3f', *goes)
            put(act + 1, 'B', does), put(act + 5, 'B', his_limb), put(act + 8, 'Q', holds << 5 | late << 9), put(act + 26, '2H', frame, tip), put(act + 100, '3f', *aim), put(act + 148, '3f', *feet[0]), put(act + 160, '3f', *feet[1])
            places[p] = at
            squares[p] = f32((at[0] - points[0][0]) ** 2 + (at[2] - points[0][2]) ** 2)
            given += struct.pack('<6i2f15f', does, frame, tip, his_limb, holds, late, faces, squares[p], *at, *goes, *aim, *feet[0], *feet[1])
        for team in (0, 1):
            for rank, p in enumerate(sorted(range(11 * team, 11 * team + 11), key=squares.get)): put(lists + 149438 + p, 'B', rank), put(lists + 149260 + 8 * (11 * team + rank), 'if', p, squares[p])
        opponents, order = b'', []
        apart = lambda p: f32((places[p][0] - place[0]) ** 2 + (places[p][2] - place[2]) ** 2)
        way_to = lambda p: f32(math.degrees(math.atan2(places[p][0] - place[0], places[p][2] - place[2])) % 360)
        for team in (0, 1):
            for rank, p in enumerate(sorted((q for q in range(11 * team, 11 * team + 11) if q != me), key=apart)):
                put(lists + 142924 + 200 * me + 8 * (11 * team + rank), 'if', p, apart(p))
                if (p > 10) != (me > 10): order.append(p)
            if team == (me > 10): put(lists + 142924 + 200 * me + 8 * (11 * team + 10), 'if', 255, 1e9)
        for p in range(22): put(lists + 141524 + 5800 + 88 * me + 4 * p, 'f', way_to(p) if p != me else 0.0)
        opponents = b''.join(struct.pack('<i2f', p, apart(p), way_to(p)) for p in order)
        # the last one he met
        other, pushed, legs_met = near if r.random() < 0.9 else pick((255, me)), int(r.random() < (0.9 if scene in ('leg', 'feet') else 0.2)), pick((0, 1, 2, 4, 6, 7))
        if other == me: other = 255
        depth = f32(r.uniform(0.3, 0.6) if scene in ('leg', 'feet') else r.uniform(0, 0.5))
        his = m.pointer(registry + 40 * 0xBF + 40 * me)
        put(his + 1552, 'i', other), put(his + 1578, 'B', legs_met >> 1 & 1), put(his + 1581, 'B', legs_met >> 2 & 1), put(his + 1596, 'f', depth), put(his + 1633, 'B', pushed)
        # he himself
        o = m.pointer(m.pointer(PLAYERS + 8 * me) + 2008)
        put(o + 2564, 'B', 1), put(o + 8, '3f', *place), put(o + 20, '3f', *before), put(o + 32, 'f', facing), put(o + 2761, 'B', action), put(o + 2765, 'B', limb), put(o + CLIP, 'H', clip), put(o + 2786, '2H', played, touch)
        if has_joint: put(o + 1336 + 12 * limb, '3f', *limb_at)
        put(o + 2872, '3f', place[0], pelvis, place[2]), put(o + 2956, '3f', place[0], head, place[2])
        put(o + 9308, 'B', step), put(o + IN_THE_AIR, 'I', 0x800 * air), put(o + 9330, 'B', mirrored), put(o + 9356, '3f', *carried), put(o + 10066, 'h', kind), put(o + 10068, 'b', height), put(o + 10088, 'f', run_up), put(o + SIZE, 'f', size)
        done = m.call(BREAKS, o, 0, 1000, touch, played, 0, struct.unpack('<I', struct.pack('<f', skipped))[0], struct.unpack('<I', struct.pack('<f', run_up))[0])
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        result = done.rax & 0xFFFFFFFF
        given += struct.pack('<10i', me, action, clip, mirrored, played, touch, step, kind, height, made['movement']) + struct.pack('<i3i', limb, has_joint, air, side)
        given += struct.pack('<5f', run_up, skipped, size * 180, head, pelvis) + struct.pack('<3f3ff3f3f', *place, *before, facing, *limb_at, *carried)
        given += struct.pack('<3i2f', other, pushed, legs_met, depth, way_to(other) if other < 22 else 0.0)
        given += struct.pack('<6if', now, now - since, toucher, touch_kind, *made['keepers'], rate) + opponents + b''.join(struct.pack('<3f', *p) for p in points[:64])
        frames.append((given, struct.pack('<i', result)))
        seen[scene, result] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'kick_break', [frames], GIVEN, '<i', store)


def air(library: str, exe: str, image: str, crt: str, count: int, seed: int, store: str | None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(seed)
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, pick, played = bodies.put, r.choice, [0]
    table = m.call(0x1406B0ED0).rax
    jumps = [c for c in range(1, 4389) if m.call(0x1406AFBC0, table, c, 4).rax & 0xFFFFFFFF]
    players = [m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) for p in range(22)]
    shown = m.pointer(m.pointer(players[1] + 2744) + 56)   # [7] of the controller: the frames played
    m.replace(shown, lambda e: m.reg('rax', played[0])), m.mu.ctl_flush_tb()
    order = m.synthetic('request', 4096)
    m.define(order, bytes(4096), 'made up', 'made up')
    for _ in range(count):
        o, action, clip = players[r.randrange(22)], pick((4, 5, 7, 8, 9, 10, 13, 14, 16, 17, 18, 21, 21, 56, 61, 72)) if r.random() < 0.7 else pick((0, *range(2, 94))), pick(jumps) if r.random() < 0.9 else r.randrange(4389)
        style, where, played[0] = pick((5, 7, 8, 9, 9, 11)), r.randrange(4), r.randrange(70)
        put(o + 2761, 'B', action), put(o + CLIP, 'H', clip), put(o + 2817, 'B', style), put(o + 2768, 'I', (where >= 2) << 25), put(o + IN_THE_AIR, 'I', pick((0, 0x800)))
        done = m.call(STARTS_FRAME, o, order)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        flag = struct.unpack('<I', m.read(o + IN_THE_AIR, 4))[0] >> 11 & 1
        frames.append((struct.pack('<5if', action, clip, style, where, played[0], bodies.rate), struct.pack('<i', flag)))
        seen[flag] += 1
    print(dict(seen))
    return compare(library, 'in_the_air', [frames], '<5if', '<i', store)


if __name__ == '__main__':
    arguments = [x for x in sys.argv[1:] if '=' not in x]
    stored = next((x.split('=', 1)[1] for x in sys.argv[1:] if x.startswith('store=')), None)
    sys.exit({'break': break_, 'air': air}[arguments[0]](*arguments[1:5], int(arguments[5]), int(arguments[6]), stored))
