#!/usr/bin/env python3
"""A duel (duel_start.h) against the original's functions, with two made-up players, a ball and opponents inside a frame of a match: who begins one and
how (start), out of which action (may; lets: a kick or a tackle), where his hands go on the opponent he leans on (hands), the places and clips of leaning in and of getting between (move), the whole beginning (begin), a frame of a running duel (run), and how he meets the ball
when he breaks away from it (away). Research tool.

usage: duel_check.py start|may|lets|move|begin|run|away|hands <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM2, UC_X86_REG_XMM3

from command_check import MatchFrames, compare, into_a_frame, pesemu
from contact_check import ABILITY, Bodies
from match_frames import PLAYERS
from move_check import GENERATOR

FIRST_STEP, EXPECTED_STEP, SECTION = 0x140776BF0, 0x140A6C6D0, 0x141E5CA20
BEGIN, START_CLIP, FORGET = 0x140780870, 0x1406F0F70, 0x1406EBC10
RUN, LEADS, TURNS, ENDS_WITH, WAY, BREAKS_AWAY, POSE = 0x14077C740, 0x140780E10, 0x141EB56D0, 0x1406EEBB0, 0x140474C40, 0x140780560, 0x1406EE640
MAY_BEGIN, KICK_LETS_GO, CANCEL, FRAME = 0x14077C310, 0x140724820, 0x1406AF8E0, 0x1406E6960
ARM = (0x1406FAF00, 0x1406FB000, 0x1406FB540, 0x1406FB560, 0x1406FAEE0)          # the arm he lays on the opponent
STEPS = (1, 2, 4, 4, 5, 5, 6, 6, 7, 8, 11, 12, 12, 13, 13, 15)
CLIPS = {1: (2275,), 2: (2268, 2291, 3841, 3843, 3842, 3850, 3846, 3847), 4: (2271, 3840), 5: (2279, 2290, 2267), 6: (2270, 2269, 2278, 2281, 2282, 2290), 7: (2275,),
         8: (2268, 2291, 3841, 3842, 3848), 11: (2271,), 12: (2279, 2290, 2267), 13: (2270, 2269, 2278, 2281, 2282, 2283, 2290, 3309), 15: (753, 775, 796)}
SPEED = 14168
LEANING_PLACE, LEANS_AT_FIRST, LEANS_ON = 0x1407780D0, 0x140777B60, 0x140777E00
BETWEEN, SHIELDING, CLIP_BETWEEN = 0x140776570, 0x140777740, 0x140776E10
BODY = '16i6i6f27f'
COMMON = '5i3f' + 2 * BODY + 11 * 'if6f' + '5if4f3fi3f750f'
MISSES, SINCE, STEP, IN_THE_AIR, MIRRORED, SIZE, CLIP = 9316, 10262, 9308, 9312, 9330, 15128, 2784   # of the player's action object
f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
three = lambda *v: tuple(map(f32, v))
around = lambda p, way, far: three(p[0] + math.sin(math.radians(way)) * far, 0, p[2] + math.cos(math.radians(way)) * far)
heading = lambda a, b: math.degrees(math.atan2(b[0] - a[0], b[2] - a[2])) % 360


def path(r: random.Random, start: tuple, way: float, kmh: float, height: float, rate: float) -> list[tuple]:
    """a ball that slows down on the ground or comes down from a height"""
    x, y, z = start[0], height, start[2]
    out, fall, metres = [], r.uniform(-0.05, 0.1) if height > 0.3 else 0.0, kmh / 3.6 / rate
    for _ in range(250):
        out.append(three(x, y, z))
        x, z, metres = x + math.sin(math.radians(way)) * metres, z + math.cos(math.radians(way)) * metres, metres * 0.992
        if height > 0.3:
            fall -= 9.81 / rate / rate
            y += fall
            if y < 0.11: y, fall = 0.11, -fall * 0.5
    return out


def away(m: MatchFrames, r: random.Random, bodies: Bodies, library: str, count: int, call, store: str | None) -> int:
    """the way to the ball, the turn and the touch, with the ball anywhere near him"""
    put, frames, given_step, seen = bodies.put, [], [b''], {}
    ball, record = m.pointer(bodies.registry + 64), m.synthetic('record', 512)
    m.define(record, bytes(512), 'made up', 'made up')
    def own_step(e) -> None: m.write(m.reg('rdx'), given_step[0]); m.reg('rax', m.reg('rdx'))
    def glides(e) -> None:
        first, last = m.pointer(m.reg('rsp') + 0x28), m.pointer(m.reg('rsp') + 0x30)
        seen['glide'] = m.read(m.reg('rdx'), 12) + struct.pack('<i', m.reg('r9') & 0xFFFFFFFF) + m.read(first, 12) + m.read(last, 12)
    m.replace(0x141EB50B0, own_step), m.replace(0x141EB39A0, glides), m.replace(0x141EB3AE0, lambda e: None)
    m.replace(0x141EB34B0, lambda e: seen.update(spin=m.read(m.reg('r8'), 4) + struct.pack('<i', m.reg('r9') & 0xFFFFFFFF)))
    m.mu.ctl_flush_tb()
    bent = collections.Counter()
    for _ in range(count):
        p, clip, mirrored = r.randrange(22), r.choice((753, 775, 796)), r.random() < 0.5
        his, object_ = m.pointer(bodies.registry + 40 * 0xBF + 40 * p), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
        place, facing, way = three(r.uniform(-45, 45), 0, r.uniform(-28, 28)), f32(r.uniform(0, 360)), f32(r.uniform(0, 360))
        step, size = three(r.uniform(-0.15, 0.15), 0, r.uniform(-0.15, 0.15)), f32(r.uniform(0.86, 1.13))
        points = path(r, around(place, r.uniform(0, 360), r.uniform(0, 1.5)), r.uniform(0, 360), r.uniform(0, 30), 0.11, bodies.rate)[:64]
        wanted = around(r.choice((place, points[1])), r.choice((r.uniform(0, 360), way + r.uniform(-20, 20))), r.choice((r.uniform(0, 2), r.uniform(0, 12))))
        for n, q in enumerate(points): put(ball + 136 + 40 * n, '3f', *q)
        put(object_ + 8, '3f', *place), put(object_ + 32, 'f', facing), put(object_ + SIZE, 'f', size), put(object_ + CLIP, 'H', clip), put(object_ + MIRRORED, 'B', mirrored)
        put(object_ + STEP, 'B', 15), put(object_ + 9329, 'B', 0), put(his + 4, 'i', 0), put(his + 8, '3f', *wanted)
        given_step[0] = struct.pack('<3f', *step)
        m.mu.reg_write(UC_X86_REG_XMM3, 0)
        call(BREAKS_AWAY, object_, clip, int(mirrored))
        answer = seen['glide'] + seen['spin'] + m.read(object_ + 3044, 4)
        put(object_ + 3044, 'f', way), m.write(record, bytes(512))
        if not call(0x140776000, 0, object_, record, ball) & 0xFF: sys.exit('no touch')
        if m.read(record, 4) != struct.pack('<i', 6) or m.read(record + 88, 4) != struct.pack('<i', 4): sys.exit('another kind of touch')
        velocity = m.read(record + 156, 12)
        off = (heading((0, 0, 0), struct.unpack('<3f', velocity)) - way + 180) % 360 - 180
        bent['straight' if abs(off) < 0.01 else 'at most' if abs(off) > 9.99 else 'between'] += 1
        flat = [v for q in points for v in q]
        frames.append((struct.pack('<2i3f f3f2f', clip, mirrored, *place, facing, *step, size, bodies.rate) + struct.pack('<192f3ff', *flat, *wanted, way), answer + velocity))
    print(dict(bent))
    return compare(library, 'duel_away', [frames], '<2i9f192f4f', '<3fi6ffif3f', store, near=2e-5)


def hands(m: MatchFrames, r: random.Random, bodies: Bodies, library: str, count: int, call, store: str | None) -> int:
    """the hands he lays on an opponent, with both of them, his collar bones and his hands anywhere near each other"""
    put, pick, frames, seen, made = bodies.put, r.choice, [], collections.Counter(), {}
    def joint(e) -> None: m.write(m.reg('rdx'), struct.pack('<3f', *made['hands'][m.reg('r8') & 0xFF == 18])), m.reg('rax', m.reg('rdx'))
    def collar(e) -> None: m.write(m.reg('rdx'), struct.pack('<4f', *made['collars'].pop(0), 1)), m.reg('rax', m.reg('rdx'))
    def own_step(e) -> None: m.write(m.reg('rdx'), struct.pack('<3f', *made['step'])), m.reg('rax', m.reg('rdx'))
    m.replace(0x141EB51A0, joint), m.replace(0x140A91B80, collar), m.replace(0x141EB50B0, own_step), m.mu.ctl_flush_tb()
    near = lambda p, by: three(*(v + r.uniform(-by, by) for v in p))
    for _ in range(count):
        a = r.randrange(22)
        b = pick([p for p in range(22) if (p > 10) != (a > 10)])
        object_, act = m.pointer(m.pointer(PLAYERS + 8 * a) + 2008), m.pointer(bodies.registry + 6600 + 40 * b)
        layers = [m.pointer(m.pointer(m.pointer(object_ + 2568) + 280) + at) for at in (224, 216)]
        faces, his = f32(r.uniform(0, 360)), f32(r.uniform(0, 360))
        belly = three(r.uniform(-45, 45), r.uniform(0.85, 1.1), r.uniform(-28, 28))
        head, his_belly = near((belly[0], belly[1] + 0.55, belly[2]), 0.12), near(around(belly, faces + r.uniform(-60, 60), r.uniform(0.2, 0.7)), 0.02)
        his_belly = three(his_belly[0], r.uniform(0.85, 1.1), his_belly[2])
        his_head = near((his_belly[0], his_belly[1] + 0.55, his_belly[2]), 0.12)
        beside = lambda way, far, up: three(*(v + w for v, w in zip(around(belly, faces + way, far), (0, belly[1] + up, 0))))
        made.update(hands=[near(beside(way, 0.35, 0.2), 0.2) for way in (40, -40)], collars=[near(beside(way, 0.15, 0.35), 0.08) for way in (90, -90)], step=three(r.uniform(-0.1, 0.1), 0, r.uniform(-0.1, 0.1)))
        leans, holds, led = r.random() < 0.6, [int(r.random() < 0.8) for _ in 'lr'], [near(p, 0.04) for p in made['hands']]
        if leans: holds, led = [1, 1], made['hands']
        put(object_ + 40, 'f', faces), put(object_ + 2872, '3f', *belly), put(object_ + 2956, '3f', *head)
        put(act + 112, '3f', *his_belly), put(act + 196, '3f', *his_head), put(m.pointer(bodies.registry + 40 * 0xBF + 40 * b) + 1368, 'f', his)
        before = [r.randrange(4) for _ in 'lr']
        for at, how, state, to in zip(layers, (11172, 11176), before, led): put(at + 148, 'i', state), put(at + 224, '4f', *to, 0), put(object_ + how, 'i', 11)
        put(object_ + 11148, '6f', 3, 3, 3, 3, 0.6, 0.6), put(object_ + 11180, 'i', b)
        given = struct.pack('<6ff6ff', *belly, *head, faces, *his_belly, *his_head, his) + b''.join(struct.pack('<i9f', h, *c, *n, *t) for h, c, n, t in zip(holds, made['collars'], made['hands'], led)) + struct.pack('<4f', *made['step'], bodies.rate)
        if leans:
            for limb in (3, 2): call(0x1406FAF00, object_, 1, limb, 0, b), call(0x1406FB000, object_, limb, 11)
        for at, one in zip((11172, 11176), holds):
            if not one: put(object_ + at, 'i', 12)
        call(0x1406FBE30, object_)
        answer = b''
        for at, how, one, state in zip(layers, (11172, 11176), holds, before):
            on = one and struct.unpack('<i', m.read(object_ + how, 4))[0] == 11
            if one and on != (struct.unpack('<i', m.read(at + 148, 4))[0] in (1, 2)): sys.exit('the lead of the hand does not follow')
            answer += struct.pack('<i', on) + (m.read(at + 224, 12) if on else bytes(12))
            seen[bool(one), bool(on)] += 1
        frames.append((given, answer))
    print(dict(seen))
    return compare(library, 'duel_hands', [frames], '<14f' + 2 * 'i9f' + '4f', '<' + 2 * 'i3f', store, near=2e-6)


def lets(m: MatchFrames, r: random.Random, bodies: Bodies, library: str, count: int, call, store: str | None) -> int:
    """whether a kick lets go of him for a duel"""
    put, pick, frames, seen, played = bodies.put, r.choice, [], collections.Counter(), [0]
    m.replace(FRAME, lambda e: m.reg('rax', played[0])), m.mu.ctl_flush_tb()
    groups = (1807, 1808, 1809, 1810, 1811, 1812, 1814, 1818, 1819, 1820, 1821, 1822, 1833, 1857, 1865, 2393)
    for _ in range(count):
        object_, action = m.pointer(m.pointer(PLAYERS + 8 * r.randrange(22)) + 2008), pick((8, 9, 10))
        clip, step = pick(groups) if r.random() < 0.3 else r.randrange(1750, 2480), pick((0, 1, 2, 3, 5, 0, 1, 2, 3, 5, 16, 19))
        kind, height, in_the_air = pick((-1, 18, 26, 73, 124, 135, 137)) if r.random() < 0.2 else r.randrange(148), r.randrange(0, 9), r.random() < 0.2
        touch = pick((0, r.randrange(4, 40)))
        played[0] = r.randrange(0, 40) if r.random() < 0.6 else max(0, touch - r.randrange(0, 6))
        put(object_ + 2760, '4B', action, action, 2, 2), put(object_ + CLIP, 'H', clip), put(object_ + 2788, 'H', touch), put(object_ + STEP, 'B', step)
        put(object_ + 10066, 'h', kind), put(object_ + 10068, 'b', height), put(object_ + IN_THE_AIR, 'I', 0x800 * in_the_air)
        may = call(KICK_LETS_GO, m.pointer(object_ + 3136 + 8 * action + 5416), object_, 72) & 0xFF
        frames.append((struct.pack('<6if', clip, step, kind, height, touch - played[0], in_the_air, bodies.rate), struct.pack('<i', may)))
        seen[may, step in (16, 19)] += 1
    print(dict(seen))
    return compare(library, 'duel_lets_go', [frames], '<6if', '<i', store)


def main() -> None:
    mode, library, exe, image, crt, count, seed = sys.argv[1:8]
    store = next((x[6:] for x in sys.argv if x.startswith('store=')), None)
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, pick, rate, registry = bodies.put, r.choice, bodies.rate, bodies.registry
    world = bodies.shared                        # what the function is given first: the match as a player sees it
    lists, ball, info = m.pointer(world + 24), m.pointer(registry + 64), m.pointer(registry + 624)
    pitch = struct.unpack('<6f', m.read(m.pointer(registry + 10920), 24))
    switches = m.call(SECTION, m.pointer(0x1437F4808), 192).rax + 85
    touch = m.pointer(world + 224) + 1574652     # the last touch by a player; the last one of all, at 1574552, may be a post's
    ids = [struct.pack('<Q', m.call(0x140A62FE0, world, p).rax) for p in range(22)]
    target, out, vector, place_at = (m.synthetic(name, 64) for name in ('target', 'answers', 'vector', 'place'))
    order, asks, holds = m.synthetic('order', 2048), m.synthetic('asks', 8), m.synthetic('duel', 64)
    for at, size in ((target, 64), (out, 64), (vector, 64), (place_at, 64), (order, 2048), (holds, 64)): m.define(at, bytes(size), 'made up', 'made up')
    m.define(asks, struct.pack('<Q', order), 'made up', 'made up')

    def call(function: int, *arguments: int) -> int:
        done = m.call(function, *arguments)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        return done.rax

    if mode == 'hands': return hands(m, r, bodies, library, int(count), call, store)
    if mode == 'lets': return lets(m, r, bodies, library, int(count), call, store)
    if mode == 'away': return away(m, r, bodies, library, int(count), call, store)
    whole = lambda at: struct.unpack('<i', m.read(at, 4))[0]
    put(info + 4460, 'i', 1)
    played = [0]                                 # frames of the clip he is in
    m.replace(0x1406E6960, lambda e: m.reg('rax', played[0]))
    started = [b'']                              # the clip that begins: number, mirrored, speed, fade
    did, goes_now, acting, lets_go = {}, [b''], [0], [0]
    if mode == 'may':
        some = m.pointer(m.pointer(PLAYERS) + 2008)
        for answers in {m.pointer(m.pointer(kind) + 112) for n in range(94) if (kind := m.pointer(some + 3136 + 8 * n + 5416))}: m.replace(answers, lambda e: m.reg('rax', lets_go[0]))

    def starts(e) -> None:
        started[0] = struct.pack('<2i', m.reg('rdx') & 0xFFFF, m.reg('r9') & 0xFF) + m.read(m.reg('rsp') + 0x28, 4) + m.read(m.reg('rsp') + 0x30, 4)
        if mode != 'run': return
        put(acting[0] + CLIP, 'H', m.reg('rdx') & 0xFFFF), put(acting[0] + MIRRORED, 'B', m.reg('r9') & 0xFF), m.write(acting[0] + SPEED, started[0][8:12])
        played[0] = 0

    def leads(e) -> None:
        did['to'] = m.read(m.reg('r8'), 12)
        m.write(m.reg('rcx'), goes_now[0])
        return m.reg('rax', m.reg('rcx'))

    if mode in ('begin', 'run'): m.replace(START_CLIP, starts), m.replace(FORGET, lambda e: None)
    if mode == 'run':
        m.replace(LEADS, leads), m.replace(TURNS, lambda e: did.update(facing=m.read(m.reg('rdx'), 4))), m.replace(ENDS_WITH, lambda e: did.update(over=True))
        for function in (BREAKS_AWAY, POSE, *ARM): m.replace(function, lambda e: None)
    m.mu.ctl_flush_tb()

    for _ in range(int(count)):
        which = r.choice((0, 1, 2, 2, 2)) if mode == 'move' else 0 if mode == 'begin' else None
        run_step = r.choice(STEPS) if mode == 'run' else 0
        a = r.randrange(1, 11) + pick((0, 11))
        b = r.randrange(1, 11) + (0 if a > 10 else 11)
        facing, first = r.uniform(0, 360), three(r.uniform(-45, 45), 0, r.uniform(-28, 28))
        scene = pick(('any', 'shields', 'between', 'high', 'beside'))
        apart = around(first, facing + pick((0, 180, 180, r.uniform(-180, 180))) + r.uniform(-40, 40), pick((r.uniform(0.3, 1), r.uniform(0.5, 2.5))))
        rolls, kmh = (facing + pick((0, 180, 180, r.uniform(-180, 180))) + r.uniform(-30, 30)) % 360, pick((0, r.uniform(0, 12), r.uniform(8, 45), r.uniform(20, 90)))
        begins = around(pick((first, apart)), pick((facing, rolls + 180, r.uniform(0, 360))) + r.uniform(-30, 30), pick((r.uniform(0.2, 1.5), r.uniform(0.5, 5), kmh / 3.6 * r.uniform(0.2, 2))))
        if scene == 'shields': rolls, kmh, begins = (facing + r.uniform(-60, 60)) % 360, r.uniform(1, 14), around(first, facing + r.uniform(-90, 90), r.uniform(0.2, 1.6))
        if scene == 'between': rolls, kmh = (facing + 180 + r.uniform(-30, 30)) % 360, r.uniform(9, 46)
        if scene == 'between': begins = around(first, rolls + 180 + r.uniform(-15, 15), kmh / 3.6 * r.uniform(0.2, 0.8))
        if scene in ('shields', 'between') and r.random() < 0.8: apart = around(first, heading(first, begins) + 180 + r.uniform(-80, 80), r.uniform(0.4, 1.6))
        if scene == 'between' and r.random() < 0.5: rolls = (rolls + 180) % 360
        if mode == 'may': kmh = pick((kmh, r.uniform(0, 6)))
        points = path(r, begins, rolls, kmh, r.uniform(1.5, 6) if scene == 'high' else pick((0.11, 0.11, 0.11, r.uniform(1, 5))), rate)
        velocity = three(*((q - p) * rate for p, q in zip(points[0], points[1])))
        for n, p in enumerate(points): put(ball + 136 + 40 * n, '3f', *p)
        lands = pick((0, 0, r.randrange(1, 90)))
        drop = points[lands]
        put(ball + 10568, '3f', *velocity), put(ball + 116, 'i', lands), put(ball + 80, '3f', *drop)
        owner = pick((a, a, b, b, b, 255, 255))
        put(bodies.holder, 'i', owner)
        by = pick((a, b))
        put(touch, 'i', 6), m.write(touch + 4, ids[by])
        on = [int(r.random() < 0.85) for _ in range(5)]
        put(switches, '5B', *on)

        given, at_ball = b'', [pick((a, b, 255)), pick((a, b, 255))]
        for team, player in zip(bodies.teams, at_ball): put(team + 120, 'i', player)
        others = r.sample([p for p in range(22) if (p < 11) != (a < 11) and p != b], 10)
        others.insert(0, b)                      # the nearest one is his opponent
        for p, place in ((a, first), (b, apart)):
            of = lambda table: m.pointer(registry + table + 40 * p)
            his, act, live = of(40 * 0xBF), of(6600), of(40 * 0xF3)
            action = pick((2, 3, 3, 3, 4, 7, 7, 8, 9, 13, 13, 72)) if p == a else pick((2, 3, 4, 4, 4, 5, 7, 7, 8, 10, 13, 15, 16, 72, 72, 72))
            if r.random() < 0.02: action = r.randrange(94)
            if which in (0, 1) and p == b and action in (16, 17): action = 15      # nobody leans on a man on the ground: the original takes the next one
            step_no, kind, work = pick((1, 4, 5, 6, 6, 7, 11, 12, 13, 13, 15, 16)), pick((0, 0, 1, 3, 5, 7, 8)), pick((0, 2, 5, 5, 5, 5, 17, 37, 43, 52))
            if scene == 'shields' and p == a: action = pick((4, 4, 7, 7, 72))
            if scene in ('between', 'high'): work = pick((5, 5, 5, 2))
            if scene == 'between': action = pick((3, 3, 3, 2, 7))
            if mode == 'may' and p == a: action = pick((0, 2, 3, 4, 5, 7, 7, 7, 7, 8, 9, 10, 13, 13, 16, 18, 21))
            if run_step and p == a: action, step_no = 72, run_step
            if run_step in (4, 5) and p == b and r.random() < 0.5: action, step_no = 72, pick((1, 2, 2, 7, 8))
            frame = r.randrange(30)
            meets, clip = pick((0, max(0, frame + r.randint(-9, 20)))), pick((r.randrange(1, 4389), 1219))
            if mode == 'may' and p == a and r.random() < 0.5: clip = pick((3509, 3509, 3513, 2957, 2958))
            if run_step and p == a: clip, frame = pick(CLIPS[run_step]), pick((r.randrange(12), r.randrange(60)))
            if run_step in (1, 2) and p == b and clip == 1219: clip = 1220                  # step 10, which the port does not have
            gait, use, asked, wants, since = pick((0, 1, 1, 2, 3, 5)), pick((0, 1, 2, 5, 13, 13)), pick((3, 8, 72)), pick((0, 3, 72)), r.randrange(0, 20)
            closed = min(255, since + pick((0, r.randrange(26), r.randrange(60))))
            if scene == 'shields': closed = min(closed, since + r.randrange(28))
            upright, falls, size = r.random() < 0.96, r.random() < 0.03, r.uniform(0.9, 1.1)
            chest, near_way = r.random() < 0.97, scene in ('high', 'between', 'shields') and r.random() < 0.8
            faces = f32((facing + r.uniform(-1, 1) * (70 if near_way else pick((5, 60, 100, 180))) if p == b else facing) % 360)
            turned = f32((faces + r.uniform(-1, 1) * pick((5, 40))) % 360)
            goes, speed = (faces + pick((0, 0, 180, r.uniform(-180, 180))) + r.uniform(-20, 20)) % 360, pick((0, r.uniform(0, 8), r.uniform(0, 8 if near_way else 26))) / 3.6 / rate
            step, moves = three(math.sin(math.radians(goes)) * speed, 0, math.cos(math.radians(goes)) * speed), three(*(lambda w: (math.sin(w), 0, math.cos(w)))(math.radians(pick((goes, faces, faces + 180)) + r.uniform(-20, 20))))
            wanted = around(place, pick((faces, heading(place, begins), r.uniform(0, 360))) + r.uniform(-30, 30), pick((r.uniform(0, 1), r.uniform(0, 4), r.uniform(2, 9))))
            limbs = [three(place[0] + r.uniform(-0.5, 0.5), r.uniform(0, 1.2), place[2] + r.uniform(-0.5, 0.5)) for _ in 'rlhH'] + [three(place[0] + r.uniform(-0.1, 0.1), size * (0.6 if chest else 0.4), place[2] + r.uniform(-0.1, 0.1))]
            contact = pick((255, a + b - p, a + b - p, a + b - p)) if run_step else pick((255, a + b - p))
            if p == a: own_target = wanted
            put(his + 1364, 'f', faces), put(his + 1368, 'f', turned), put(his + 1372, '3f', *place), put(his + 1396, '3f', *step), put(his + 1488, 'i', work), put(his + 1552, 'i', contact)
            put(his + 1600, '3f', *moves), put(his + 1633, 'B', upright), put(his + 4, 'i', 0), put(his + 8, '3f', *wanted), put(his + 1456, 'i', 0), put(his + 1612, '3f', 0, 0, 0)
            put(act + 1, 'B', action), put(act + 3, 'B', wants), put(act + 8, 'Q', 0x2000 * falls), put(act + 24, '3H', clip, frame, meets), put(act + 44, 'B', since), put(act + 46, 'B', closed)
            put(act + 48, 'B', step_no), put(act + 60, 'B', use), put(act + 64, 'B', gait), put(act + 68, 'B', kind), put(act + 88, 'f', size)
            put(act + 196, '3f', 0, size * 1.6, 0)
            for at, limb in zip((160, 148, 184, 172, 112), limbs): put(act + at, '3f', *limb)
            put(live + 20, 'i', asked), put(live + 0x70 + 40, 'B', r.randint(40, 99))
            object_, mirrored = m.pointer(m.pointer(PLAYERS + 8 * p) + 2008), r.random() < 0.5
            put(object_ + 8, '3f', *place), put(object_ + 20, '3f', *(q - v for q, v in zip(place, step))), put(object_ + 32, 'f', faces), put(object_ + 40, 'f', turned)
            put(object_ + CLIP, 'H', clip), put(object_ + STEP, 'B', step_no if action == 72 else 0), put(object_ + MIRRORED, 'B', mirrored)
            strong = m.call(ABILITY, object_, 40).rax & 0xFF
            if p == a: object_a, played[0], action_a = object_, frame, action
            # the lists the decisions keep: how far from the ball, which way it is, and who is nearest
            far = f32(r.uniform(0, 2 if mode == 'may' else 30))
            rank = r.randrange(1, 5)
            nearest = r.random() < 0.5
            put(lists + 149438 + p, 'B', rank), put(lists + 149264 + 8 * (11 * (p > 10) + rank), 'f', far), put(lists + 149260 + 88 * (p > 10), 'i', p if nearest else 99)
            to_ball = f32((heading(begins, place) + r.uniform(-1, 1) * pick((0, 30))) % 360)
            if scene == 'between' and r.random() < 0.4: to_ball = f32((rolls + r.uniform(-50, 50)) % 360)
            put(lists + 149460 + 4 * p, 'f', to_ball)
            put(vector, '3f', *place), put(place_at, '3f', *(apart if p == a else first)), m.call(WAY, vector, vector + 16, place_at)
            m.write(lists + 141524 + 88 * p + 4 * (a + b - p) + 5800, m.read(vector + 16, 4))
            m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', f32(0.6944444) / rate))[0])
            m.call(EXPECTED_STEP, his, vector)
            expected = struct.unpack('<3f', m.read(vector, 12))
            way = heading((0, 0, 0), expected)
            moving = math.degrees(math.atan2(moves[0], moves[2])) % 360
            given += struct.pack('<16i', p, action, step_no, kind, work, clip, frame, meets, gait, use, asked, wants, closed - since, contact, closed, strong)
            given += struct.pack('<6i6f', upright, chest, falls or action in (15, 16, 17), nearest, at_ball[p > 10] == p, mirrored, faces, turned, moving, to_ball, far, way) + b''.join(struct.pack('<3f', *v) for v in (place, step, *limbs, expected, wanted))
        wanted, destination = (own_target if r.random() < 0.4 else around(first, pick((heading(first, begins), heading(first, apart), r.uniform(0, 360))) + r.uniform(-40, 40), pick((r.uniform(0, 1), r.uniform(0, 4), r.uniform(2, 9)))) for _ in 'wd')
        put(target, '3f', *wanted)
        if run_step and action in (16, 17) and owner == a: owner = 255; put(bodies.holder, 'i', owner)   # with nobody left on his feet the original waits
        apart_now = (first[0] - apart[0]) ** 2 + (first[2] - apart[2]) ** 2
        for n, q in enumerate(others):
            put(lists + 142924 + 200 * a + 8 * ((11 if a < 11 else 0) + n), 'if', q, apart_now + n)
            if q == b:
                given += struct.pack('<if6f', b, to_ball, *apart, *step)
                continue
            his, stands, runs, turns = m.pointer(registry + 40 * 0xBF + 40 * q), around(begins, r.uniform(0, 360), r.uniform(1, 8) if r.random() < 0.05 else r.uniform(8, 40)), three(r.uniform(-0.1, 0.1), 0, r.uniform(-0.1, 0.1)), f32(r.uniform(0, 360))
            put(his + 1372, '3f', *stands), put(his + 1396, '3f', *runs), put(lists + 149460 + 4 * q, 'f', turns)
            given += struct.pack('<if6f', q, turns, *stands, *runs)
        pressed, hurries, since_duel, size = r.random() < 0.3, r.random() < 0.08, pick((r.randrange(54), r.randrange(256))), f32(r.uniform(0.86, 1.13))
        put(object_a + SINCE, 'B', since_duel), put(object_a + SIZE, 'f', size), put(object_a + IN_THE_AIR, 'I', 0x10000000 * pressed)
        given = struct.pack('<5i3f', *on, *wanted) + given + struct.pack('<5i5f', owner, by, pressed, hurries, since_duel, size, rate, pitch[0], pitch[1], pitch[5]) + struct.pack('<3fi3f', *velocity, lands, *drop) + b''.join(struct.pack('<3f', *p) for p in points)
        put(out, '4if', -1, 0, 0, 0, 0)
        if mode == 'run':
            seed_now, touches, since_touch, how, speed, in_play = r.randrange(2**31), pick((0, 0, 1)), r.randrange(40), r.randrange(4, 9), pick((1.0, f32(1.2))), r.random() < 0.98
            reaction = pick((0, 0, r.randrange(1, 30)))
            put(bodies.teams[a > 10] + 1700 + 4 * (a % 11), 'i', reaction)
            goes_now[0], acting[0] = struct.pack('<3f', *around((0, 0, 0), facing + r.uniform(-90, 90), r.uniform(0, 0.12))), object_a
            given = struct.pack('<I4ifi', seed_now, touches, since_touch, how, reaction, speed, in_play) + goes_now[0] + given
            put(object_a + GENERATOR, 'I', seed_now), put(object_a + MISSES, 'i', touches), put(object_a + SPEED, 'f', speed)
            put(touch, 'i', how), put(touch + 16, 'i', whole(info + 4504) - since_touch), put(info + 4460, 'i', 1 if in_play else 2)
            put(order + 32, '3f', *wanted), put(order + 60, '3f', *destination), put(order + 92, 'i', 4 if hurries else pick((0, 1, 2, 3)))
            put(holds + 16, 'i', 0), did.clear(), started.__setitem__(0, None)
            for q in others[1:]: put(m.pointer(registry + 6600 + 40 * q) + 1, 'B', 16)       # when his opponent is on the ground nobody else counts
            call(RUN, holds, object_a, asks)
            step, over, begun = m.read(object_a + STEP, 1)[0], 'over' in did or whole(holds + 16) == 2, started[0]
            answer = struct.pack('<2i', over, step if begun else 0) + (begun or bytes(16)) + struct.pack('<i', 'to' in did) + did.get('to', bytes(12)) + struct.pack('<i', 'facing' in did) + did.get('facing', bytes(4))
            answer += struct.pack('<i', whole(object_a + MISSES) - touches) + m.read(object_a + GENERATOR, 4)
            seen[run_step, 'over' if over else step if begun else 'goes on'] += 1
        elif mode == 'begin':
            seed_now = r.randrange(2**31)
            given = struct.pack('<3fI', *destination, seed_now) + given
            put(object_a + GENERATOR, 'I', seed_now), put(object_a + STEP, 'B', 0)
            put(order + 32, '3f', *destination), put(order + 60, '3f', *wanted), put(order + 92, 'i', 4 if hurries else pick((0, 1, 2, 3))), put(order + 1848, 'B', 0x40 * pressed)
            put(holds + 8, 'i', 0), call(BEGIN, holds, object_a, asks)
            step, way = m.read(object_a + STEP, 1)[0], whole(holds + 8)
            answer = struct.pack('<2i', step, way) + started[0] + m.read(object_a + GENERATOR, 4)
            if step == 16: continue              # none begins
            seen[step, *struct.unpack('<2i', started[0][:8])] += 1
        elif mode == 'may':
            lets_go[0] = int(r.random() < 0.7)
            whose = given[5 * 4 + 12:][:64]
            _, action, _, _, _, clip, frame, meets, *_, before = struct.unpack('<12i', whose[:48])
            put(object_a + 2760, '4B', action, action, 2, before), put(object_a + 2788, 'H', meets)
            given, answer = struct.pack('<i', lets_go[0]) + given, struct.pack('<i', call(MAY_BEGIN, m.pointer(object_a + 3136 + 8 * 72 + 5416), object_a) & 0xFF)
            seen[action, lets_go[0], answer[0]] += 1
        elif mode == 'start':
            answer = struct.pack('<2i', call(FIRST_STEP, world, a, target, int(pressed), int(hurries), out) & 0xFF, whole(out))
            seen[struct.unpack('<2i', answer)] += 1
        else:
            seed_now = r.randrange(2**31)
            step, frames_on = (0, 0) if which < 2 else pick(((6, 21), (11, 7), (12, 7), (12, 21)))
            given = struct.pack('<3iI', which, step, frames_on, seed_now) + given
            put(object_a + GENERATOR, 'I', seed_now), put(object_a + MISSES, 'i', 0), put(place_at, '3f', *wanted)
            if which < 2:
                call(LEANING_PLACE, place_at, object_a, target, out + 12)
                flag = m.read(out + 12, 1)[0]
                call((LEANS_AT_FIRST, LEANS_ON)[which], object_a, place_at, *((target,) if which == 0 else ()), out, out + 4, out + 8)
            else:
                call(BETWEEN if step == 6 else SHIELDING, place_at, world, a, b, *((target,) if step == 6 else ()), frames_on, out + 12)
                put(out + 8, 'i', step)
                call(CLIP_BETWEEN, object_a, target, place_at, out, out + 4, out + 8, out + 16)
                flag = whole(object_a + MISSES)
            clip, new_step = whole(out), whole(out + 8)
            fade = m.read(out + 16, 4) if which == 2 else struct.pack('<f', 0.2)
            if clip == -1: new_step, fade = 16, struct.pack('<f', 0.2)
            answer = struct.pack('<3i', new_step, clip, m.read(out + 4, 1)[0]) + fade + struct.pack('<i', flag) + m.read(object_a + GENERATOR, 4) + m.read(place_at, 12)
            seen[which, step, new_step, clip] += 1
        frames.append((given, answer))
    print(dict(sorted(seen.items(), key=str)))
    if mode == 'may': return compare(library, 'duel_may', [frames], '<i' + COMMON, '<i', store)
    if mode == 'start': return compare(library, 'duel_start', [frames], '<' + COMMON, '<2i', store)
    if mode == 'run': return compare(library, 'duel_run', [frames], '<I4ifi3f' + COMMON, '<4i2fi3fifiI', store)
    if mode == 'begin': return compare(library, 'duel_begin', [frames], '<3fI' + COMMON, '<4i2fI', store)
    return compare(library, 'duel_move', [frames], '<3iI' + COMMON, '<3ifiI3f', store)


if __name__ == '__main__': main()
