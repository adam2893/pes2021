#!/usr/bin/env python3
"""The taker of a penalty (penalty_kick.h) against the original's functions inside a running frame, with made-up sticks, takers and places.
Research tool (docs/me/slice-c.md).

usage: penalty_kick_check.py <aim|stand|strike> <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]
aim:    penalty_aim against 0x1408ABC30. The original counts the stick from the user's screen, the port from the pitch: the attacking direction is his 180 degrees.
stand:  penalty_stand against 0x140782930.
strike: penalty_strike against 0x140782E00, with what it asks of the clip, the glide and the turn as its result.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM2, UC_X86_REG_XMM3

from command_check import MatchFrames, compare, into_a_frame
from contact_check import Bodies
from duel_check import CLIP, MIRRORED, SIZE, STEP, f32, three
from match_frames import PLAYERS

AIM, STAND, STRIKE = 0x1408ABC30, 0x140782930, 0x140782E00
ABILITY, NUMBER, STYLE, PERSONAL = 0x1406E6660, 0x1406EA7B0, 0x1406EA760, 0x1406B3910
MEAN_STEP, CANCEL, START_CLIP, GLIDE, SPIN, GOES, PART, ENDS = 0x141EB50B0, 0x1406AF8E0, 0x1406F0F70, 0x141EB39A0, 0x141EB35A0, 0x141EB3AE0, 0x1406F02F0, 0x1406EEBB0
CONSTANTS, SECTION, PENALTY_SECTION = 0x1437F4808, 0x141E5CA20, 54
COMMAND, ASKED_WAY, AT_TOUCH, FACING = 11208, 3044, 10396, 32   # of the player's action object
LEFT_FOOTED = 52
KINDS = ('aim', 'stand', 'strike')


def aim(m: MatchFrames, r: random.Random, bodies: Bodies, count: int, seen) -> tuple:
    """near: nothing; directions are multiples of 1/64 degree, so that both ways of counting them are exact"""
    section, pitch = m.call(SECTION, m.pointer(CONSTANTS), PENALTY_SECTION).rax, m.pointer(bodies.registry + 10920)
    goal = struct.unpack('<17f', m.read(pitch, 68))
    from_bar, = struct.unpack('<f', m.read(section + 44, 4))
    from_post, = struct.unpack('<f', m.read(section + 52, 4))
    out, half = m.synthetic('aim', 64), m.synthetic('reference', 64)
    m.define(out, bytes(64), 'made up', 'made up'), m.define(half, struct.pack('<f', 180) + bytes(60), 'made up', 'made up')
    frames, bits = [], lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
    for _ in range(count):
        screen = r.choice((r.randrange(0, 360 * 64) / 64, float(r.randrange(0, 360, 5)), float(r.choice((85, 90, 95, 175, 180, 185, 265, 270, 275, 355, 0, 5)))))
        strength, side = f32(r.choice((0, 1, r.random(), r.random()))), r.choice((1.0, -1.0))
        m.mu.reg_write(UC_X86_REG_XMM3, bits(screen))
        done = m.call(AIM, 0, out, 0, 0, bits(strength), half, bits(side))
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        pitch_way = (screen - 180 + (90 if side > 0 else 270)) % 360
        got = struct.unpack('<3f', m.read(out, 12))
        seen['high' if got[1] > goal[3] / 2 + 0.2 else 'low' if got[1] < goal[3] / 2 - 0.4 else 'middle'] += 1
        frames.append((struct.pack('<10f', pitch_way, strength, side, goal[0], goal[2], goal[3], goal[15], goal[16], from_bar, from_post), struct.pack('<3f', *got)))
    return frames, '<10f', '<3f'


def takers(m: MatchFrames) -> list:
    """the players who have a run-up of their own"""
    table = m.call(PERSONAL).rax
    entries = [struct.unpack('<2I', m.read(at, 8)) for at in struct.unpack('<16Q', m.read(table + 0x290, 128)) if at != 0]
    return [(w & 0x1FFFF) - 1 for w, _ in entries if w & 0x1FFFF]


def stand(m: MatchFrames, r: random.Random, bodies: Bodies, count: int, seen) -> tuple:
    numbers, made = takers(m), {}
    print('players with their own movements:', len(numbers))
    def ability(e) -> None:
        if m.reg('rdx') & 0xFFFFFFFF != LEFT_FOOTED: sys.exit('another ability was asked for')
        m.reg('rax', made['left'])
    m.replace(ABILITY, ability), m.replace(NUMBER, lambda e: m.reg('rax', made['number'])), m.replace(STYLE, lambda e: m.reg('rax', made['style'])), m.mu.ctl_flush_tb()
    o, out, ball = m.pointer(m.pointer(PLAYERS) + 2008), m.synthetic('stand', 64), m.synthetic('ball', 64)
    for at in (out, ball): m.define(at, bytes(64), 'made up', 'made up')
    frames = []
    for _ in range(count):
        made.update(number=r.choice((r.choice(numbers or [1]), r.randrange(1, 130000))), style=r.randrange(7), left=r.randrange(2))
        size, place, way = f32(r.uniform(0.8611, 1.1389)), three(r.choice((41.56, -41.56, r.uniform(-50, 50))), 0.10868593, r.choice((0, r.uniform(-30, 30)))), f32(r.choice((90, 270, r.uniform(-360, 720))))
        bodies.put(o + SIZE, 'f', size), bodies.put(ball, '4f', *place, way)
        done = m.call(STAND, 0, o, out, out + 12, ball)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        seen['his own' if made['number'] in numbers else 'by style'] += 1
        frames.append((struct.pack('<Iii5f', made['number'], made['style'], made['left'], size, *place, way), m.read(out, 16)))
    return frames, '<Iii5f', '<4f'


def strike(m: MatchFrames, r: random.Random, bodies: Bodies, count: int, seen) -> tuple:
    made, got = {}, {}
    put, pick, o, a3 = bodies.put, r.choice, m.pointer(m.pointer(PLAYERS) + 2008), m.synthetic('asks', 4096)
    ball = m.pointer(bodies.registry + 64)
    m.define(a3, bytes(4096), 'made up', 'made up'), put(a3 + 2160, 'Q', ball)
    single = lambda reg: struct.unpack('<f', struct.pack('<I', m.mu.reg_read(reg) & 0xFFFFFFFF))[0]
    def own_step(e) -> None: m.write(m.reg('rdx'), struct.pack('<3f', *made['step'])); m.reg('rax', m.reg('rdx'))
    def glides(e) -> None:
        got.update(to=m.read(m.reg('rdx'), 12), frames=m.reg('r9') & 0xFFFF, first=m.read(m.pointer(m.reg('rsp') + 0x28), 12), last=m.read(m.pointer(m.reg('rsp') + 0x30), 12))
    m.replace(MEAN_STEP, own_step), m.replace(GLIDE, glides), m.replace(GOES, lambda e: None), m.replace(PART, lambda e: None), m.replace(ENDS, lambda e: None)
    m.replace(SPIN, lambda e: got.update(spin=(m.reg('r9') & 0xFFFF, single(UC_X86_REG_XMM2)))), m.replace(STYLE, lambda e: m.reg('rax', made['style']))
    m.replace(START_CLIP, lambda e: got.update(clip=m.reg('rdx') & 0xFFFF))
    # He is always late enough in his run-up to strike.
    m.replace(CANCEL, lambda e: m.reg('rax', 0)), m.mu.ctl_flush_tb()
    frames = []
    for _ in range(count):
        got.clear()
        made['style'], size, mirrored, side = r.randrange(7), f32(r.uniform(0.8611, 1.1389)), r.randrange(2), pick((1, -1))
        # About where the recorded taker is when he strikes, seen from the ball; mirrored for a left foot and turned round for the other goal.
        spread = pick((0.05, 0.25, 0.6))
        x, z, speed, facing, way = -2.26 + r.uniform(-spread, spread), -1.02 + r.uniform(-spread, spread), r.uniform(12, 24), 70 + r.uniform(-15, 15), r.uniform(-10, 10)
        step = (speed / 3.6 / bodies.rate * v for v in (0.93, 0.37))
        step = [v + r.uniform(-0.01, 0.01) for v in step]
        if mirrored: z, facing, step[1] = -z, 180 - facing, -step[1]
        if side < 0: x, z, facing, step = -x, -z, facing + 180, [-v for v in step]
        spot = three(side * 41.56 + pick((0, r.uniform(-20, 5))), 0.10868593, pick((0, r.uniform(-20, 20))))
        place, facing, made['step'] = three(spot[0] + x, 0, spot[2] + z), f32(facing + pick((0, 0, 0, 360, -360))), three(step[0], 0, step[1])
        aim_at = three(side * 52.56, pick((-1.0, r.uniform(0, 2.4), r.uniform(0, 2.4), 0.9, 1.3)), r.uniform(-3.6, 3.6))
        power, direction, through = f32(pick((r.randrange(128) / 127, 0.3, 0.45, 0.55, 0.65, 0.8, 0.85))), f32(r.uniform(-10, 370)), pick((0, 0, 0, 1, 2))
        put(ball + 136, '3f', *spot)
        put(o + 8, '3f', *place), put(o + FACING, 'f', facing), put(o + SIZE, 'f', size), put(o + MIRRORED, 'B', mirrored), put(o + STEP, 'B', 1), put(o + CLIP, 'H', 2927)
        put(o + COMMAND, '3f', direction, 1, power), put(o + COMMAND + 44, '3f', *aim_at), put(o + COMMAND + 330, 'B', through)
        done = m.call(STRIKE, 0, o, a3)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        given = struct.pack('<5f3i12f', direction, power, *aim_at, through, made['style'], mirrored, *spot, *place, facing, *made['step'], size, bodies.rate)
        if 'clip' not in got: answer = bytes(44)
        else:
            if got['frames'] != got['spin'][0] or got['first'] != struct.pack('<3f', *made['step']): sys.exit('the glide and the turn differ')
            x, z, turned = struct.unpack('<3f', m.read(o + AT_TOUCH, 12))
            if struct.pack('<2f', x, z) != got['to'][:4] + got['to'][8:]: sys.exit('another place')
            answer = struct.pack('<3i', 1, got['clip'], got['frames'] - 1) + got['to'] + got['last'] + struct.pack('<f', turned) + m.read(o + ASKED_WAY, 4)
        seen[got.get('clip', 'does not reach it')] += 1
        frames.append((given, answer))
    return frames, '<5f3i12f', '<3i8f'


def check(kind: str, library: str, exe: str, image: str, crt: str, count: int, seed: int, store: str | None) -> int:
    m, r, seen = MatchFrames(exe, image, crt), random.Random(seed), collections.Counter()
    into_a_frame(m)
    frames, given, result = {'aim': aim, 'stand': stand, 'strike': strike}[kind](m, r, Bodies(m, r), count, seen)
    print(dict(seen.most_common()))
    return compare(library, 'penalty_' + kind, [frames], given, result, store)


if __name__ == '__main__':
    arguments = [x for x in sys.argv[1:] if '=' not in x]
    stored = next((x.split('=', 1)[1] for x in sys.argv[1:] if x.startswith('store=')), None)
    if len(arguments) != 7 or arguments[0] not in KINDS: sys.exit(__doc__)
    sys.exit(check(*arguments[:5], int(arguments[5]), int(arguments[6]), stored))
