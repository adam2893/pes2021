#!/usr/bin/env python3
"""What a goalkeeper changes in a save while it runs (save_change.h) against the original's rules 0x1407682E0, 0x140766190, 0x140766520 and 0x140753180 with 0x140761060, with made-up saves, players and balls inside a frame of a
match. Research tool.

usage: save_change_check.py aims|scoops|again|after|pulls <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2, UC_X86_REG_XMM3

from command_check import MatchFrames, compare, into_a_frame, pesemu
from contact_check import Bodies
from duel_check import CLIP, SIZE, around, f32, path, three
from match_frames import PLAYERS

RULES = {'aims': 0x1407682E0, 'scoops': 0x140766190, 'again': 0x140766520, 'after': 0x140766520, 'pulls': 0x140753180}
KINDS = {'aims': (61, 61, 61, 56, 56, 58), 'scoops': (60, 60, 60, 60, 58), 'again': (56, 56, 57, 58, 58, 58, 60, 59, 61), 'after': (56, 57, 58, 58, 61, 61), 'pulls': (56, 56, 57, 58)}
IN_HANDS, STRIDE, SAVE, GENERATOR = 9312, 12384, 14208, 13008 + 16
GIVEN = '<4i4i4i3i7i9i5iI' + '10fi' + 14 * '3f' + '4f' + 11 * '2i3f3f3f' + '3f' + '750f'
RESULT = '<2i4fifi9ff3i3i3iiI'
SIDEWAYS = (1312, 1313, 1314, 1381, 1319, 1320, 1323, 1326, 1327, 1328, 1329, 1330, 1331, 1335, 1336, 1338, 1339, 1348, 1319, 1320)


def check(which: str, library: str, exe: str, image: str, crt: str, count: int, seed: int, store: str | None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(seed)
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen, made, got = Bodies(m, r), [], collections.Counter(), {}, {}
    put, pick, u, rate, registry, shared = bodies.put, r.choice, r.uniform, bodies.rate, bodies.registry, bodies.shared
    lists, ball, info, pitch = m.pointer(shared + 24), m.pointer(registry + 64), m.pointer(registry + 624), struct.unpack('<4f', m.read(m.pointer(registry + 10920), 16))
    save, order, touch, asked = (m.synthetic(name, 4096) for name in ('save', 'order', 'touch', 'request'))
    for at in (save, order, touch, asked): m.define(at, bytes(4096), 'made up', 'made up')
    put(order, 'Q', asked)
    touches = {}
    def touch_of(clip: int) -> float:
        if clip not in touches: m.call(0x1406B0720, m.call(0x1406B0ED0).rax, clip, 0, 0), touches.update({clip: single(UC_X86_REG_XMM0)})
        return touches[clip]
    single = lambda register: struct.unpack('<f', struct.pack('<I', m.mu.reg_read(register) & 0xFFFFFFFF))[0]
    real = lambda at: struct.unpack('<f', m.read(at, 4))[0]
    place_at = lambda at: struct.unpack('<3f', m.read(at, 12))
    small = lambda v: struct.unpack('<h', struct.pack('<H', v & 0xFFFF))[0]
    whole64 = lambda at: struct.unpack('<Q', m.read(at, 8))[0]
    whole = lambda at: struct.unpack('<i', m.read(at, 4))[0]
    def answer(value: float) -> None: m.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', value))[0])
    def vector(value: tuple) -> None: at = m.reg('rdx'); put(at, '3f', *value), m.reg('rax', at)
    def begun(e) -> None:
        sp, at = m.reg('rsp'), m.reg('rcx')
        got.update(clip=m.reg('rdx') & 0xFFFF, mirrored=m.reg('r9') & 0xFF, begins=single(UC_X86_REG_XMM2), speed=real(sp + 0x28), fade=real(sp + 0x30))
        put(at + 9330, 'B', got['mirrored'])
    def glides(e) -> None: sp = m.reg('rsp'); got.update(glide=(small(m.reg('r9')), *place_at(m.reg('rdx')), *place_at(m.pointer(sp + 0x28)), *place_at(m.pointer(sp + 0x30))))
    def lifts(e) -> None: got.update(lift=(single(UC_X86_REG_XMM1), small(m.reg('r8')), small(m.reg('r9')), small(whole(m.reg('rsp') + 0x28))))
    def ends(e) -> None: got[{1064: 'no_glide', 1176: 'no_lift', 1232: 'no_spin'}[m.reg('rcx') - made['object']]] = 1
    m.replace(0x141EB51A0, lambda e: vector(made['joints'][m.reg('r8') & 0xFF])), m.replace(0x141EB50B0, lambda e: vector(made['step' if m.reg('r8') & 0xFF == 1 else 'recent']))
    m.replace(0x1406F0F70, begun), m.replace(0x1406F4E60, lambda e: got.update({'paced': single(UC_X86_REG_XMM1)} | ({'speed': single(UC_X86_REG_XMM1)} if 'clip' in got else {}))), m.replace(0x141EB39A0, glides), m.replace(0x141EB3830, lifts)
    m.replace(0x141EB35A0, lambda e: got.update(spin=(m.reg('r9') & 0xFFFF, single(UC_X86_REG_XMM2)))), m.replace(0x141EB34B0, lambda e: got.update(spin=(m.reg('r9') & 0xFFFF, real(m.reg('r8')))))
    m.replace(0x141EB3AE0, lambda e: None), m.replace(0x1406F0380, lambda e: None)
    m.replace(0x140A3E190, lambda e: m.reg('rax', touch)), m.replace(0x140A62EA0, lambda e: m.reg('rax', made['toucher']))
    m.replace(0x1407516E0, lambda e: m.reg('rax', made['leaves'])), m.replace(0x14074C930, lambda e: m.reg('rax', made['calm'])), m.replace(0x1406E7A60, lambda e: answer(made['side']))
    if which == 'pulls': m.replace(0x140477130, lambda e: answer(made['goes'][m.reg('rcx')])), m.replace(0x1406E9800, lambda e: vector((0.0, 0.0, 0.0)))
    keeper = m.pointer(m.pointer(PLAYERS) + 2008)
    for number, value in ((5, 'kind'), (7, 'played')): m.replace(m.pointer(m.pointer(keeper + 2744) + 8 * number), lambda e, value=value: m.reg('rax', made[value]))
    m.replace(m.pointer(m.pointer(keeper + 2752) + 32), lambda e: answer(made['kmh']))
    for at in {0x141EB33C0} | {m.pointer(m.pointer(keeper + where) + 8) for where in (1064, 1176, 1232)}: m.replace(at, ends)
    m.mu.ctl_flush_tb()
    for _ in range(count):
        got.clear()
        me = r.randrange(22)
        o = m.pointer(m.pointer(PLAYERS + 8 * me) + 2008)
        kind, size, facing, mirrored = pick(KINDS[which]), f32(r.randint(180, 205) / 180), f32(u(0, 360)), r.random() < 0.5
        clips = {'aims': SIDEWAYS, 'scoops': (1657, 1658, 1622, 1624, 1679, 1550), 'again': (1361, 1362, 1374, 1375, 1370, 1329, 1405, 1500, 1520, 1600), 'after': (1329, 1329, 1361, 1374, 1600), 'pulls': (1370, 1371, 1372, 1376, 1377, 1378, 1379, 1380, 1382, 1384, 1386, 1941, 1942, 1943) + 5 * (1936, 1944, 1939, 1937, 1945, 1940)}[which]
        clip = pick(clips) if r.random() < 0.95 else r.randrange(1300, 2100)
        now = r.randrange(1000, 9000)
        since, played = r.randrange(0, 25), r.randrange(0, 26)
        began = now - since
        touch_after, before = r.randrange(1, 40), pick((0, 0, r.randrange(0, 12)))
        until = since + (r.randrange(-4, 3) if r.random() < 0.3 else r.randrange(1, 30))
        whole_save = max(0, until)
        toucher, kind_of_touch = pick((me, (me + 11) % 22, (me + 1) % 22, 255)), pick((5, 5, 6, 6, 3, 8))
        touched_before = began - r.randrange(0, 4)
        touched = pick((touched_before, touched_before + 1, now, now - 1, now - 2, began, began + 1))
        penalty = r.random() < 0.1
        reach, height, depth = r.randrange(0, 6) if r.random() < 0.6 else pick((0, 0, 1)), pick((0, 1, 1, 2, 3, 4, 7, 8, 9, 10, 12)), pick((0, 1, 2, 2, 2))
        late, ground, out_of_run, aimed = r.random() < 0.3, r.random() < 0.2, r.random() < 0.04, r.random() < 0.25
        hurries, turned = r.random() < 0.1, r.random() < 0.3
        leaves_save, holds = r.random() < 0.3, r.random() < 0.6
        seconds = f32(pick((u(0.02, 0.15), u(0.02, 0.15), u(0.2, 0.4), u(0, 1))))
        speed, paced = f32(u(0.7, 1.3)), f32(u(0.7, 1.3))
        kmh = f32(pick((u(0, 5), u(10, 14), u(16, 26), u(0, 30))))
        line, half, bar, side = pitch[0], pitch[2], pitch[3], pick((1.0, -1.0))
        place = three(-side * (line - pick((u(-0.3, 1), u(0, 4), u(0, 14)))), 0, u(-half - 1, half + 1) if r.random() < 0.8 else u(-18, 18))
        local = lambda x, y, z: (lambda a: three(place[0] + x * math.cos(a) + z * math.sin(a), y, place[2] - x * math.sin(a) + z * math.cos(a)))(math.radians(facing))
        tall = {0: 0.3, 1: 0.8, 2: 1.0}.get(height, 0.25 * height)
        meets = local(u(-1.6, 1.6) if reach else u(-0.4, 0.4), f32(max(0.11, tall + u(-0.2, 0.2))), u(-0.3, 1.5))
        near = r.random() < 0.6
        hands = tuple(f32(v + (u(-0.15, 0.15) if near else u(-1, 1))) for v in meets)
        wanted = three(place[0] + u(-0.8, 0.8), u(-0.2, 0.2), place[2] + u(-0.8, 0.8))
        moves = u(0, 360) if r.random() < 0.6 else facing
        step, recent = around((0, 0, 0), moves, kmh / 3.6 / rate), around((0, 0, 0), moves + u(-20, 20), kmh / 3.6 / rate * u(0.8, 1.1))
        # The ball: it comes to about the place where he means to have it, or lies about, or is past him.
        arrives, fast, way = max(0, whole_save - since) + r.randrange(-3, 4), pick((u(20, 110), u(0, 40), u(60, 130), 0)), facing + 180 + pick((u(-40, 40), u(0, 360), 180))
        goal = tuple(v + (u(-0.2, 0.2) if r.random() < 0.5 else u(-2.2, 2.2)) for v in meets)
        back = arrives * fast / 3.6 / rate * 0.95
        start = (goal[0] - math.sin(math.radians(way)) * back, 0, goal[2] - math.cos(math.radians(way)) * back)
        points = path(r, start, way, fast, max(0.11, pick((goal[1], goal[1] + 0.2, u(0.1, 2.6), 0.11))), rate)
        for n, p in enumerate(points): put(ball + 136 + 40 * n, '3f', *p)
        velocity = three(math.sin(math.radians(way)) * fast / 3.6, u(-3, 3), math.cos(math.radians(way)) * fast / 3.6)
        put(ball + 0x2948, '3f', *velocity)
        turn_then, faced = f32(u(-90, 90)), f32(u(0, 360))
        pelvis = local(u(-0.3, 0.3), size * u(0.2, 1.1), u(-0.3, 0.3))
        shifted = around((0, 0, 0), pick((facing + 180, u(0, 360))), pick((u(0, 0.01), u(0.02, 0.1), 0.0)))
        pelvis_before = three(pelvis[0] - shifted[0], pelvis[1] + pick((0, u(-0.02, 0.02))), pelvis[2] - shifted[2])
        chest = three(pelvis[0] + u(-0.3, 0.3) * pick((0.3, 1)), pelvis[1] + u(-0.1, 0.4), pelvis[2] + u(-0.3, 0.3) * pick((0.3, 1)))
        belly, head = local(0, size * u(0.2, 0.9), 0), local(u(-0.6, 0.6), size * pick((u(0.1, 0.5), u(0.9, 1))), u(-0.3, 0.3))
        joints = {0: pelvis, 7: belly, 8: chest, 10: head, 3: (0, 0, 0), 6: (0, 0, 0)}
        made.update(object=o, joints=joints, step=step, recent=recent, toucher=toucher, side=side, kind=kind, played=played, kmh=kmh, leaves=pick((249, r.randrange(0, 60), r.randrange(0, 25))), calm=int(r.random() < 0.3))
        owner = pick((255, 255, 255, me, (me + 11) % 22, (me + 1) % 11 + me // 11 * 11))
        squared, from_ball = f32(u(0.3, pick((3, 25))) ** 2), f32((way + pick((u(-40, 40), u(0, 360)))) % 360)
        opponent_time = r.randrange(0, 40)
        put(lists + 155676, 'i', owner), put(info + 4504, 'i', now), put(info + 4520, 'i', 0), put(save + 8, 'i', kind)
        put(lists + 149438 + me, 'B', 0), put(lists + 149260 + 88 * (me > 10), 'if', me, squared), put(lists + 149460 + 4 * me, 'f', from_ball), put(lists + 149572 + (0 if me > 10 else 88), 'f', opponent_time)
        put(asked + 2148, 'B', leaves_save and r.random() < 0.5), put(asked + 1893, 'B', leaves_save)
        put(touch, 'i', kind_of_touch), put(touch + 16, 'i', touched), put(touch + 28, 'i', 6 if penalty else 1)
        his, near_him = m.pointer(registry + 40 * 0xBF + 40 * me), int(r.random() < 0.1)
        put(his + 1364, 'f', facing), put(his + 1372, '3f', *place), put(his + 1396, '3f', *step)
        others, given_others, made['goes'] = [p for p in range(22) if (p > 10) != (me > 10)], b'', {}
        r.shuffle(others)
        apart = sorted(f32((u(0.3, 1.8) if which == 'pulls' and r.random() < 0.3 else pick((u(0.2, 3.5), u(1, 40)))) ** 2) for _ in others)
        kicks = r.random() < 0.6
        for rank, p in enumerate(others):
            towards, pace = f32(facing % 360 if which == 'pulls' and r.random() < 0.6 else u(0, 360)), f32(pick((u(0, 12), u(12, 30))))
            towards = f32((towards + u(-60, 60)) % 360)
            at, action = around(place, towards, math.sqrt(apart[rank])), pick((8, 9, 10)) if kicks and r.random() < 0.3 else pick((2, 3, 4, 6, 11, 16, 17))
            goes = around((0, 0, 0), towards + 180 + u(-30, 30), pace / 3.6 / rate)
            made['goes'][m.pointer(registry + 40 * 0xBF + 40 * p)] = pace
            put(m.pointer(registry + 40 * 0xBF + 40 * p) + 1396, '3f', *goes)
            put(m.pointer(registry + 40 * 0xBF + 40 * p) + 1372, '3f', *at), put(m.pointer(registry + 6600 + 40 * p) + 1, 'B', action)
            put(lists + 142924 + 200 * me + 8 * ((0 if me > 10 else 11) + rank), 'if', p, apart[rank]), put(lists + 142924 + 200 * me + 178 + p, 'B', rank)
            put(lists + 141524 + 5800 + 88 * me + 4 * p, 'f', towards)
            given_others += struct.pack('<2i3f3f3f', p, action, apart[rank], towards, pace, *at, *goes)
        # Of whoever it is that has the ball or is about to kick it.
        kick_at = pick((0, 0, r.randrange(1, 40), r.randrange(1, 40)))
        kick_now = max(0, kick_at + pick((r.randrange(-12, 6), r.randrange(-40, 40))))
        faces, to_me = f32(u(0, 360)), f32(u(0, 360))
        if r.random() < 0.4: to_me = f32((faces + u(-40, 40)) % 360)
        for p in range(22): put(m.pointer(registry + 40 * 0xBF + 40 * p) + 1368, 'f', faces), put(m.pointer(registry + 6600 + 40 * p) + 26, '2h', kick_now, kick_at), put(lists + 147324 + 4 * (me + 22 * p), 'f', to_me)
        other = pick((others[0], others[0], 255))
        met = now - pick((0, 1, 20, 53, 54, 200))
        put(his + 1552, 'i', other), put(his + 1624, 'i', met)
        flags = 8 * late | ground << 25 | out_of_run << 22 | near_him << 8
        put(o + 8, '3f', *place), put(o + 32, 'f', facing), put(o + CLIP, 'H', clip), put(o + 9320, 'f', speed), put(o + 14168, 'f', paced), put(o + 9330, 'B', mirrored), put(o + IN_HANDS, 'I', 0x40 * holds)
        put(o + STRIDE, 'f', size), put(o + SIZE, 'f', size), put(o + 1288, '3f', *pelvis_before), put(o + 1056, 'i', 1), put(o + 852, 'i', clip), put(o + 860, 'f', seconds)
        put(o + SAVE, 'Q', flags), put(o + 14216, '3f', *meets), put(o + 14272, '2i', began, touched_before), put(o + 14280, '3i', reach, depth, height), put(o + 14360, 'H', before)
        put(o + 14372, '4B', hurries, 0, turned, aimed), put(o + 14864, 'H', touch_after), put(o + 14870, 'H', whole_save), put(o + 14872, '3f', *wanted), put(o + 14884, '2f', turn_then, faced), put(o + 14908, '3f', *hands)
        number = r.getrandbits(32)
        put(o + GENERATOR, 'I', number), put(o + 14948, 'i', 0)
        has_it = f32(pick((seconds + u(-0.15, 0.3), u(0, 0.8))))
        if which == 'pulls':
            has_it = touch_of(clip)
            seconds = f32(has_it + pick((u(-0.05, 0.1), 1 / rate, u(0, 0.5))))
            put(o + 860, 'f', seconds)
            put(o + 2768, 'Q', whole64(o + 2768) & ~0x1000000000 | (0x1000000000 if mirrored else 0))
            done = m.call(RULES[which], m.call(0x1406D9010, o + 3136, kind).rax, o, order)
            if done.ok and done.rax & 0xFF: done = m.call(0x140761060, save, o)
        elif which in ('aims', 'scoops'): done = m.call(RULES[which], save, o)
        else:
            for register, value in ((UC_X86_REG_XMM2, seconds), (UC_X86_REG_XMM3, has_it)): m.mu.reg_write(register, struct.unpack('<I', struct.pack('<f', value))[0])
            done = m.call(RULES[which], save, o, 0, 0, order, int(which == 'after'))
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        changed = m.read(o + 14372, 4)
        given = struct.pack('<4i', {'aims': 0, 'scoops': 1, 'pulls': 3}.get(which, 2), which == 'after', me, kind) + struct.pack('<4i', clip, mirrored, played, now) + struct.pack('<4i', kind_of_touch, toucher, touched, penalty)
        given += struct.pack('<3i', reach, height, depth) + struct.pack('<7i', began, touched_before, touch_after, whole_save, before, late, ground) + struct.pack('<9i', out_of_run, hurries, aimed, turned, leaves_save, holds, other, met, owner)
        given += struct.pack('<5iI', kick_now, kick_at, opponent_time, made['leaves'], made['calm'], number) + struct.pack('<10f', seconds, has_it, speed, paced, kmh, size, facing, rate, side, squared) + struct.pack('<i', near_him)
        given += b''.join(struct.pack('<3f', *v) for v in (place, meets, hands, wanted, step, recent, pelvis, belly, chest, head, tuple(f32(a - b) for a, b in zip(pelvis, pelvis_before)), velocity, (turn_then, faced, from_ball), (faces, to_me, f32(math.sqrt(apart[0])))))
        given += struct.pack('<4f', *pitch) + given_others + struct.pack('<3f', *step) + b''.join(struct.pack('<3f', *p) for p in points)
        frames.append((given, struct.pack(RESULT, got.get('clip', -1), got.get('mirrored', 0), got.get('begins', 0.0), got.get('speed', 0.0), got.get('fade', 0.0), got.get('paced', -1.0), *got.get('spin', (0, 0.0)),
                                          *got.get('glide', (0,) + 9 * (0.0,)), *got.get('lift', (0.0, 0, 0, 0)), got.get('no_spin', 0), got.get('no_glide', 0), got.get('no_lift', 0), changed[3], changed[0], changed[2],
                                          done.rax & 0xFF if which in ('again', 'after') else 0, struct.unpack('<I', m.read(o + GENERATOR, 4))[0])))
        seen[clip if which == 'aims' else kind, got.get('clip', -1)] += 1
        if 'lift' in got: seen['lift', 1] += 1
        if which == 'pulls' and 'clip' in got and not near_him: seen['for a runner', got['clip'] == 1310] += 1
    print(' '.join(f'{a}>{b}:{n}' for (a, b), n in sorted(seen.items(), key=str) if b >= 0))
    return compare(library, 'save_change', [frames], GIVEN, RESULT, store)


if __name__ == '__main__':
    arguments = [x for x in sys.argv[1:] if '=' not in x]
    stored = next((x.split('=', 1)[1] for x in sys.argv[1:] if x.startswith('store=')), None)
    sys.exit(check(*arguments[:5], int(arguments[5]), int(arguments[6]), stored))
