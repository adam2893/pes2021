#!/usr/bin/env python3
"""What takes a goalkeeper out of the movement he lies or gets up in (save_rise.h) against the original's rules 0x140764AF0, 0x14075C320 and 0x140764FA0, with made-up players and a ball inside a
frame of a match. Research tool.

usage: save_rise_check.py challenged|run_over|loose_ball <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2

from command_check import MatchFrames, compare, into_a_frame, pesemu
from contact_check import Bodies
from duel_check import CLIP, SIZE, around, f32, path, three
from match_frames import PLAYERS

RULES = {'challenged': 0x140764AF0, 'run_over': 0x14075C320, 'loose_ball': 0x140764FA0}
IN_HANDS, STRIDE, CHANGED, RUN_OVER = 9312, 12384, 14380, 14383
GIVEN = '<2i4i3i5i3fi6f3f3f3f3f3f3f3f3f3f3f3f' + 'f2fi2i2i2f' + 11 * 'i2f3f' + '192f'
RESULT = '<2i3f2i4f'
DOWN = (1970, 1971, 1972, 1982, 1983, 1984, 2004, 2006, 2007)


def check(which: str, library: str, exe: str, image: str, crt: str, count: int, seed: int, store: str | None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(seed)
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen, made, got = Bodies(m, r), [], collections.Counter(), {}, {}
    put, pick, rate, registry, shared = bodies.put, r.choice, bodies.rate, bodies.registry, bodies.shared
    lists, ball, info, line = m.pointer(shared + 24), m.pointer(registry + 64), m.pointer(registry + 624), struct.unpack('<f', m.read(m.pointer(registry + 10920), 4))[0]
    save, order = (m.synthetic(name, 4096) for name in ('save', 'request'))
    for at in (save, order): m.define(at, bytes(4096), 'made up', 'made up')
    single = lambda register: struct.unpack('<f', struct.pack('<I', m.mu.reg_read(register) & 0xFFFFFFFF))[0]
    real = lambda at: struct.unpack('<f', m.read(at, 4))[0]
    def joint(e) -> None: at = m.reg('rdx'); put(at, '3f', *made['joints'][m.reg('r8') & 0xFF]), m.reg('rax', at)
    def step(e) -> None: at = m.reg('rdx'); put(at, '3f', *made['step']), m.reg('rax', at)
    def begun(e) -> None: sp = m.reg('rsp'); got.update(clip=m.reg('rdx') & 0xFFFF, mirrored=m.reg('r9') & 0xFF, begins=single(UC_X86_REG_XMM2), speed=real(sp + 0x28), fade=real(sp + 0x30))
    def turned(e) -> None: got.update(frames=m.reg('r9') & 0xFFFF, to=single(UC_X86_REG_XMM2))
    def turned_to(e) -> None: got.update(frames=m.reg('r9') & 0xFFFF, to=real(m.reg('r8')))
    def moved(e) -> None: got.update(place=struct.unpack('<3f', m.read(m.reg('rdx'), 12)))
    m.replace(0x141EB51A0, joint), m.replace(0x141EB50B0, step), m.replace(0x1406F0F70, begun), m.replace(0x141EB35A0, turned), m.replace(0x141EB34B0, turned_to), m.replace(0x141EB5B30, moved)
    m.replace(0x141EB3AE0, lambda e: None), m.replace(0x1406F0380, lambda e: None), m.replace(0x141EB3320, lambda e: m.reg('rax', made['turns'])), m.replace(0x1406E6660, lambda e: m.reg('rax', made['ability']))
    keeper = m.pointer(m.pointer(PLAYERS) + 2008)
    m.replace(m.pointer(m.pointer(keeper + 2744) + 56), lambda e: m.reg('rax', made['played']))
    m.replace(m.pointer(m.pointer(keeper + 2752) + 32), lambda e: m.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', made['kmh']))[0]))
    m.replace(m.pointer(m.pointer(keeper + 1232) + 8), lambda e: got.update(ends=1)), m.mu.ctl_flush_tb()
    for _ in range(count):
        got.clear()
        me = r.randrange(22)
        clips = {'challenged': (1996, 1996, 1999, 2001, 1380, 2004, 2006, 2007, 1319, 1982, 1983, 1984), 'run_over': (1361, 1362, 1374, 1375, 1936, 1937, 1939, 1940, 1944, 1945, 1947, 1948, 1703, 1707),
                 'loose_ball': (*DOWN, 2007, 1973, 2008, 2009, 2010, 1350, 1350, 2013, 2013, 1738, 1738, 2987)}[which]
        clip, mirrored, facing, size = pick(clips) if r.random() < 0.95 else r.randrange(1300, 2100), r.random() < 0.5, f32(r.uniform(0, 360)), f32(r.randint(180, 205) / 180)
        kind, holds = pick((56, 56, 57, 58, 58, 60, 61, 59, 67)), r.random() < (0.3 if which == 'loose_ball' else 0.6)
        seconds, left, played = f32(pick((r.uniform(0, 0.3), r.uniform(0, 0.3), r.uniform(0, 0.8), r.uniform(0.5, 2)))), r.randrange(-3, 12) if r.random() < 0.7 else r.randrange(0, 60), r.randrange(0, 90)
        changed, over = r.random() < (0.5 if clip in (2013, 1738) else 0.05), clip in (1703, 1707) or r.random() < 0.05
        now, phase, dead = r.randrange(1000, 9000), pick((1, 1, 2, 2, 3)), r.random() < 0.05
        speed, kmh = f32(r.uniform(0.5, 1.5)), f32(pick((r.uniform(0, 5), r.uniform(0, 25))))
        place = three(r.uniform(-52, 52), 0, r.uniform(-20, 20))
        made.update(turns=int(r.random() < 0.5), ability=r.randint(40, 99), played=played, kmh=kmh, step=around((0, 0, 0), r.uniform(0, 360), r.uniform(0, 0.12)))
        moved_by = around((0, 0, 0), facing + pick((0, 180, r.uniform(0, 360))), pick((r.uniform(0.03, 0.12), 0.07)))
        moved_by = (moved_by[0], f32(r.uniform(-0.02, 0.02)), moved_by[2])
        pelvis = (place[0], f32(size * r.uniform(0.2, 1)), place[2])
        before = tuple(f32(a - b) for a, b in zip(pelvis, moved_by))
        low = r.random() < 0.3
        limb = lambda: (*around(place, r.uniform(0, 360), r.uniform(0.1, 0.9))[:1], f32(r.uniform(0, 0.2) if low else r.uniform(0.09, 1.2)), f32(place[2] + r.uniform(-0.6, 0.6)))
        head = around(place, r.uniform(0, 360), r.uniform(0.2, 0.9))
        joints = {0: pelvis, 3: limb(), 6: limb(), 7: (place[0], f32(size * r.uniform(0.2, 0.7)), place[2]), 10: (head[0], f32(r.uniform(0.1, 1.9)), head[2]), 14: limb(), 18: limb()}
        made['joints'] = joints
        far = r.uniform(1.4, 3.5) if r.random() < 0.7 else r.uniform(0.3, 8)
        points = path(r, around(place, facing + pick((r.uniform(-85, 85), r.uniform(0, 360))), far), r.uniform(0, 360), pick((0, 2, 8, r.uniform(0, 30))), pick((0.11, 0.11, 1.05, r.uniform(0.1, 1.5))), rate)
        for n, p in enumerate(points): put(ball + 136 + 40 * n, '3f', *p)
        velocity = three(r.uniform(-4, 4), r.uniform(-1, 1), r.uniform(-4, 4))
        put(ball + 0x2948, '3f', *velocity)
        owner = pick((255, 255, me, (me + 11) % 22, (me + 1) % 11 + me // 11 * 11))
        target = around(place, r.uniform(0, 360), pick((1, 4, 10)))
        put(lists + 155676, 'i', owner), put(info + 4460, 'i', phase), put(info + 4504, 'i', now), put(info + 4520, 'i', dead), put(order + 32, '3f', *target), put(save + 8, 'i', kind)
        squared, from_ball = f32(((far + r.uniform(-0.4, 0.4)) if r.random() < 0.8 else r.uniform(0.2, 5)) ** 2), f32((math.degrees(math.atan2(place[0] - points[0][0], place[2] - points[0][2])) + r.uniform(-15, 15)) % 360)
        put(lists + 149438 + me, 'B', 0), put(lists + 149260 + 88 * (me > 10), 'if', me, squared), put(lists + 149460 + 4 * me, 'f', from_ball)
        # the others: their distance and direction is what the lists say
        others, given_others = [p for p in range(22) if (p > 10) != (me > 10)], b''
        r.shuffle(others)
        ways = {p: f32((facing + pick((r.uniform(-50, 50), r.uniform(0, 360)))) % 360) for p in others}
        apart = sorted(f32(pick((r.uniform(0.5, 2.2), r.uniform(1, 40))) ** 2) for _ in others)
        for rank, p in enumerate(others):
            his = m.pointer(registry + 40 * 0xBF + 40 * p)
            at = around(place, ways[p], math.sqrt(apart[rank]))
            put(his + 1372, '3f', *at), put(lists + 142924 + 200 * me + 8 * ((0 if me > 10 else 11) + rank), 'if', p, apart[rank]), put(lists + 142924 + 200 * me + 178 + p, 'B', rank), put(lists + 141524 + 5800 + 88 * me + 4 * p, 'f', ways[p])
            given_others += struct.pack('<i2f3f', p, apart[rank], ways[p], *at)
        other, since = pick((others[0], others[0], 255)), pick((0, 1, 20, 53, 54, 200))
        his = m.pointer(registry + 40 * 0xBF + 40 * me)
        put(his + 1552, 'i', other), put(his + 1624, 'i', now - since)
        o = m.pointer(m.pointer(PLAYERS + 8 * me) + 2008)
        put(o + 8, '3f', *place), put(o + 32, 'f', facing), put(o + CLIP, 'H', clip), put(o + 9320, 'f', speed), put(o + 9330, 'B', mirrored), put(o + IN_HANDS, 'I', 0x40 * holds), put(o + STRIDE, 'f', size), put(o + SIZE, 'f', size)
        put(o + CHANGED, 'B', changed), put(o + RUN_OVER, 'B', over), put(o + 1288, '3f', *before), put(o + 1324, '3f', *head), put(o + 1056, 'i', 1), put(o + 852, 'i', clip), put(o + 860, 'f', seconds)
        done = m.call(RULES[which], save, o, left, order)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        if bool(done.rax & 0xFF) != ('clip' in got): sys.exit('the original began a movement and said that it did not')
        given = struct.pack('<2i', {'challenged': 0, 'run_over': 1, 'loose_ball': 2}[which], me) + struct.pack('<4i', clip, mirrored, left, played) + struct.pack('<3i', kind, holds, made['turns']) + struct.pack('<5i', changed, over, now, phase, dead)
        given += struct.pack('<3fi', seconds, speed, kmh, made['ability']) + struct.pack('<6f', *place, facing, size, line)
        given += b''.join(struct.pack('<3f', *v) for v in (made['step'], target, tuple(f32(a - b) for a, b in zip(pelvis, before)), joints[7], joints[14], joints[18], joints[3], joints[6], joints[10], head, velocity))
        given += struct.pack('<f2f', rate, squared, from_ball) + struct.pack('<i', owner) + struct.pack('<2i', other, now - since) + struct.pack('<2i', 0, 0) + struct.pack('<2f', ways.get(other, 0.0), 0.0)
        given += given_others + b''.join(struct.pack('<3f', *p) for p in points[:64])
        frames.append((given, struct.pack(RESULT, got.get('clip', -1), got.get('mirrored', 0), got.get('begins', 0.0), got.get('speed', 0.0), got.get('fade', 0.0), got.get('ends', 0), got.get('frames', 0), got.get('to', 0.0),
                                          *got.get('place', place))))
        seen[clip, got.get('clip', -1)] += 1
    print(' '.join(f'{a}>{b}:{n}' for (a, b), n in sorted(seen.items()) if b >= 0))
    return compare(library, 'save_rise', [frames], GIVEN, RESULT, store)


if __name__ == '__main__':
    arguments = [x for x in sys.argv[1:] if '=' not in x]
    stored = next((x.split('=', 1)[1] for x in sys.argv[1:] if x.startswith('store=')), None)
    sys.exit(check(*arguments[:5], int(arguments[5]), int(arguments[6]), stored))
