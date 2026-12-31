#!/usr/bin/env python3
"""Two players in contact: the port (body_push.h) against the original's functions, with made-up pairs inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: contact_check.py stances <library> <exe> <ucrtbase.img> <calls to write or -> <frames> <image[@message]>...
       contact_check.py shares|pushes|judge|reach|balance|stagger|recovery|upset|possession|ball <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
stances: how each player stands and how much room he takes (0x1406F6CE0), in running frames. message: type:degrees:strength of the first user
shares: who gives way (0x140A6D670)
judge: whether he notices a collision (0x1408440F0); nothing, stagger or fall (0x140842D20)
reach: what the nearest opponent does to him without a recorded collision (0x140844CB0)
stagger: how a stagger or fall begins (0x14072F3B0): row, clip, side, speed, crossfade, turn
recovery: when a stagger or fall may be left (0x14072DD90, 0x14072DBD0)
upset: whether what he does can be interrupted by them (0x14072E840)
ball: whether a ball that has met his body makes him stagger (0x140843E60), whether it touches him beside his hips (0x1406E4290), and what kind of touch that is (0x140A18690)
balance: what running shoulder to shoulder takes from him (0x1406F9B70)
possession: whether the owner of the ball loses it when nobody plays it, also after it has met a body or an obstacle (0x140A19290)
pushes: how far one to three trunk contacts move a player (0x1408C31C0); needs a state in which a player touches another one
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_R14, UC_X86_REG_RSI, UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2

from command_check import REGISTRY, MatchFrames, compare, into_a_frame, pesemu
from match_frames import PLAYERS
from outdated_board import OutdatedBoard

SHARE, PUSH, STANCE, JUDGE, NOTICE, BALL_HITS, OUTER, BEGIN, CANCEL, POSSESSION = 0x140A6D670, 0x1408C31C0, 0x1406F6CE0, 0x140842D20, 0x1408440F0, 0x140843E60, 0x140844CB0, 0x14072F3B0, 0x1406AF8E0, 0x140A19290
ACTIONS = (2, 2, 4, 4, 7, 9, 13, 15, 16, 17, 21, 72, 52)
BODY = '10i5f'
ABILITY = 0x1406E6660
STANDING = 0.15, 0.335, 0.56, 0.785, 1.01, 1.235, 1.46, 1.685, 1.91


class Bodies:
    """What the match keeps of its players, to be overwritten with made-up values. Call it while a frame runs."""

    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        self.m, self.r, self.registry, self.shared = m, r, m.pointer(REGISTRY), m.pointer(m.pointer(PLAYERS) + 2016)
        self.holder, self.teams = m.pointer(self.shared + 24) + 155676, [m.pointer(self.registry + 40 * (161 + team)) for team in (0, 1)]
        self.rate = 54.0                         # frames a second, of every image so far
        self.owner, self.near = 255, [255, 255]
        self.board = OutdatedBoard(m)
        self.scratch = m.synthetic('a run', 64); m.define(self.scratch, bytes(64), 'made up', 'made up')

    def put(self, at: int, kind: str, *values) -> None: self.m.write(at, struct.pack('<' + kind, *values))

    def ball(self, among: list[int]) -> None:
        self.owner, self.near = self.r.choice((among[0], among[1], 255, 255)), [self.r.choice((*among[:2], 255, 255, 255)) for _ in 'ab']
        self.put(self.holder, 'i', self.owner), [self.put(team + 120, 'i', near) for team, near in zip(self.teams, self.near)]

    def run(self, his: int) -> tuple:
        """The step he is about to make by his gait, less the push of the frame before."""
        self.m.call(0x140A6C8F0, his, self.scratch)
        return struct.unpack('<3f', self.m.read(self.scratch, 12))

    def body(self, p: int, facing: float, copy: int = 0) -> bytes:
        """copy: the player object's own copy of his data"""
        r, put, of = self.r, self.put, lambda table: self.m.pointer(self.registry + table + 40 * p)
        footing, kind, touch, frame, strength = r.choice((0, 0, 0, 4, 4, 5, 6, 6, 1, 2, 3)), r.choice(ACTIONS), r.random() < 0.3, r.randrange(45), r.randint(40, 99)
        marked, moved, radius = r.random() < 0.2, r.random() < 0.5, struct.unpack('<f', struct.pack('<f', r.choice((0.25, 0.25, 0.405, r.uniform(0.2, 0.4)))))[0]
        step, shift = [r.uniform(-0.16, 0.16) for _ in 'xz'], [r.uniform(-0.05, 0.05) for _ in 'xz']
        act = of(6600)
        put(act + 1, 'B', kind), put(act + 8, 'Q', 0x2000 * marked), put(act + 28, 'i', frame), put(act + 60, 'B', touch), put(act + 63, 'B', footing), put(act + 92, 'f', radius), put(of(40 * 0xF3) + 0x70 + 40, 'B', strength)
        heading, place = (facing + r.uniform(-60, 60)) % 360, (r.uniform(-1, 1), 0, r.uniform(-1, 1))
        for his in (of(40 * 0xBF), copy):
            if his: put(his + 1364, 'f', heading), put(his + 1372, '3f', *place), put(his + 1396, '3f', step[0], 0, step[1]), put(his + 1456, 'i', 0), put(his + 1612, '3f', shift[0], 0, shift[1]), put(his + 1633, 'B', moved)
        return struct.pack('<' + BODY, footing, p // 11, strength, frame, touch, marked or kind in (15, 16, 17), kind == 21 and self.owner != p, kind == 52, self.owner == p or self.near[p // 11] == p, self.owner == p,
                           radius, *step, *(x * moved for x in shift))


def shares(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    for _ in range(int(count)):
        a, b = r.sample([p for p in range(22) if p % 11], 2)
        if r.random() < 0.6: b = (b % 11) + (0 if a > 10 else 11)
        bodies.ball([a, b])
        facing = r.uniform(0, 360)
        given = bodies.body(a, facing) + bodies.body(b, facing) + struct.pack('<f', bodies.rate)
        done = m.call(SHARE, bodies.shared, a, b)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        share = struct.pack('<I', done.xmm0 & 0xFFFFFFFF)
        frames.append((given, share))
        seen[round(struct.unpack('<f', share)[0], 1)] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'shares', [frames], '<' + 2 * BODY + 'f', '<f', store)


def pushes(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    trunk = []                                   # head of the list of his trunk's contacts
    def touches() -> bool:
        shapes = m.pointer(m.reg('rcx') + 2040)
        if not shapes: return False
        shape = m.pointer(m.pointer(m.pointer(shapes + 8) + 16))
        if not shape or not m.pointer(shape + 32): return False
        trunk[:] = [m.reg('rcx'), shape + 32]
        return True
    into_a_frame(m, PUSH, touches)
    pesemu.STACK_SIZE //= 2
    player, head = trunk
    own = struct.unpack('<i', m.read(player + 24, 4))[0]
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    records, out, about, flag = (m.synthetic(name, 512) for name in ('contacts', 'push', 'deepest contact', 'gives way'))
    for at in (records, out, about, flag): m.define(at, bytes(512), 'made-up contacts', 'made-up contacts of his trunk and the room for the result')
    match = m.pointer(bodies.registry + 624)
    others = [p for p in range(22) if p % 11 and p != own]
    for _ in range(int(count)):
        n, met = r.choice((1, 1, 2, 3)), r.sample(others, 3)
        if r.random() < 0.7: met[0] = met[0] % 11 + (0 if own > 10 else 11)
        if len(set(met)) < 3: continue
        phase, time = r.choice((1, 2, 3)), r.choice((40, 269, 270, 4000))
        bodies.put(match + 4460, 'i', phase), bodies.put(match + 4508, 'i', time)
        bodies.ball([own, met[0]])
        facing = r.uniform(0, 360)
        given = bodies.body(own, facing, player + 200) + struct.pack('<2if', n, phase == 3 or time < 5 * bodies.rate, bodies.rate)
        for i, p in enumerate(met):
            way, up, depth = r.uniform(0, 2 * math.pi), r.uniform(-0.3, 0.3), r.uniform(0, 0.8)
            away = (math.sin(way) * math.cos(up), math.sin(up), math.cos(way) * math.cos(up))
            given += bodies.body(p, facing) + struct.pack('<4f', depth, *away)
            node, record = records + 128 * i, records + 128 * i + 32
            m.write(node, struct.pack('<QQQ', record, 0, node + 128 if i + 1 < n else 0))
            m.write(record, struct.pack('<hh4Bf3f3f', own, p, 5, 7, 0, 0, depth, 0, 1, 0, *away))
        m.write(head, struct.pack('<Q', records)), m.write(out, bytes(12)), m.write(about, bytes(96)), m.write(flag, bytes(1))
        done = m.call(PUSH, player, out, about, flag)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        frames.append((given, m.read(out, 12)))
        seen['no push' if frames[-1][1] == bytes(12) else 'push'] += 1
    print(dict(seen))
    return compare(library, 'pushes', [frames], '<' + BODY + '2if' + 3 * (BODY + '4f'), '<3f', store)


TOUCH = '6i7f'


def set_back(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """0x1406E3D80: how far he is set back who runs into somebody."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    made = {}
    m.replace(0x1406E68C0, lambda e: m.reg('rax', made['frame'])), m.mu.ctl_flush_tb()
    into_a_frame(m)
    m.replace(0x141EB54F0, lambda e: m.reg('rax', 1)), m.mu.ctl_flush_tb()   # his body can be bent by others: only of players near each other
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, f32 = bodies.put, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0])
    for _ in range(int(count)):
        a, b = r.sample([p for p in range(22) if p % 11], 2)
        bodies.ball([a, b])
        facing = r.uniform(0, 360)
        two = bodies.body(a, facing) + bodies.body(b, facing)
        him, his = m.pointer(m.pointer(PLAYERS + 8 * a) + 2008), m.pointer(bodies.registry + 40 * 0xBF + 40 * a)
        met, action, touch, footing = m.read(his + 1633, 1)[0], r.choice((*ACTIONS, 0, 3, 8, 11, 56, 61, 69)), r.choice((0, 0, r.randrange(1, 45))), r.choice((0, 0, 4, 4, 5, 6))
        made['frame'] = r.randrange(1, 45)
        size, go, root = r.choice((0.06, 0.1, 0.12, 0.15, 0.22, 0.35)) * r.uniform(0.9, 1.1), r.uniform(0, 6.3), [f32(r.uniform(-30, 30)) for _ in 'xz']
        joint, before, body = [f32(r.uniform(-0.1, 0.1)), f32(r.uniform(0.8, 1.0)), f32(r.uniform(-0.1, 0.1))], [0.0] * 3, f32(r.uniform(0.9, 1.1))
        now = f32(root[0] + joint[0]), joint[1], f32(root[1] + joint[2])
        before = [f32(now[0] - size * math.sin(go)), f32(now[1] + r.uniform(-0.03, 0.03)), f32(now[2] - size * math.cos(go))]
        put(him + 2760, '2B', action, action), put(him + 2788, 'H', touch), put(him + 2820 + 3, 'B', footing), put(him + 9332, 'H', 0), put(him + 15128, 'f', body)
        put(him + 1156, '2f', *root), put(him + 1288, '3f', *joint), put(him + 1336, '3f', *before), put(him + 2786, 'H', made['frame'] - 1), put(his + 1552, 'i', b)
        done = m.call(0x1406E3D80, him)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        back = m.read(him + 14188, 12)
        frames.append((two + struct.pack('<5i', met, action, made['frame'], touch, footing) + struct.pack('<8f', *before, *now, body, bodies.rate), back))
        seen['met before' if met else 'new', 'set back' if any(back) else 'not'] += 1
    print(dict(seen))
    return compare(library, 'set_back', [frames], '<' + 2 * BODY + '5i8f', '<3f', store)


def record(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """What he keeps of all that touches his trunk and his legs in a frame: made-up lists of contacts, both functions after each other."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    own, put = 5, bodies.put
    player = m.pointer(PLAYERS + 8 * own)
    trunk, legs = m.pointer(m.pointer(m.pointer(m.pointer(player + 2040) + 8) + 16)) + 32, m.pointer(m.pointer(player + 2008) + 15008) + 32
    lists, out, about, flag = (m.synthetic(name, 2048) for name in ('contacts', 'push', 'record', 'gives way'))
    for at in (lists, out, about, flag): m.define(at, bytes(2048), 'made-up contacts', 'made-up contacts of his trunk and legs and the room for the result')
    match = m.pointer(bodies.registry + 624)
    shins = {part: m.call(0x14081D900, m.pointer(player + 2032), part).rax + 16 for part in (2, 5)}   # of his plain body
    others = [p for p in range(22) if p % 11 and p != own]
    for _ in range(int(count)):
        met, on_trunk, on_legs = r.sample(others, 3), r.choice((0, 0, 1, 2, 3)), r.choice((0, 1, 2, 3, 5))
        put(bodies.holder, 'i', 255), put(match + 4460, 'i', 1), put(match + 4508, 'i', 4000)   # so that no push is turned aside; `pushes` covers that
        bodies.body(own, 0, player + 200)
        marks = {p: (r.random() < 0.3, r.random() < 0.4) for p in (own, *met)}
        for p, (reaches, slides) in marks.items():
            if p != own: bodies.body(p, 0)
            act = m.pointer(bodies.registry + 6600 + 40 * p)
            put(act + 1, 'B', 11 + (p & 1) if slides else r.choice((2, 4, 13, 16))), put(act + 8, 'Q', 0x8000 * reaches)
        plain = [r.random() < 0.5 for _ in range(22)]
        put(m.pointer(bodies.shared + 184), '22f', *map(float, plain))
        own_legs = sorted(r.choice((2, 5) if plain[own] else (2, 3, 5, 6)) for _ in range(8))
        given, chains = struct.pack('<3i', marks[own][0], on_trunk, on_trunk + on_legs), {'trunk': [], 2: [], 5: [], 'legs': []}
        for i in range(8):
            leg, p = i >= on_trunk, r.choice(met)
            mine, his = own_legs[i] if leg else 7, r.choice((7, 2, 5) if plain[p] else (7, 2, 3, 5, 6))
            depth, place, away = struct.unpack('<f', struct.pack('<f', r.choice((r.uniform(0, 0.05), r.uniform(0, 0.3), r.uniform(0.2, 0.6)))))[0], [r.uniform(-1, 1) for _ in 'xyz'], [r.uniform(-1, 1) for _ in 'xyz']
            given += struct.pack('<' + TOUCH, p, mine, his, *marks[p], plain[own] and plain[p], depth, *place, *away)
            if i >= on_trunk + on_legs: continue
            chain = chains['trunk' if not leg else mine if plain[own] else 'legs']
            real = (5 if his == 7 else 3 if plain[p] else 7, his)
            kinds = [real]
            if r.random() < 0.2 and (leg or not plain[p]): kinds.insert(r.randrange(2), (7, r.choice((2, 3, 5, 6))) if plain[p] else r.choice(((3, 2), (3, 5), (7, 4), (7, 1))))   # of the body that he does not have, or a thigh
            for kind, part in kinds:
                chain.append(lists + 64 * sum(map(len, chains.values())))
                m.write(chain[-1] + 24, struct.pack('<hh4Bf3f3f', own, p, kind, part, 0, 9 + mine if leg and not plain[own] else 0, depth if (kind, part) == real else 0.7, *place, *away))
        for at, chain in ((trunk, chains['trunk']), (legs, chains['legs']), (shins[2], chains[2]), (shins[5], chains[5])):
            put(at, 'Q', chain[0] if chain else 0)
            if at in shins.values(): put(at + 8, 'i', len(chain))
            for node, after in zip(chain, (*chain[1:], 0)): m.write(node, struct.pack('<QQQ', node + 24, 0, after))
        m.write(out, bytes(12)), m.write(about, struct.pack('<i16xi52xi8x', 255, 20, 20)), m.write(flag, bytes(1))
        for done in (m.call(PUSH, player, out, about, flag), m.call(0x1408C3D10, player, about)):
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
        a = m.read(about, 88)
        i32, touched = lambda at: struct.unpack_from('<i', a, at)[0], a[16] | 2 * a[26] | 4 * a[29]
        nobody = i32(0) > 21
        frames.append((given, struct.pack('<i', i32(0)) + (struct.pack('<ii', 7, 7) if nobody else struct.pack('<ii', i32(20), i32(76))) + struct.pack('<i', touched) + a[44:48] + a[4:16] + a[48:60]))
        seen['nobody' if nobody else 'trunk' if i32(20) == 7 else 'leg on trunk' if i32(76) == 7 else 'leg on leg'] += 1
    print(dict(seen))
    return compare(library, 'record', [frames], '<3i' + 8 * TOUCH, '<4i7f', store)


SIDE, MEETING, NOTICED = '24i3f3f3f3f', '5if3fi4f2fi', '<f2i3f2fi'
JOINTS = (0, 3, 6, 10)


def judge(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """Pairs with made-up states, records and poses; clips, their jumps and touches are the game's."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, f32, pick = bodies.put, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0]), r.choice
    integer = lambda done: struct.unpack('<i', struct.pack('<I', done.rax & 0xFFFFFFFF))[0] if done.ok else sys.exit('the original stopped: ' + done.stop)
    clips = integer(m.call(0x1406B0ED0)) and m.call(0x1406B0ED0).rax

    def of_clip(function: int, clip: int, *more: int) -> int:
        m.mu.reg_write(UC_X86_REG_XMM2, 0x3F800000)
        return integer(m.call(function, clips, clip, *more)) & 0xFFFF
    known: dict[int, tuple[int, int, int]] = {}
    def facts(clip: int) -> tuple[int, int, int]:
        """Last touch, beginning and end of the jump; -1: none"""
        if clip not in known:
            touches, jumps = of_clip(0x1406B0250, clip, 0) & 0xFF, of_clip(0x1406AFBC0, clip, 4) & 0xFF
            known[clip] = (of_clip(0x1406B03D0, clip, 0, touches - 1, 0) if touches else -1, *((of_clip(0x1406B11E0, clip, 0, 0), of_clip(0x1406B10D0, clip, 0, 0)) if jumps else (-1, -1)))
        return known[clip]
    every = [c for c in range(1, 4389)]
    r.shuffle(every)
    jumping = [c for c in every[:1500] if facts(c)[1] >= 0]
    print(len(jumping), 'clips with a jump of 1500')
    row = m.call(0x141E5CA20, m.pointer(0x1437F4808), 41).rax
    limits = m.read(row + 8, 80)                 # section contact.o of constant_player.bin
    made: dict[str, object] = {}
    m.replace(0x1406E68C0, lambda e: m.reg('rax', made['frame']))                       # frame of his clip
    m.replace(0x141AF4120, lambda e: m.reg('rax', made['mixing']))                      # still between two clips
    m.replace(0x14143C490, lambda e: m.reg('rax', made['side']))                        # leg a stagger belongs to
    def speed(e) -> None: m.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', made['speed']))[0])
    m.replace(0x1406EA110, speed)
    def joint(e) -> None:
        out = m.reg('rdx')
        m.write(out, struct.pack('<3f', *made['joints'][m.reg('r8') & 0xFF])), m.reg('rax', out)
    m.replace(0x141EB51A0, joint)
    m.replace(BALL_HITS, lambda e: m.reg('rax', made['ball']))
    out, noticed = m.synthetic('who hits him', 16), []
    m.mu.ctl_flush_tb()
    acts = (2, 2, 2, 3, 4, 4, 7, 8, 9, 10, 11, 12, 13, 13, 14, 15, 16, 16, 17, 18, 20, 21, 21, 56, 57, 58, 60, 65, 66, 72, 72, 30)
    for _ in range(int(count)):
        a, b = r.sample(range(22), 2)
        if r.random() < 0.85: b = (b % 11) + (0 if a > 10 else 11)
        bodies.ball([a, b])
        near, facing = r.uniform(0.3, 1.0), r.uniform(0, 360)
        sides, where = [], [(r.uniform(-20, 20), 0.0, r.uniform(-20, 20))]
        where.append((where[0][0] + r.uniform(-near, near), 0.0, where[0][2] + r.uniform(-near, near)))
        for p, place in zip((a, b), where):
            place = tuple(map(f32, place))
            of = lambda table: m.pointer(bodies.registry + table + 40 * p)
            his, act, live, object_ = of(40 * 0xBF), of(6600), of(40 * 0xF3), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
            kind, clip = pick(acts) if r.random() < 0.7 else r.randrange(94), pick(jumping) if r.random() < 0.45 else pick(every)
            if r.random() < 0.06: clip = r.randrange(4375, 4384)
            if r.random() < 0.1: clip = r.randrange(0xCC3, 0xCE3)
            last, jump, lands = facts(clip)
            middle = pick((last, jump, lands, 12, 30))
            frame, touch = max(0, middle + r.randint(-9, 9)), pick((0, max(last, 0), r.randrange(1, 40)))
            n = dict(action=kind, before=pick((2, 4, 16, 17)), clip=clip, frame=frame, touch=touch, last=last, jump=jump, lands=lands, limb=r.randrange(0, 8), phase=pick((0, 1, 1, 2, 2, 4, 8)), duel=r.randrange(256),
                     form=pick((0, 1, 2)), by=pick((a, b, 255)), side=pick((0, 1, 2, 2, 2)), work=pick((0, 5, 17, 17)), strength=r.randint(40, 99), reaches=r.random() < 0.35, lunges=r.random() < 0.12, let_go=r.random() < 0.3, held=r.random() < 0.05)
            marks = dict(air=r.random() < 0.25, mixing=r.random() < 0.5)
            heading, kmh, head = f32((facing + pick((0, 180, 90, 0)) + r.uniform(-60, 60)) % 360), f32(r.uniform(0, 30)), f32(r.uniform(1.0, 2.6))
            step, shift, moved = [f32(r.uniform(-0.12, 0.12)) for _ in 'xz'], [f32(r.uniform(-0.05, 0.05)), pick((0.0, f32(r.uniform(0, 0.02)))), f32(r.uniform(-0.05, 0.05))], r.random() < 0.5
            aim = tuple(f32(v + r.uniform(-2, 2)) for v in place)
            put(act + 1, 'B', kind), put(act + 5, 'B', n['limb']), put(act + 8, 'Q', n['reaches'] << 15 | n['lunges'] << 16 | n['let_go'] << 9 | n['held'] << 20), put(act + 24, 'H', clip), put(act + 26, 'H', frame), put(act + 28, 'H', touch)
            put(act + 42, 'B', n['form']), put(act + 47, 'B', n['duel']), put(act + 61, 'B', n['by']), put(act + 68, 'B', n['phase']), put(act + 100, '3f', *aim), put(act + 200, 'f', head), put(live + 0x70 + 40, 'B', n['strength'])
            put(object_ + 2761, 'B', kind), put(object_ + 2763, 'B', n['before']), put(object_ + 2784, 'H', clip), put(object_ + 1184, 'i', 2 if marks['air'] else 0), put(object_ + 8, '3f', *place), put(object_ + 32, 'f', heading)
            put(his + 1364, 'f', heading), put(his + 1372, '3f', *place), put(his + 1396, '3f', step[0], 0, step[1]), put(his + 1456, 'i', pick((0, 0, 1, 2, 5))), put(his + 1488, 'i', n['work'])
            put(his + 1612, '3f', *(shift if moved else (0, 0, 0))), put(his + 1633, 'B', moved)
            keeper = bool(m.read(m.pointer(bodies.registry + 624) + 5960 + p, 1)[0]) and p % 11 == next((q for q in range(11) if m.read(m.pointer(bodies.registry + 624) + 5960 + 11 * (p // 11) + q, 1)[0]
                                                                                                    and m.read(bodies.teams[p // 11] + 19456 + 4 * q, 4) == bytes(4)), 255)
            if p == a: made.update(frame=frame, mixing=marks['mixing'], side=n['side'], speed=kmh)
            strength = integer(m.call(ABILITY, object_, 40)) if p == a else n['strength']
            sides.append(struct.pack('<' + SIDE, *(n[k] for k in ('action', 'before', 'clip', 'frame', 'touch', 'last', 'jump', 'lands', 'limb', 'phase', 'duel', 'form', 'by', 'side', 'work')), strength, n['reaches'], n['lunges'], n['let_go'], n['held'],
                                     marks['air'], marks['mixing'], keeper, bodies.owner == p, heading, kmh, head, *place, *bodies.run(his), *aim))
        his, object_ = m.pointer(bodies.registry + 40 * 0xBF + 40 * a), m.pointer(m.pointer(PLAYERS + 8 * a) + 2008)
        size = struct.unpack('<f', m.read(object_ + 15128, 4))[0]
        own_part, other_part = pick((7, 7, 7, 1, 2, 3, 4, 5, 6, 10, 12, 13, 16, 17)), pick((7, 7, 7, 1, 2, 3, 4, 5, 6, 10, 12, 13, 16, 17))
        depth, shins, pushed = f32(0.46 + pick((r.uniform(-0.1, 0.3), r.uniform(0, 1)))), [r.random() < 0.6 for _ in '36'], m.read(his + 1633, 1)[0]
        hit_at = tuple(f32(v + r.uniform(-0.6, 0.9)) for v in where[0])
        put(his + 1552, 'i3f', b, *hit_at), put(his + 1568, 'B', 1), put(his + 1572, 'i', own_part), put(his + 1578, 'B', shins[0]), put(his + 1581, 'B', shins[1]), put(his + 1596, 'f', depth), put(his + 1624, 'i', -1000), put(his + 1628, 'i', other_part)
        low = r.random() < 0.5
        made['joints'] = {j: tuple(f32(v + d) for v, d in zip(where[0], (r.uniform(-0.3, 0.3), r.uniform(0.05, 1.3) if j == 10 else r.uniform(0.6, 1.1) if j == 0 and not low else r.uniform(0, 0.8), r.uniform(-0.5, 0.5)))) for j in (0, 3, 6, 10)}
        far = pick((0.02, 0.02, 0.3))
        for i, j in enumerate(JOINTS): put(object_ + 0x508 + 12 * i, '3f', *(v + r.uniform(-far, far) for v in made['joints'][j]))
        bent = []
        for i in range(4):
            done = m.call(0x140842BE0, object_, his + 1552, i)
            bent.append(struct.unpack('<f', struct.pack('<I', done.xmm0 & 0xFFFFFFFF))[0])
        ways, fine = [f32(r.uniform(0, 360)) for _ in 'ab'], [pick((0.0, 0.0, 1.0, f32(r.random()))) for _ in 'ab']
        for p, v in zip((a, b), fine): put(m.pointer(bodies.shared + 184) + 4 * p, 'f', v)
        table = m.pointer(bodies.shared + 24) + 0x228D4 + 0x16A8
        put(table + 88 * a + 4 * b, 'f', ways[0]), put(table + 88 * b + 4 * a, 'f', ways[1])
        foot = lambda j: made['joints'][j]
        # whether he notices it: the bodies' distance around its own limits
        near_miss = f32(pick((depth, r.uniform(0.3, 0.7))))
        put(his + 1568, 'B', touched := r.random() < 0.4), put(his + 1596, 'f', near_miss)
        made['ball'] = 0
        done = m.call(NOTICE, object_, out)
        shift = struct.unpack('<3f', m.read(his + 1612, 12))
        noticed.append((sides[1] + struct.pack(NOTICED, near_miss, touched, pushed, *shift, bent[0], bent[3], (a > 10) == (b > 10)), struct.pack('<i', integer(done) & 0xFF)))
        seen['noticed' if integer(done) & 0xFF else 'not noticed'] += 1
        put(his + 1568, 'B', 1), put(his + 1596, 'f', depth)
        done = m.call(JUDGE, object_, b)
        result = integer(done)
        given = b''.join(sides) + struct.pack('<' + MEETING, b, own_part, other_part, *shins, depth, *hit_at, pushed, *bent, *ways, fine[0] <= 0 and fine[1] < 1) + struct.pack('<16f', size, foot(10)[1], foot(0)[1], *foot(3)[1:], *foot(6)[1:], *(f32(size * v) for v in STANDING))
        given += struct.pack('<2f', foot(3)[0], foot(6)[0]) + struct.pack('<f', bodies.rate)
        frames.append((given, struct.pack('<i', result)))
        seen[result] += 1
    print({k: seen[k] for k in sorted(seen, key=str)})
    bad = compare(library, 'notice', [noticed], '<' + SIDE + NOTICED[1:], '<i', store and store.replace('.bin', '_notice.bin'))
    return compare(library, 'judge', [frames], '<' + 2 * SIDE + MEETING + '16f2ff', '<i', store, [limits]) or bad


SIDE_OF = ('action', 'before', 'clip', 'frame', 'touch', 'last', 'jump', 'lands', 'limb', 'phase', 'duel', 'form', 'by', 'side', 'work', 'strength', 'reaches', 'lunges', 'let_go', 'held', 'air', 'mixing', 'keeper', 'owns')


def reach(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """The second half of 0x140844CB0: no recorded collision, made-up opponent near him. Most cases are built around one of the seven causes and then disturbed."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, f32 = bodies.put, r.choice, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0])
    floats = lambda at, n: struct.unpack('<%df' % n, m.read(at, 4 * n))
    balls, order = m.synthetic('ball of the next frames', 32), m.synthetic('order', 64)
    m.define(balls, bytes(32), 'balls', 'made up'), m.define(order, bytes(64), 'order', 'made up')
    def number(e, name: str) -> None: m.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', made[name]))[0])
    def joint(e) -> None: out = m.reg('rdx'); put(out, '3f', *made['joints'][m.reg('r8') & 0xFF]), m.reg('rax', out)
    m.replace(NOTICE, lambda e: m.reg('rax', 0)), m.replace(0x141EB51A0, joint)
    m.replace(0x140A6CF70, lambda e: m.reg('rax', balls + 16 * (m.reg('rdx') & 0xFF != 1)))
    m.replace(0x1406EAD40, lambda e: m.reg('rax', made['nimble'])), m.replace(0x140A55D40, lambda e: m.reg('rax', made['steered']))
    m.replace(0x1406B4C10, lambda e: m.reg('rax', 1)), m.replace(0x140A6D420, lambda e: m.reg('rax', 0))
    m.replace(m.pointer(m.pointer(m.pointer(PLAYERS + 8) and m.pointer(m.pointer(PLAYERS + 8) + 2008) + 0xAC0) + 0x20), lambda e: number(e, 'speed'))
    m.mu.ctl_flush_tb()
    for _ in range(int(count)):
        a = r.randrange(1, 11) + pick((0, 11))
        b = r.randrange(1, 11) + (0 if a > 10 else 11)
        cause, near, facing = pick((0, 1, 3, 4, 5, 6, 7)), r.uniform(0.1, 1.05) * pick((1, 1, 1, 1.6)), r.uniform(0, 360)
        way = math.radians(facing + pick((0, 0, 180)) + r.uniform(-35, 35)) if cause in (3, 6) else r.uniform(0, 6.3)
        places = [tuple(map(f32, (r.uniform(-20, 20), 0, r.uniform(-20, 20))))]
        places.append((f32(places[0][0] + math.sin(way) * near), 0.0, f32(places[0][2] + math.cos(way) * near)))
        bodies.owner = pick((a, a, b, 255)) if cause != 5 else pick((a, a, a, 255))
        put(bodies.holder, 'i', bodies.owner)
        sides, step = [], None
        for p, place in zip((a, b), places):
            of = lambda table: m.pointer(bodies.registry + table + 40 * p)
            his, act, live, object_ = of(40 * 0xBF), of(6600), of(40 * 0xF3), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
            upside = cause == (3 if p == a else 6)
            n = dict.fromkeys(SIDE_OF, 0) | dict(action=13 if p == b and cause in (4, 7) and r.random() < 0.9 else 16 if r.random() < 0.05 else pick((0, 2, 3, 4, 8, 10, 13, 20, 72, 89, r.choice([x for x in range(94) if x not in (15, 17)]))),
                                                 clip=pick((930, 931, 1217, 1218, 1219, 1220, 929, 932)) if upside else r.randrange(4376, 4383) if cause == 1 and p == b else r.randrange(1, 4389),
                                                 frame=r.randrange(0, 40), strength=r.randint(35, 99), owns=bodies.owner == p, phase=pick((1, 1, 1, 0, 2)))
            n['touch'] = max(0, n['frame'] + r.randint(-6, 3))
            heading = f32((facing + pick((0, 0, 0, 180 if cause in (3, 6) else 0)) + r.uniform(-55, 55)) % 360)
            go = math.radians(heading + r.uniform(-60, 60))
            size = r.uniform(0.05, 0.14) * (r.random() < 0.95)
            moves, shift, moved = [f32(math.sin(go) * size), f32(math.cos(go) * size)], [f32(r.uniform(-0.02, 0.02)) for _ in 'xz'], r.random() < 0.3
            put(act + 1, 'B', n['action']), put(act + 24, 'H', n['clip']), put(act + 26, 'H', n['frame']), put(act + 28, 'H', n['touch']), put(act + 68, 'B', n['phase']), put(live + 0x70 + 40, 'B', n['strength'])
            put(object_ + 2761, 'B', n['action']), put(object_ + 2784, 'H', n['clip']), put(object_ + 8, '3f', *place), put(object_ + 32, 'f', heading), put(his + 1364, 'f', heading), put(his + 1372, '3f', *place)
            put(his + 1396, '3f', moves[0], 0, moves[1]), put(his + 1456, 'i', pick((0, 0, 1, 2, 5))), put(his + 1612, '3f', *((shift[0], 0, shift[1]) if moved else (0, 0, 0))), put(his + 1633, 'B', moved)
            if p == a: step, object_a, n['strength'] = (moves[0], 0, moves[1]), object_, m.call(ABILITY, object_, 40).rax & 0xFF
            sides.append(struct.pack('<' + SIDE, *(n[k] for k in SIDE_OF), heading, 0, 0, *place, *bodies.run(his), 0, 0, 0))
            pulls = r.random() < 0.9
            put(act + 8, 'Q', pulls << 28)
        put(m.pointer(bodies.shared + 24) + 0x22E4C + 200 * a + (88 if a < 11 else 0), 'i', b)
        put(live + 308, 'B', flag := r.random() < 0.6)
        x, _, z = places[0]
        made['joints'] = {j: tuple(map(f32, (x + r.uniform(-0.3, 0.3), h + r.uniform(-0.1, 0.1), z + r.uniform(-0.3, 0.3)))) for j, h in ((3, 0.1), (6, 0.1), (7, 1.5), (8, 1.4), (10, 1.0))}
        target = made['joints'][{1: 7, 7: 7, 5: 8}.get(cause, 10)]
        off = {1: 0.25, 7: 0.17, 5: 0.27, 4: 0.09}.get(cause, 0.5)
        limbs = [tuple(f32(v + r.uniform(-off, off)) for v in target) for _ in 'ab']
        if r.random() < 0.7: limbs[r.randrange(2)] = tuple(f32(v + r.uniform(0.5, 1)) for v in target)
        put(act + 172, '3f', *limbs[0]), put(act + 184, '3f', *limbs[1])
        since, made['speed'], made['nimble'], made['steered'] = r.randrange(5, 60), f32(r.uniform(14, 30)), r.random() < 0.3, r.random() < 0.4
        put(object_a + 0xB10, 'B', 0), put(object_a + 0x2814, 'B', since), put(object_a + 0x2820, 'i', pick((0, 1, 1000000)))
        ahead, angle = r.uniform(0.5, 2.0), math.radians(struct.unpack('<f', m.read(object_a + 32, 4))[0] + r.uniform(-35, 35))
        ball = [f32(x + math.sin(angle) * ahead), 0.11, f32(z + math.cos(angle) * ahead)]
        later = [f32(ball[0] + step[0] * 8 + r.uniform(-0.8, 0.8)), 0.11, f32(ball[2] + step[2] * 8 + r.uniform(-0.8, 0.8))]
        put(balls, '3f', *ball), put(balls + 16, '3f', *later), put(order + 8, '3i', 0, 255, 0)
        done = m.call(OUTER, object_a, 0, order)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        kind, by, number_ = struct.unpack('<3i', m.read(order + 8, 12))
        tackles = flag if made['steered'] else sides[1][0] == 13
        given = b''.join(sides) + struct.pack('<6f', *limbs[0], *limbs[1]) + struct.pack('<4i', tackles, pulls, made['nimble'], since) + struct.pack('<f', made['speed'])
        given += b''.join(struct.pack('<3f', *v) for v in (*(made['joints'][j] for j in (3, 6, 7, 8, 10)), step, ball, later)) + struct.pack('<f', bodies.rate)
        frames.append((given, struct.pack('<2i', kind, number_)))
        seen[kind, number_] += 1
    print(dict(sorted(seen.items())))
    return compare(library, 'reach', [frames], '<' + 2 * SIDE + '6f4if24ff', '<2i', store)


def stagger(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """How a stagger or fall begins, 0x14072F3B0 with its three ways, without the call that starts the clip (0x1406F0F70) and the messages after it."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen, made, got = Bodies(m, r), [], collections.Counter(), {}, {}
    get, i32_of = (lambda at: struct.unpack('<I', m.read(at, 4))[0]), (lambda at: struct.unpack('<i', m.read(at, 4))[0])
    HEAD = 4 * (len(SIDE_OF) + 2)             # of a collider: facing, 0, height of the head
    put, pick, f32 = bodies.put, r.choice, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0])
    single = lambda bits: struct.unpack('<f', struct.pack('<I', bits & 0xFFFFFFFF))[0]
    near = lambda v, d: tuple(f32(x + r.uniform(-d, d)) for x in v)
    clips, state, given_with, balls, out = m.call(0x1406B0ED0).rax, *(m.synthetic(name, 4096) for name in ('state', 'context', 'balls', 'out'))
    for at in (state, given_with, balls, out): m.define(at, bytes(4096), 'made up', 'made up')
    order = given_with + 1924
    def joint(e) -> None: at = m.reg('rdx'); put(at, '3f', *made['joints'].get(m.reg('r8') & 0xFF, (0, 0, 0))), m.reg('rax', at)
    def step(e) -> None: at = m.reg('rdx'); put(at, '3f', *made['steps'][m.reg('r8') & 0xFF > 1]), m.reg('rax', at)
    def begun(e) -> None:
        sp = m.reg('rsp')
        got.update(clip=m.reg('rdx') & 0xFFFF, mirrored=m.reg('r9') & 0xFF, speed=struct.unpack('<f', m.read(sp + 0x28, 4))[0], fade=struct.unpack('<f', m.read(sp + 0x30, 4))[0])
    def turned(e) -> None: got.update(turns=m.reg('r9') & 0xFFFF, to=single(m.mu.reg_read(UC_X86_REG_XMM2)))
    def rows(e) -> None: got.update(row=struct.unpack('<i', m.read(m.reg('rdx'), 4))[0])
    m.replace(0x141EB51A0, joint), m.replace(0x141EB50B0, step), m.replace(0x1406F0F70, begun), m.on(0x14072F45D, lambda e: m.reg('rip', pesemu.RET_GUARD)), m.replace(0x141EB35A0, turned), m.replace(0x141EB3AE0, lambda e: None)
    m.on(0x14073145D, rows)
    def described(e) -> None: b = m.read(m.reg('r8'), 48); got.setdefault('blow', b[:36] + b[40:48])
    def angle(e) -> None: got.setdefault('side', struct.pack('<I', m.mu.reg_read(UC_X86_REG_XMM1) & 0xFFFFFFFF)), got.update(row=m.reg('rcx') & 0xFFFFFFFF)
    m.on(0x14072D5A0, described), m.on(0x14072D260, described), m.on(0x1406DE990, angle), m.on(0x141EB3830, lambda e: got.update(lands=m.reg('r9')))
    m.replace(0x140A57730, lambda e: m.reg('rax', balls)), m.replace(0x140A6CF70, lambda e: m.reg('rax', balls + 16)), m.replace(0x1406E4290, lambda e: m.reg('rax', made['legs'][m.reg('rdx') & 1]))
    m.mu.ctl_flush_tb()
    def vector(function: int, at: int) -> tuple:
        m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', 0.69444442 / bodies.rate))[0])
        m.call(function, at, out)
        return struct.unpack('<3f', m.read(out, 12))
    def first_touch(clip: int) -> int:
        m.mu.reg_write(UC_X86_REG_XMM2, 0x3F800000)
        return m.call(0x1406B03D0, clips, clip, 0, 0, 0).rax & 0xFFFF
    jumps = {}
    def jump(clip: int) -> tuple[int, int]:
        if clip not in jumps:
            jumps[clip] = (-1, -1)
            if m.call(0x1406AFBC0, clips, clip, 4).rax & 0xFF:
                ends = []
                for function in (0x1406B11E0, 0x1406B10D0): m.mu.reg_write(UC_X86_REG_XMM2, 0x3F800000), ends.append(m.call(function, clips, clip, 0, 0).rax & 0xFFFF)
                jumps[clip] = tuple(ends)
        return jumps[clip]
    sides_of = m.pointer(bodies.shared + 24) + 0x228D4 + 0x16A8
    for _ in range(int(count)):
        a, b = r.sample(range(22), 2)
        if r.random() < 0.85: b = b % 11 + (0 if a > 10 else 11)
        has_other, falls, cause, facing, apart = r.random() < 0.85, r.random() < 0.5, pick((1, 1, 2, 3, 3, 4, 5, 5, 6, 7, 7)), r.uniform(0, 360), pick((0.4, 0.9, 1.3))
        bodies.owner = pick((a, a, b, 255)); put(bodies.holder, 'i', bodies.owner)
        places = [tuple(map(f32, (r.uniform(-20, 20), 0, r.uniform(-20, 20))))]
        places.append((f32(places[0][0] + r.uniform(-apart, apart)), 0.0, f32(places[0][2] + r.uniform(-apart, apart))))
        sides, runs, all_steps, centres = [], [], [], []
        for p, place in zip((a, b), places):
            of = lambda table: m.pointer(bodies.registry + table + 40 * p)
            his, act, live, object_ = of(40 * 0xBF), of(6600), of(40 * 0xF3), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
            n = dict.fromkeys(SIDE_OF, 0) | dict(action=pick((2, 3, 4, 11, 12, 13, 13, 14, 14, 56, 56, 58, 60, 61, 72, r.randrange(94))) if p == b else pick((16, 17)), before=pick((2, 3, 4, 4, 5, 6, 7, 7, 13, 72, pick((56, 57, 58, 59, 60, 61, 69)), r.randrange(94))),
                                                 clip=pick((930, 1217, 1218, 1219, 931)) if r.random() < 0.3 else pick((3286, 3291, 3304, 3943, 3948, 3948)) if r.random() < 0.25 else r.randrange(1, 4389),
                                                 frame=r.randrange(0, 40), phase=pick((0, 1, 1, 2, 2, 3, 4, 5)), reaches=r.random() < 0.6, lunges=r.random() < 0.15, owns=bodies.owner == p)
            n['jump'], n['lands'] = jump(n['clip'])
            n['touch'] = pick((0, max(0, n['frame'] + r.randint(-6, 6))))
            if cause == 7 and p == b: n['action'], n['phase'] = pick((13, 13, 13, 11)), pick((1, 1, 2))
            heading = f32((facing + (pick((0, 0, 180, 90)) if p == b else 0) + r.uniform(-40, 40)) % 360)
            go, size, gait = math.radians(heading + pick((0, 0, 0, 180, 90)) + r.uniform(-60, 60)), r.uniform(0.0, 0.16), pick((0, 0, 0, 2, 1, 5))
            moves, shift, moved = [f32(math.sin(go) * size), f32(math.cos(go) * size)], [f32(r.uniform(-0.08, 0.08)) for _ in 'xz'], r.random() < 0.4
            head, speed, touched = near((place[0], 0.9, place[2]), 0.6), f32(r.uniform(0, 28)), pick((0, 3, 6, 7, 7))
            swapped, marked, ground = r.random() < 0.5, r.random() < 0.5, r.random() < 0.3
            put(act + 1, 'B', n['action']), put(act + 24, 'H', n['clip']), put(act + 26, 'H', n['frame']), put(act + 28, 'H', n['touch']), put(act + 60, 'B', touched), put(act + 68, 'B', n['phase'])
            put(act + 8, 'Q', swapped << 36 | n['lunges'] << 16 | n['reaches'] << 15 | marked << 7 | ground << 2), put(act + 84, 'f', speed), put(act + 196, '3f', *head)
            put(object_ + 2761, 'B', n['action']), put(object_ + 2763, 'B', n['before']), put(object_ + 2784, 'H', n['clip']), put(object_ + 8, '3f', *place), put(object_ + 32, 'f', heading)
            put(object_ + 1056, 'i', 1), put(object_ + 852, 'i', n['clip']), put(object_ + 860, 'f', n['frame'] / bodies.rate)  # the running clip and its time
            put(his + 1364, 'f', heading), put(his + 1372, '3f', *place), put(his + 1396, '3f', moves[0], 0, moves[1]), put(his + 1456, 'i', gait), put(his + 1472, '3f', *(centre := near(place, 0.15)))
            put(his + 1612, '3f', *((shift[0], 0, shift[1]) if moved else (0, 0, 0))), put(his + 1633, 'B', moved)
            runs.append(vector(0x140A6C8F0, his)), all_steps.append(vector(0x140A6C6D0, his)), centres.append(centre)
            keeper = m.call(0x140A638C0, bodies.shared, p).rax & 0xFF
            sides.append(struct.pack('<' + SIDE, *((keeper if k == 'keeper' else n[k]) for k in SIDE_OF), heading, 0, head[1], *place, *runs[-1], 0, 0, 0))
            if p == a: own_facing = heading
            if p == a: own, act_a, object_a, his_a, shift_a = n, act, object_, his, (shift[0], 0, shift[1]) if moved else (0, 0, 0)
        part, shins, met_at = pick((7, 7, 10, 1, 2, 3, 4, 5, 6)), [r.random() < 0.4 for _ in '36'], near(places[0], 0.9)
        put(his_a + 1552, 'i3f', b, *met_at), put(his_a + 1572, 'i', part), put(his_a + 1578, 'B', shins[0]), put(his_a + 1581, 'B', shins[1])
        put(sides_of + 88 * a + 4 * b, 'f', way := f32(r.uniform(0, 360)))
        gait, moving = pick((0, 1, 2, 2, 3, 3)), r.randrange(0, 12)
        put(act_a + 64, 'B', gait), put(object_a + 0x281B, 'B', moving), put(object_a + 15128, 'f', size := f32(r.uniform(0.92, 1.12))), put(m.pointer(bodies.registry + 64) + 0x2914, 'B', kind := pick((0, 1, 2, 4, 7, 8, 9, 10, r.randrange(20))))
        go, fast = math.radians(facing + r.uniform(-40, 40)), pick((0.02, 0.06, 0.1, 0.13))
        made['steps'] = [(f32(math.sin(go) * fast * k), 0.0, f32(math.cos(go) * fast * k)) for k in (1, r.uniform(0.7, 1.3))]
        x, _, z = places[0]
        made['joints'] = {j: tuple(map(f32, (x + r.uniform(-0.6, 0.6), h + r.uniform(-0.3, 0.3), z + r.uniform(-0.6, 0.6)))) for j, h in ((3, 0.4), (6, 0.4), (10, 1.2))}
        if r.random() < 0.4:                      # in the air, above the head of the other one or not
            made['joints'][10] = (made['joints'][10][0], f32(size * 1.7975 + r.uniform(-0.05, 0.6)), made['joints'][10][2])
            if r.random() < 0.8: head = (head[0], f32(made['joints'][10][1] - r.uniform(-0.1, 0.7)), head[2]); put(m.pointer(bodies.registry + 6600 + 40 * b) + 200, 'f', head[1]); sides[1] = sides[1][:HEAD] + struct.pack('<f', head[1]) + sides[1][HEAD + 4:]
            if r.random() < 0.4:                  # legs behind him, trunk ahead
                for j, far in ((3, -0.3), (6, -0.3), (10, 0.35)):
                    y, along, across = made['joints'][j][1], far + r.uniform(-0.25, 0.25), r.uniform(-0.3, 0.3)
                    s, c = math.sin(math.radians(own_facing)), math.cos(math.radians(own_facing))
                    made['joints'][j] = tuple(map(f32, (x + s * along + c * across, y, z + c * along - s * across)))
        flight, ball = near((0, 0, 0), 9), near(made['joints'][10], pick((0.2, 0.6)))
        made['legs'] = [r.random() < 0.4, r.random() < 0.5]
        put(balls, '3f', *flight), put(balls + 16, '3f', *ball)
        m.mu.reg_write(UC_X86_REG_XMM1, 0x3E4CCCCD)
        slow, low, recovery = single(m.call(0x1406E7CE0, object_a).xmm0), m.call(0x1406EC200, object_a, 5).rax & 1, m.call(ABILITY, object_a, 41).rax & 0xFF
        blow = near((0, 0, 0), 1)
        put(order, '2i3f3f2i', 1 if has_other else 2, part, *blow, 0, 0, 0, b if has_other else 255, cause)
        put(given_with + 20, '3f', *near((0, 0, 0), 1)), put(object_a + 9312, 'I', get(object_a + 9312) & ~0x60 | (mark_60 := pick((0, 0x20, 0x40, 0x60)))), put(object_a + 2765, 'B', limb := pick((14, 13, 0))), put(state, 'Q', 0x1425DF250 if falls else 0x1425DF138)
        put(state + 8, 'i', last := pick((255, a, b, r.randrange(22))))  # who made him stagger the last time
        last_duels = last < 22 and m.read(m.pointer(bodies.registry + 6600 + 40 * last) + 1, 1)[0] == 72
        start = m.read(object_a + 13024, 4)
        flying = m.call(0x14046F230, balls, out) and struct.unpack('<f', m.read(out, 4))[0]
        near_ball = math.dist(ball, made['joints'][10]) < 0.4
        touch = first_touch(own['clip'])
        got.clear()
        done = m.call(BEGIN, state, object_a, given_with)
        if 'clip' not in got: sys.exit('the original stopped: ' + done.stop)
        given = b''.join(sides) + struct.pack('<7i', has_other, falls, cause, part, *shins, m.read(his_a + 1633, 1)[0]) + struct.pack('<4f', *met_at, way)
        given += b''.join(struct.pack('<3f', *v) for v in (blow, shift_a, *made['steps'], all_steps[1], head, *centres, made['joints'][3], made['joints'][6], made['joints'][10]))
        given += struct.pack('<f6iif', size, gait, moving, touch, swapped, marked, ground, touched, speed) + struct.pack('<if5if', kind, flying, near_ball, *made['legs'], last_duels, recovery, slow) + struct.pack('<4if', low, mark_60 != 0, limb == 14, i32_of(m.pointer(bodies.registry + 624) + 4504), bodies.rate) + start
        result = struct.pack('<3i2fifI', got['row'], got['clip'], got['mirrored'], got['speed'], got['fade'], got.get('turns', 0), got.get('to', 0), *struct.unpack('<I', m.read(object_a + 13024, 4))) + got['blow'] + got['side'] + struct.pack('<i', got.get('lands', 0))
        frames.append((given, result))
        seen['fall' if falls else 'stagger'] += 1; seen[got['row']] += 1; seen['turns'] += 'turns' in got
    print(len(seen) - 3, 'rows', dict(seen.most_common(8)))
    return compare(library, 'stagger', [frames], '<' + 2 * SIDE + '7i4f33ff7if' + 'if5if4ifI', '<3i2fifI4i2f2i2fifi', store)


def recovery(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """When a stagger (0x14072DD90) or a fall (0x14072DBD0) may be left, and when for an action that he is asked for (0x14072E450, 0x14072E360)."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, f32 = bodies.put, r.choice, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0])
    clips, (state, given_with, out) = m.call(0x1406B0ED0).rax, (m.synthetic(name, 256) for name in ('state', 'context', 'out'))
    for at in (state, given_with, out): m.define(at, bytes(256), 'made up', 'made up')
    def joint(e) -> None: put(m.reg('rdx'), '3f', 0, made['knees'][m.reg('r8') & 0xFF == 5], 0), m.reg('rax', m.reg('rdx'))
    m.replace(0x141EB51A0, joint), m.replace(0x1406E68C0, lambda e: m.reg('rax', made['frame'])), m.replace(0x140A6CF70, lambda e: m.reg('rax', out)), m.mu.ctl_flush_tb()
    def cancel(clip: int, number: int) -> int:
        m.mu.reg_write(UC_X86_REG_XMM2, 0x3F800000)
        return m.call(CANCEL, clips, clip, 0, number).rax & 0xFFFF
    used = [c for c in range(3200, 3300)] + [c for c in range(4280, 4389)] + [c for c in range(880, 940)]
    for_step = lambda at, step: put(at + 9308, 'b', step)
    phase, stopped = m.pointer(bodies.registry + 624) + 4460, m.pointer(bodies.shared + 24) + 0x25930
    for _ in range(int(count)):
        p, falls = r.randrange(22), r.random() < 0.4
        his, object_ = m.pointer(bodies.registry + 40 * 0xBF + 40 * p), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
        clip = pick((3240, 3233, 3257, 4321, 4326, 3255, 3259, 2053, 2054, 2055)) if r.random() < 0.2 else pick(used)
        entries = m.call(0x1406AFBC0, clips, clip, 5).rax & 0xFF
        made['frame'] = max(0, cancel(clip, r.randrange(entries)) + r.randint(-1, 7)) if entries and r.random() < 0.85 else r.randrange(0, 90)
        hard, place, dead, pushed, by, depth = r.random() < 0.5, pick((0, 0, 1, 1, 2, 3, 4, 5)), pick((0, 0, 0, 0, 0, 0, 1, 2)), r.random() < 0.4, pick((255, r.randrange(22))), f32(r.uniform(0.3, 0.55))
        at, facing, back = tuple(f32(r.uniform(-20, 20)) for _ in range(3)), f32(r.uniform(0, 360)), f32(r.uniform(0, 360))
        far, way = pick((0.8, 1.45, 1.6, 2.9, 3.1, 6)), r.uniform(0, 6.3)
        ball = (f32(at[0] + math.sin(way) * far), f32(r.uniform(0, 4)), f32(at[2] + math.cos(way) * far))
        soon = (f32(at[0] + r.uniform(-1.6, 1.6)), 0.0, f32(at[2] + r.uniform(-1.6, 1.6)))
        bodies.owner = pick((p, 255, r.randrange(22))); put(bodies.holder, 'i', bodies.owner)
        work, near, size = pick((0, 17, 3)), r.random() < 0.15, f32(r.uniform(0.92, 1.12))
        made['knees'] = [f32(r.uniform(0.25, 0.8)) for _ in 'ab']
        put(state, 'Q', 0x1425DF250 if falls else 0x1425DF138), put(state + 12, '2B', hard, place), put(given_with + 32, '3f', *ball), put(out, '3f', *soon)
        put(phase, 'i', 2 if dead == 1 else 1), put(stopped, 'B', dead == 2)
        put(his + 1552, 'i', by), put(his + 1596, 'f', depth), put(his + 1633, 'B', pushed), put(his + 1488, 'i', work)
        put(m.pointer(bodies.shared + 24) + 0x247D4 + 4 * p, 'f', back)
        put(object_ + 8, '3f', *at), put(object_ + 32, 'f', facing), put(object_ + 2784, 'H', clip), put(object_ + 15128, 'f', size)
        put(object_ + 2768, 'B', m.read(object_ + 2768, 1)[0] & ~4 | near << 2)
        ability = m.call(ABILITY, object_, 41).rax & 0xFF
        done = m.call(0x14072DBD0 if falls else 0x14072DD90, state, object_, given_with)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        step, action = pick((1, 1, 2)), pick((2, 4, 4, 7, 8, 9, 10, 13, 21, 56, 58, 61, 69))
        for_step(object_, step)
        gives = m.call(0x14072E360 if falls else 0x14072E450, state, object_, action)
        if not gives.ok: sys.exit('the original stopped: ' + gives.stop)
        given = struct.pack('<6if', falls, clip, made['frame'], hard, place, dead != 0, depth if pushed and by < 22 else 0) + struct.pack('<11f', *at, *ball, *soon, facing, back)
        frames.append((given + struct.pack('<4i4f', bodies.owner < 22 and bodies.owner != p, ability, work, near, *made['knees'], size, bodies.rate) + struct.pack('<2i', step, action), struct.pack('<2i', done.rax & 0xFF, gives.rax & 0xFF)))
        seen['fall' if falls else 'stagger', done.rax & 0xFF, gives.rax & 0xFF] += 1
    put(phase, 'i', 1), put(stopped, 'B', 0)
    print(dict(seen))
    return compare(library, 'recovery', [frames], '<6i12f4i4f2i', '<2i', store)


def upset(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """Whether what he does can be interrupted by a stagger or a fall, 0x14072E840."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen, made = Bodies(m, r), [], collections.Counter(), {}
    put, pick, f32 = bodies.put, r.choice, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0])
    clips, state = m.call(0x1406B0ED0).rax, m.synthetic('state', 256)
    m.define(state, bytes(256), 'made up', 'made up')
    def joint(e) -> None: put(m.reg('rdx'), '3f', 0, made['trunk'], 0), m.reg('rax', m.reg('rdx'))
    m.replace(0x141EB51A0, joint), m.replace(0x1406E68C0, lambda e: m.reg('rax', made['frame'])), m.mu.ctl_flush_tb()
    def cancel(clip: int, number: int) -> int:
        m.mu.reg_write(UC_X86_REG_XMM2, 0x3F800000)
        return m.call(CANCEL, clips, clip, 0, number).rax & 0xFFFF
    looked_at = (1807, 1808, 1809, 1810, 1812, 1814, 1818, 1819, 1820, 1821, 1822, 1833, 1857, 1865, 2393)
    for _ in range(int(count)):
        p, falls = r.randrange(22), r.random() < 0.5
        his, object_ = m.pointer(bodies.registry + 40 * 0xBF + 40 * p), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
        action = pick((4, 8, 9, 10, 8, 9, 10, 11, 12, 14, 14, 56, 57, 58, 59, 60, 61, r.randrange(94), r.randrange(94)))
        clip = pick((3056, 3082, 3091, 3055)) if action == 4 and r.random() < 0.7 else pick(looked_at) if action in (8, 9, 10) and r.random() < 0.4 else pick((85, 98, 100, 99)) if action == 14 and r.random() < 0.3 else r.randrange(1, 4389)
        entries = m.call(0x1406AFBC0, clips, clip, 5).rax & 0xFF
        made['frame'] = max(0, cancel(clip, pick((0, entries - 1))) + r.randint(-3, 3)) if entries and r.random() < 0.8 and action in (11, 12) else r.randrange(0, 12) if action == 4 else r.randrange(0, 60)
        step, kind, height = pick((4, 16, 19, r.randrange(20))) if r.random() < 0.3 else r.choice((0, 1, 2, 3, 5)), pick((-1, 18, 26, 73, 124, 135, 137)) if r.random() < 0.35 else r.randrange(150), r.randrange(12)
        flags, settled, reaches, held, free_from = pick((0, 0x800)) | pick((0, 0, 0x20, 0x40)) | pick((0, 0x100)), r.random() < 0.25, r.randrange(8), r.random() < 0.15, max(0, made['frame'] + r.randint(-4, 4))
        pushed, by, depth, size = r.random() < 0.5, pick((255, r.randrange(22))), f32(r.uniform(0.35, 0.55)), f32(r.uniform(0.92, 1.12))
        made['trunk'] = f32(size * (1.91 + 2.135) / 2 + r.uniform(-0.1, 0.3))
        jostling = m.pointer(object_ + 3136 + 8 * 14 + 5416)
        put(state, 'Q', 0x1425DF250 if falls else 0x1425DF138), put(jostling + 24, 'B', settled)
        put(his + 1552, 'i', by), put(his + 1596, 'f', depth), put(his + 1633, 'B', pushed)
        put(object_ + 2761, 'B', action), put(object_ + 2784, 'H', clip), put(object_ + 9308, 'B', step), put(object_ + 10066, 'h', kind), put(object_ + 10068, 'b', height), put(object_ + 9312, 'I', struct.unpack('<I', m.read(object_ + 9312, 4))[0] & ~0x960 | flags)
        put(object_ + 2765, 'B', reaches), put(object_ + 14211, 'B', m.read(object_ + 14211, 1)[0] & ~8 | held << 3), put(object_ + 0x3A10, 'H', free_from), put(object_ + 15128, 'f', size)
        done = m.call(0x14072E840, state, object_)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        given = struct.pack('<14i', action, clip, made['frame'], step, kind, height, flags >> 11 & 1, settled, reaches, flags & 0x60, flags >> 8 & 1, held, free_from, falls) + struct.pack('<4f', depth if pushed and by < 22 else 0, made['trunk'], size, bodies.rate)
        frames.append((given, struct.pack('<i', done.rax & 0xFF)))
        seen[action, done.rax & 0xFF] += 1
    print(len(seen), 'answers', dict(seen.most_common(14)))
    return compare(library, 'upset', [frames], '<14i4f', '<i', store)


def balance(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """The part of 0x1406F9B70 that keeps the balance, entered in its middle."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, pick, f32 = bodies.put, r.choice, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0])
    m.on(0x1406FA146, lambda e: m.reg('rip', pesemu.RET_GUARD)), m.mu.ctl_flush_tb()
    table = m.pointer(bodies.shared + 24) + 0x228D4 + 0x16A8
    for _ in range(int(count)):
        a, b = r.sample(range(22), 2)
        facing, sides, steps = r.uniform(0, 360), [], []
        for p in (a, b):
            of = lambda table_: m.pointer(bodies.registry + table_ + 40 * p)
            his, action, heading, strength = of(40 * 0xBF), pick((0, 2, 2, 3, 3, r.randrange(94))), f32((facing + r.uniform(-30, 30)) % 360), r.randint(40, 99)
            size, go = r.uniform(0.055, 0.16), r.uniform(0, 6.3)
            step = (f32(math.sin(go) * size), 0.0, f32(math.cos(go) * size))
            put(of(6600) + 1, 'B', action), put(of(40 * 0xF3) + 0x70 + 40, 'B', strength), put(his + 1364, 'f', heading), put(his + 1396, '3f', *step)
            sides.append(struct.pack('<2if', action, strength, heading)), steps.append(step)
        his, object_ = m.pointer(bodies.registry + 40 * 0xBF + 40 * a), m.pointer(m.pointer(PLAYERS + 8 * a) + 2008)
        side = pick((90, 270))
        ways, pushed, before = [f32((facing + side + r.uniform(-60, 60)) % 360), f32((facing + side + 180 + r.uniform(-60, 60)) % 360)], r.random() < 0.9, pick((1000000, r.randint(-20000, 1000000)))
        put(table + 88 * a + 4 * b, 'f', ways[0]), put(table + 88 * b + 4 * a, 'f', ways[1]), put(his + 1552, 'i', b), put(his + 1633, 'B', pushed), put(object_ + 0x2820, 'i', before)
        m.mu.reg_write(UC_X86_REG_RSI, object_), m.mu.reg_write(UC_X86_REG_R14, object_ + 0xAB8)
        done = m.call(0x1406F9DE8)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        after = m.read(object_ + 0x2820, 4)
        frames.append((b''.join(sides) + struct.pack('<i2f', pushed, *ways) + struct.pack('<6f', *steps[0], *steps[1]) + struct.pack('<if', before, bodies.rate), after))
        seen['loses' if struct.unpack('<i', after)[0] < before else 'gains or full'] += 1
    print(dict(seen))
    return compare(library, 'balance', [frames], '<2if2ifi2f6fif', '<i', store)


def ball(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    pesemu.STACK_SIZE //= 2
    bodies, blows, hips, seen = Bodies(m, r), [], [], collections.Counter()
    put, pick, f32 = bodies.put, r.choice, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0])
    path, made = m.pointer(bodies.registry + 64), {}
    keepers = [next((q for q in range(11) if m.read(m.pointer(bodies.registry + 624) + 5960 + 11 * t + q, 1)[0] and m.read(bodies.teams[t] + 19456 + 4 * q, 4) == bytes(4)), 255) for t in (0, 1)]
    def beside(e) -> None:
        if 'legs' in made: m.reg('rax', made['legs'][m.reg('rdx') & 1]), m.reg('rip', m.pointer(m.reg('rsp'))), m.reg('rsp', m.reg('rsp') + 8)
    def gives(name: str, kind: str): return lambda e: (m.write(m.reg('rdx'), struct.pack('<' + kind, *made[name])), m.reg('rax', m.reg('rdx')))
    m.on(0x1406E4290, beside)
    m.replace(0x141EB51A0, gives('middle', '3f')), m.replace(0x141EB51F0, gives('turned', '4f')), m.replace(0x141EB54F0, lambda e: m.reg('rax', 1))
    # contacts: 16 records, 16 nodes for the finer body, 3 parts of the plain one with a node each
    room = m.alloc(4096)
    records, nodes, lists, number = room, room + 1024, room + 2048, room + 3072
    m.replace(0x14081D8E0, lambda e: m.reg('rax', number)), m.replace(0x14081D8B0, lambda e: m.reg('rax', made['plain'][m.reg('rdx') & 0xFF][0]))
    m.replace(0x14081D900, lambda e: m.reg('rax', next((lists + 64 * i for i, (part, _) in enumerate(made['plain']) if part == m.reg('rdx') & 0xFF), 0)))
    m.mu.ctl_flush_tb()
    fine, any_part = {0: 0, 1: 7, 10: 1, 13: 4, 2: 12, 11: 2, 15: 6}, (0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 16, 17)
    for _ in range(int(count)):
        p = r.randrange(22) if r.random() < 0.9 else pick((keepers[0], 11 + keepers[1]))
        state, object_ = m.pointer(bodies.registry + 6600 + 40 * p), m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
        action, part, facing, way = pick((2, 3, 4, 7, 7, 8, 9, 10, 14, 16, r.randrange(94))), pick(any_part), f32(r.uniform(0, 360)), r.uniform(0, 2 * math.pi)
        speed, up = pick((55, 65, 70, 75, 60, 90)) / 3.6 * r.uniform(0.93, 1.07), r.uniform(-0.5, 0.5)
        flies, jump = [f32(speed * v) for v in (math.cos(up) * math.sin(way), math.sin(up), math.cos(up) * math.cos(way))], pick((0, r.randrange(1, 20)))
        lands, use = pick((0, jump + r.randrange(1, 20))), pick((0, 0, 1, 13))
        frame, made['legs'] = max(0, pick((jump, lands, 10)) + r.randint(-2, 2)), [r.random() < 0.5 for _ in 'ab']
        put(state + 1, 'B', action), put(state + 26, 'H', frame), put(state + 30, '2H', jump, lands), put(state + 60, 'B', use), put(object_ + 32, 'f', facing)
        put(path + 10512, 'i', p), put(path + 10516, 'B', part), put(path + 10518, 'B', 1), put(path + 10592, '3f', *flies)
        done = m.call(BALL_HITS, object_, m.pointer(m.pointer(PLAYERS + 8 * p) + 2016), p)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        blows.append((struct.pack('<5if3f4i', action, frame, jump or -1, lands or -1, p % 11 == keepers[p // 11], facing, *flies, part, *made['legs'], use), struct.pack('<i', done.rax & 0xFF)))
        seen['staggers' if done.rax & 0xFF else 'stands it'] += 1

        del made['legs']
        turned = [r.gauss(0, 1) for _ in range(4)]
        made['middle'], made['turned'] = [f32(r.uniform(-20, 20)), f32(r.uniform(0.6, 1.1)), f32(r.uniform(-20, 20))], [f32(v / math.hypot(*turned)) for v in turned]
        size, near = f32(r.uniform(0.92, 1.12)), lambda: [f32(v + r.gauss(0, 0.2)) for v in made['middle']]
        met = [(pick(tuple(fine)), near()) for _ in range(r.randrange(0, 4))]
        made['plain'] = [(q, near()) for q in r.sample((1, 2, 4, 7, 8), 3)] if r.random() < 0.6 else []
        for i, (index, at) in enumerate(met): put(records + 64 * i, '<2h4Bf3f'[1:], 0, 0, 1, 0, 0, index, 0, *at), put(nodes + 24 * i, '3Q', records + 64 * i, 0, nodes + 24 * i + 24 if i + 1 < len(met) else 0)
        for i, (_, at) in enumerate(made['plain']): put(lists + 64 * i + 16, 'Q', nodes + 512 + 24 * i), put(nodes + 512 + 24 * i, '3Q', records + 512 + 64 * i, 0, 0), put(records + 512 + 64 * i, '3f3f', 0, 0, 0, *at)
        put(room + 3200 + 32, 'Q', nodes if met else 0), put(number, 'i', len(made['plain'])), put(object_ + 15008, '2Q', room + 3200, room), put(object_ + 15128, 'f', size)
        asked = [m.call(0x1406E4290, object_, side) for side in (0, 1)]
        if not all(done.ok for done in asked): sys.exit('the original stopped: ' + asked[0].stop + asked[1].stop)
        touched = [done.rax & 0xFF for done in asked]
        contacts = [(fine[index], at) for index, at in met] + made['plain']
        contacts += [(2, (0, -99, 0))] * (6 - len(contacts))
        hips.append((struct.pack('<8f', *made['middle'], *made['turned'], size) + b''.join(struct.pack('<i3f', q, *at) for q, at in contacts), struct.pack('<2i', *touched)))
        seen['at the hips'] += any(touched)
    kinds, out, world = [], m.alloc(256), m.alloc(16)
    put(world, 'Q', bodies.shared)
    for part, action, limb in ((part, action, limb) for part in range(19) for action in (4, 7, 10, 11, 12, 13, 14, 15, 21, 58) for limb in range(20)):
        put(path + 10512, 'i', 5), put(path + 10516, 'B', part), put(m.pointer(bodies.registry + 6600 + 40 * 5) + 1, 'B', action), put(m.pointer(bodies.registry + 6600 + 40 * 5) + 5, 'B', limb)
        done = m.call(0x140A18690, 0, out, world)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        kinds.append((struct.pack('<3i', part, action, limb), m.read(out, 4))), seen.update(['kind %d' % struct.unpack('<i', kinds[-1][1])])
    print(dict(seen))
    bad = compare(library, 'ball_blow', [blows], '<5i4f4i', '<i', store) | compare(library, 'contact_kind', [kinds], '<3i', '<i', store and store.replace('.bin', '_kinds.bin'))
    return compare(library, 'at_hips', [hips], '<8f' + 'i3f' * 6, '<2i', store and store.replace('.bin', '_hips.bin')) or bad


def possession(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    """0x140A19290 while the match runs, with a made-up owner, three opponents (beside him, at the ball, on his way to it) and a ball."""
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m, POSSESSION)
    me, world, records = m.reg('rcx'), *struct.unpack('<2Q', m.read(m.reg('r8'), 16))
    pesemu.STACK_SIZE //= 2
    bodies, frames, seen = Bodies(m, r), [], collections.Counter()
    put, pick, f32 = bodies.put, r.choice, (lambda v: struct.unpack('<f', struct.pack('<f', v))[0])
    given_to, order, info, lists = m.synthetic('order', 64), m.synthetic('who loses it', 32), m.pointer(bodies.registry + 624), m.pointer(world + 24)
    m.define(given_to, struct.pack('<2Q', world, records) + bytes(48), 'order', 'as in the frame'), m.define(order, bytes(32), 'answer', 'made up')
    lists_out = order + 16
    ball, touch = m.pointer(bodies.registry + 64), m.pointer(world + 224) + 1574552
    put(info + 4460, 'i', 1), put(info + 5960, '22B', *[1] * 22), put(bodies.registry + 1024, 'Q', 0)
    for p in range(22): put(m.pointer(bodies.registry + 40 * 0xBF + 40 * p) + 1488, 'i', 0)
    ids = [struct.pack('<Q', m.call(0x140A62FE0, world, p).rax) for p in range(22)]
    minds, comer = [m.call(0x140A489F0, bodies.registry, p).rax for p in range(22)], 0
    square = lambda v: f32(v * v)
    world_touches = m.pointer(world + 224)
    put(world_touches + 0x1900, '2i', 2, 1)
    before = m.call(0x140A3E190, world_touches, 1).rax                               # the touch before the newest one
    speed_of = lambda v: f32(f32(math.sqrt(f32(square(v[0] / 16) + square(v[2] / 16)))) * f32(3.6))
    away = lambda a, b: f32(square(f32(a[2] - b[2])) + square(f32(a[0] - b[0])))
    for _ in range(int(count)):
        p = r.randrange(22)
        rivals = r.sample([q for q in range(22) if (q < 11) != (p < 11)], 2)
        action, off_balance = pick((2, 3, 4, 4, 4, 5, 5, 6, 7, 8, 9, 10, 13, 15, 16, 16, 16, 17, 18, 21, 21, 72)), False
        facing, frame = f32(r.uniform(0, 360)), r.randrange(0, 60)
        way, touches = pick((facing, f32(r.uniform(0, 360)))), pick((0, max(1, frame + r.randint(-9, 4))))
        place = tuple(map(f32, (r.uniform(-40, 40), 0, r.uniform(-25, 25))))
        at, far = math.radians(facing + pick((0, 0, 180)) + r.uniform(-100, 100) * r.random()), pick((r.uniform(0.1, 1.7), r.uniform(0.5, 4.5), r.uniform(1, 7), r.uniform(29, 31)))
        now = tuple(map(f32, (place[0] + math.sin(at) * far, 0.11, place[2] + math.cos(at) * far)))
        after = tuple(map(f32, (now[0] + r.uniform(-0.2, 0.2), 0.11, now[2] + r.uniform(-0.2, 0.2))))
        go, speed = math.radians(facing + pick((0, 0, 0, 1)) * r.uniform(-180, 180) + r.uniform(-20, 20)), pick((r.uniform(0.03, 0.16), r.uniform(0.0, 0.03)))
        gait = pick((0, 1, 2, 3, 3, 5, 5))
        step = tuple(map(f32, (math.sin(go) * speed, 0, math.cos(go) * speed)))
        others = []
        for n in range(2):      # beside him; at the ball
            if n == 0 and far < 1.7 and r.random() < 0.7:
                share, turned = r.uniform(0.2, 1.1), math.radians(r.uniform(-20, 20))
                where, heading = tuple(map(f32, (place[0] + math.sin(at + turned) * far * share, 0, place[2] + math.cos(at + turned) * far * share))), f32((facing + r.uniform(-75, 75)) % 360)
                if r.random() < 0.6: at_ = math.radians(heading); after = tuple(map(f32, (where[0] + math.sin(at_) * r.uniform(-0.1, 1.1) + r.uniform(-0.2, 0.2), 0.11, where[2] + math.cos(at_) * 0.5)))
            else:
                turned, heading = r.uniform(0, 6.3), f32(r.uniform(0, 360))
                gap = max(0.05, math.dist((place[0], place[2]), (after[0], after[2])) + r.uniform(-2, 1))
                where = tuple(map(f32, (after[0] + math.sin(turned) * gap, 0, after[2] + math.cos(turned) * gap)))
            others.append((r.random() < 0.95, where, heading, pick((2, 7, 7, 9, 13))))
        mate = (p + 1) % 11 + 11 * (p > 10)
        met = r.random() < 0.6                                                       # the ball has met something; if not, somebody has played it
        by, kind = pick((p, p, rivals[0], rivals[0], rivals[1], mate, mate, 255)), pick((13, 13, 13, 13, 13, 13, 9, 10, 11, 12, 14)) if met else pick((1, 3, 6, 6, 7, 8, 15))
        if not met: by = pick((p, p, p, rivals[0], mate))
        elif by == 255: kind = 14
        earlier = pick((p, p, p, rivals[0], mate))
        since, course, level = pick((1, 1, 2, r.randrange(60))), pick((math.degrees(at), facing, r.uniform(0, 360))) + r.uniform(-60, 60), pick((r.uniform(13, 27), r.uniform(1, 16), r.uniform(0, 60))) / 3.6
        flight = tuple(map(f32, (math.sin(math.radians(course)) * level, r.uniform(-3, 3), math.cos(math.radians(course)) * level)))
        recorded = [int(v * 16) for v in flight]
        share = 1 + pick((-1, 1)) * pick((r.uniform(3, 9), r.uniform(0, 30))) / 3.6 / max(level, 0.5)
        recorded_before = [int(v * 16 * share) for v in flight]
        if met: now = (now[0], pick((0.11, 0.11, 0.11, f32(r.uniform(0.8, 1.2)))), now[2])
        soon = tuple(f32(b + v * 0.2 + r.uniform(-0.2, 0.2)) for b, v in zip(now, flight))
        others.append((True, tuple(map(f32, (place[0] + r.uniform(-2, 2), 0, place[2] + r.uniform(-2, 2)))), f32(r.uniform(0, 360)), 2))
        his_place, his_facing = {p: (place, facing), 255: ((0, 0, 0), 0)}.get(by) or others[(*rivals, mate).index(by)][1:3]
        for q, (_, where, heading, act) in zip((p, *rivals, mate), ((True, place, facing, action), *others)):
            his, state = m.pointer(bodies.registry + 40 * 0xBF + 40 * q), m.pointer(bodies.registry + 6600 + 40 * q)
            put(his + 1364, 'f', heading), put(his + 1372, '3f', *where), put(his + 1396, '3f', *(step if q == p else (0, 0, 0))), put(his + 1456, 'i', gait if q == p else 0)
            put(state + 1, 'B', act), put(state + 8, 'Q', 0), put(state + 41, 'B', 0), put(state + 52, 'I', 0)
        lets_go, skill, ends = r.random() < 0.1, pick((26, 26, 8, 151)), max(1, frame + r.randint(-6, 6))
        put(state := m.pointer(bodies.registry + 6600 + 40 * p), 'B', m.read(state, 1)[0]), put(state + 8, 'Q', 0x200 * lets_go), put(state + 26, 'h', frame), put(state + 28, 'h', touches), put(state + 284, 'f', way), put(state + 36, 'h', ends), put(state + 54, 'h', skill)
        put(ball + 136, '3f', *now), put(ball + 176, '3f', *after)
        put(bodies.holder, 'i', p), put(touch, 'i', kind), m.write(touch + 4, ids[by] if by < 22 else struct.pack('<2i', 2, 255))
        put(touch + 16, 'i', struct.unpack('<i', m.read(info + 4504, 4))[0] - since), put(touch + 86, '3h', *recorded), put(touch + 92, '3h', *recorded_before), m.write(before + 4, ids[earlier])
        put(ball + 10568, '3f', *flight), put(ball + 136 + 40 * int(bodies.rate * 0.2 + 0.5), '3f', *soon)
        put(lists + 149438 + p, 'B', 0), put(lists + 149264 + 88 * (p > 10), 'f', kept := f32(away(place, now) * pick((1, 1, r.uniform(0.6, 1.5)))))
        for there, q, where in ((others[0][0], rivals[0], lists + 142924 + 200 * p + 88 * (p < 11)), (others[1][0], rivals[1], lists + 149260 + 88 * (p < 11))): put(where, 'i', q if there else 255)
        # one who presses, or runs to where he means to meet the ball
        data = lambda q: m.pointer(bodies.registry + 40 * 0xBF + 40 * q)
        put(data(comer) + 1488, 'i', 0)
        comer = r.choice([q for q in range(22) if (q < 11) != (p < 11) and q not in rivals])
        straight, share, aside = math.atan2(after[0] - place[0], after[2] - place[2]), r.uniform(-0.1, 1.1), pick((0, 1)) * r.uniform(-1.2, 1.2)
        length = math.dist((place[0], place[2]), (after[0], after[2]))
        stands = tuple(map(f32, (place[0] + math.sin(straight) * length * share + math.cos(straight) * aside, 0, place[2] + math.cos(straight) * length * share - math.sin(straight) * aside)))
        meets = tuple(map(f32, (after[0] + r.uniform(-1, 1), 0.11, after[2] + r.uniform(-1, 1))))
        towards = lambda to, off: math.degrees(math.atan2(to[0] - stands[0], to[2] - stands[2])) + off
        heading, end = f32(towards(meets, r.uniform(-14, 14)) % 360), math.radians(towards(meets, r.uniform(-14, 14)))
        aim, work, act = tuple(map(f32, (stands[0] + math.sin(end) * 9, 0, stands[2] + math.cos(end) * 9))), pick((2, 2, 52, 52, 1)), pick((2, 2, 3, 9))
        gave_up, points, own_frames, frames_ = act == 9 and r.random() < 0.5, r.random() < 0.9, r.randrange(0, 60), r.randrange(0, 60)
        put(data(comer) + 1488, 'i', work), put(data(comer) + 4, 'B', points), put(data(comer) + 24, '3f', *aim), put(data(comer) + 1364, 'f', heading), put(data(comer) + 1372, '3f', *stands)
        his_act = m.pointer(bodies.registry + 6600 + 40 * comer)
        put(his_act + 1, 'B', act), put(his_act + 8, 'Q', 0x200 * gave_up), put(his_act + 28, 'h', 18)
        put(minds[comer] + 5140, '3f', *meets), put(minds[comer] + 5168, 'i', frames_), put(minds[p] + 5168, 'i', own_frames)
        to_aim, to_meets = (m.call(0x140439E50, lists_out, data(comer) + 1372, at_) and struct.unpack('<f', m.read(lists_out, 4))[0] for at_ in (data(comer) + 24, minds[comer] + 5140))
        off = abs(f32(to_aim - to_meets))
        comes = not gave_up and (work == 52 or (work == 2 and points and (off if off <= 180 else 360 - off) <= 10))
        done = m.call(POSSESSION, me, order, given_to)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        lost = struct.unpack('<i', m.read(order, 4))[0] == 255
        given = struct.pack('<7i2f', action, frame, touches, lets_go, skill, ends, gait, facing, way) + b''.join(struct.pack('<3f', *v) for v in (place, step, now, after)) + struct.pack('<if5i', by == p, kept, met, kind == 13, by == p, by != p and by < 22 and (by < 11) == (p < 11), earlier == p)
        given += struct.pack('<if3f3f3ff', since, abs(f32(speed_of(recorded) - speed_of(recorded_before))), *flight, *soon, *his_place, his_facing)
        given += b''.join(struct.pack('<i3ffi', there, *where, heading_, act_) for there, where, heading_, act_ in others[:2]) + struct.pack('<fi3f3ff2i', bodies.rate, comes, *stands, *meets, heading, frames_, own_frames)
        frames.append((given, struct.pack('<i', lost)))
        seen[action, lost] += 1
        if comes and far > 1.5: seen['somebody comes', lost] += 1
        if met: seen['met', kind, 'his own' if by == p else 'mate' if by == mate else 'other', lost] += 1
    print(dict(sorted(seen.items(), key=str)))
    return compare(library, 'possession', [frames], '<7i14fif5iif9ff' + 2 * 'i4fi' + 'fi3f3ff2i', '<i', store)


def stances(library: str, exe: str, crt: str, store: str, count: str, *images: str) -> int:
    sequences, seen = [], collections.Counter()
    for image in images:
        image, _, message = image.partition('@')
        m, frames, now = MatchFrames(exe, image, crt), [], {}
        i32, flt, byte = (lambda at: struct.unpack('<i', m.read(at, 4))[0]), (lambda at: struct.unpack('<f', m.read(at, 4))[0]), (lambda at: m.read(at, 1)[0])
        eax = lambda e: struct.unpack('<i', struct.pack('<I', m.reg('rax') & 0xFFFFFFFF))[0]
        players = {}
        def begins(e) -> None:
            a = m.reg('rcx')
            if not players: players.update({m.pointer(m.pointer(PLAYERS + 8 * p) + 2008): p for p in range(22) if m.pointer(PLAYERS + 8 * p)})
            now.clear(), now.update(a=a, player=players.get(a, 255), before=flt(a + 2852), last=-1, by=255, jump=-1, lands=-1)
        def ends(e) -> None:
            a, p = now['a'], now['player']
            if p > 21: return
            registry, shared = m.pointer(REGISTRY), m.pointer(m.pointer(PLAYERS + 8 * p) + 2016)
            his, info, touch = m.pointer(registry + 40 * 0xBF + 40 * p), m.pointer(registry + 624), m.pointer(shared + 224) + 1574552
            half_line, half_area = flt(m.pointer(registry + 10920)), flt(m.pointer(registry + 10920) + 20)
            wrestles = lambda state: byte(state + 1) == 20 or byte(state + 1) == 21 and 5 <= byte(state + 57) <= 10
            state, by = (lambda q: m.pointer(registry + 6600 + 40 * q)), i32(his + 1552)
            team = m.pointer(registry + 40 * (161 + p // 11))
            keeper = next((q for q in range(11) if byte(info + 5960 + 11 * (p // 11) + q) and not i32(team + 19456 + 4 * q)), 255)
            given = (byte(a + 2761), struct.unpack('<h', m.read(a + 2786, 2))[0], now['last'], now['jump'], now['lands'], byte(a + 10263), i32(info + 4504) - i32(touch + 16), i32(his + 1488), i32(info + 4460), now['by'] == p,
                     now.get('kind', 0) == 15, i32(m.pointer(shared + 24) + 155676) == p, bool(i32(a + 9312) & 0x800), keeper == p % 11, (1 if p < 11 else -1) * flt(a + 8) < -half_line and abs(flt(a + 16)) < half_area,
                     bool(i32(a + 9312) & 0x60), wrestles(state(p)), bool(byte(his + 1633)) and by < 22 and by >= 0 and wrestles(state(by)), byte(a + 2828), byte(a + 10215) in (3, 4, 8, 9), flt(m.pointer(shared + 184) + 4 * p) <= 0, byte(a + 10161) in (6, 7, 16), now['before'], 54.0)
            frames.append((struct.pack('<22i2f', *given), struct.pack('<if', byte(a + 2823), flt(a + 2852))))
            seen[byte(a + 2823), round(flt(a + 2852), 3)] += 1
        m.on(STANCE, begins), m.on(0x1406F7E0E, ends)
        for at, name in ((0x1406F777F, 'last'), (0x1406F7853, 'last'), (0x1406F7943, 'by'), (0x1406F7CF9, 'jump'), (0x1406F7D1E, 'lands')): m.on(at, lambda e, name=name: now.update({name: eax(e)}))
        m.mu.ctl_flush_tb()
        for _ in range(int(count)):
            if message:
                kind, degrees, strength = message.split(':')
                m.messages[0] = struct.pack('<4BI8x', int(kind, 16), 0, 0, 0, int(degrees) | int(strength) << 9)
            if (end := m.frame()) != 'returned': sys.exit(f'{image}: {end}')
        sequences.append(frames)
    print(dict(sorted(seen.items())))
    return compare(library, 'stances', sequences, '<22i2f', '<if', None if store == '-' else store)


if __name__ == '__main__':
    if len(sys.argv) < 8: sys.exit(__doc__)
    sys.exit({'shares': shares, 'pushes': pushes, 'set_back': set_back, 'record': record, 'judge': judge, 'reach': reach, 'stagger': stagger, 'recovery': recovery, 'upset': upset, 'balance': balance, 'ball': ball, 'possession': possession, 'stances': stances}[sys.argv[1]](*sys.argv[2:]))
