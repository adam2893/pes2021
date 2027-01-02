#!/usr/bin/env python3
"""The steps of a team's shape (team_shape.h) against the original's functions, with made-up teams inside a frame of a match. Research tool (docs/me/slice-d.md).

usage: shape_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<steps, comma separated>]
The original's small readers (playing styles, instructions, last touch, roles of the game plan) answer from the made-up team; everything else runs on its memory.
"""
from __future__ import annotations

import collections
import ctypes
import os
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0

from command_check import Block, MatchFrames, f32, into_a_frame

REGISTRY, TEAM, PLAYER = 0x1436F3DC8, 0x140A48A30, 0x140A48A10
VIEW, SHAPE, MEN, NOBODY = 320, 33792, 11, 255
SECTION = open(os.path.join(os.environ['PES_PRIVATE'], 'gameplay/constant/constant_team.raw'), 'rb').read()[416:1280]   # basePosition.o
# name of the port's step: the original's function, and which of (view, phase, shape, places, lists, extents) it takes
STEPS = {'extents': ((0x1405FA7C0, 'vfse'),), 'lists': ((0x1405F9CD0, 'vfsl'),), 'rows': ((0x1405FBCB0, 'vsl'),), 'sides': ((0x1405FBE10, 'vsl'),),
         'staying_back': ((0x140681A20, 'vs'),), 'stretch': ((0x140680980, 'vsp'),), 'shift': ((0x14067BC10, 'vsp'),), 'widen': ((0x14067D6D0, 'vsp'),), 'for_passer': ((0x14067D4A0, 'vp'),),
         'duties': ((0x1405CE4F0, 'dw'),), 'duty_lists': ((0x140682320, 'ovsl'),), 'widths': ((0x140688300, 'vl00'), (0x140688300, 'vl10'), (0x140688300, 'vl20')), 'in_rows': ((0x140682770, 'vsp'),), 'trade': ((0x140685800, 'cvlp'),), 'gaps': ((0x140686190, 'ovsp'),),
         'stagger': ((0x1406847C0, 'ovsp'),), 'cover': ((0x140683DB0, 'ovp'),), 'hold_outer': ((0x140684390, 'vsp'),), 'wide_men': ((0x140685D70, 'ovsp'),), 'to_ball': ((0x140685270, 'vsp'),),
         'press': ((0x140682540, 'vsp'),), 'line_up': ((0x1406853F0, 'vsp'),), 'forwards': ((0x1406850E0, 'vsp'),), 'defence': ((0x140681FF0, 'ovplr'),), 'towards_rows': ((0x14067B470, 'vsp'), (0x14067C050, 'vsp')),
         'full_backs': ((0x14067EC20, 'vsp'),), 'build_up': ((0x1405F3840, 'ovsp'),), 'spare_man': ((0x1406805A0, 'vsp'),), 'leave_side': ((0x14067B540, 'vsp'),), 'target': ((0x14067C130, 'vsp'),),
         'push_up': ((0x14067E450, 'vsp'),), 'last_men': ((0x14067E6C0, 'vsp'),), 'attack': ((0x14067B640, 'ovp'),),
         'keeper': ((0x1405EC1D0, 'pck'),), 'sent': ((0x1405FC860, 'vs'),), 'best': ((0x1405FC500, 'vs'),)}
DEFENDING = ('duty_lists', 'widths', 'in_rows', 'trade', 'gaps', 'stagger', 'cover', 'hold_outer', 'wide_men', 'to_ball', 'press', 'line_up', 'forwards', 'defence')
ATTACKING = ('full_backs', 'build_up', 'spare_man', 'leave_side', 'target', 'push_up', 'last_men', 'attack')
ROW_OF = lambda role: 1 if 3 <= role <= 6 else 2 if role >= 7 else 0
FORMATIONS = ((0, 1, 1, 2, 2, 3, 4, 5, 5, 9, 9), (0, 1, 1, 2, 2, 3, 4, 4, 8, 8, 9), (0, 1, 1, 1, 3, 3, 5, 5, 6, 7, 9), (0, 1, 1, 1, 2, 2, 4, 4, 4, 9, 9), (0, 1, 1, 2, 2, 3, 3, 5, 5, 6, 9), (0, 1, 1, 2, 2, 3, 4, 4, 7, 7, 9))


class Teams:
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        self.m, self.r = m, r
        self.registry = m.pointer(REGISTRY)
        self.info, self.pitch = m.pointer(self.registry + 624), m.pointer(self.registry + 10920)
        self.team = [m.call(TEAM, self.registry, t).rax for t in (0, 1)]
        self.data = [m.call(PLAYER, self.registry, p).rax for p in range(22)]
        self.action = [m.call(0x140A48910, self.registry, p).rax for p in range(22)]
        self.register = m.pointer(self.registry + 384)
        sizes = dict(view=VIEW, shape=SHAPE, places=132, lists=312, extents=80, roles=44, params=1024, context=512, kept=156672, real_ball=12, speed=12, touch=64, owner=3072, world=448, keeper=4)
        for name, size in sizes.items():
            setattr(self, name, at := m.synthetic(name, size))
            m.define(at, bytes(size), 'made up', 'made up')
        self.duties = self.owner + 80
        m.write(self.owner + 2968, struct.pack('<3Q', self.context, self.kept, self.shape))
        self.measures = struct.unpack('<18f', m.read(self.pitch, 72))
        self.now: dict = {}
        answer = lambda va, fn: m.replace(va, lambda e: m.reg('rax', int(fn())))
        arg = lambda name: m.reg(name) & 0xFFFFFFFF
        answer(0x140A64030, lambda: self.now['styles'][arg('rcx') % 11] >> arg('rdx') & 1)
        answer(0x140A63FE0, lambda: self.now['styles'][arg('rcx') % 11] >> arg('rdx') & 1)
        answer(0x140A634E0, lambda: self.now['target_man'])
        answer(0x140A62440, lambda: self.now['target'])
        answer(0x140A50250, lambda: self.now['holder_level'])
        m.replace(0x140458740, lambda e: m.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', self.now['runs_to']))[0]))   # the way a player moves
        answer(0x1405DB800, lambda: 0)   # the men who offer themselves for a pass: not in the port
        answer(0x140A3E7D0, lambda: (m.write(m.reg('rdx'), bytes(8)), m.reg('rdx'))[1])
        answer(0x140A62E40, lambda: self.now['last_touch'])
        answer(0x140A53F90, lambda: self.now['in_hands'])
        answer(0x140A63880, lambda: self.now['penalty'])
        answer(0x140A62180, lambda: self.now['instructions'][arg('r8')])
        answer(0x140A57800, lambda: self.real_ball)
        answer(0x140A57720, lambda: self.speed)
        answer(0x140A3E190, lambda: self.touch)
        answer(0x140A74EC0, lambda: self.now['since'])
        answer(0x140A533A0, lambda: 0)
        answer(0x1408C5060, lambda: NOBODY if (n := self.now['plan_forwards'][arg('rdx')]) < 0 else n)   # the men whom the game plan sends forward first,
        answer(0x140A3B000, lambda: arg('rdx'))                                                            # by their place in the team
        records = [m.call(0x140A489D0, self.registry, t).rax for t in (0, 1)]
        self.listed = [m.call(0x141B59E20, m.call(0x140A3AF90, records[p // 11], p).rax).rax for p in range(22)]
        self.live = [m.call(0x14124DAD0, m.call(0x140A489F0, self.registry, p).rax).rax for p in range(22)]
        self.needs_goals = 0.3
        answer(0x1408C51F0, lambda: self.now['plan_roles'][arg('r8') - 1][arg('rdx')])
        answer(0x141F9C3B0, lambda: self.now['counts_men'])
        answer(0x14063FDC0, lambda: (m.write(m.reg('rcx'), struct.pack('<3f', *self.now['ball_soon'])), m.reg('rcx'))[1])
        for t in self.team: assert struct.unpack('<f', m.read(t + 592, 4))[0] == (90 if struct.unpack('<b', m.read(t + 596, 1))[0] == 1 else 270)
        m.mu.ctl_flush_tb()

    def put(self, at: int, kind: str, *values) -> None: self.m.write(at, struct.pack('<' + kind, *values))

    def made_up(self, block: bool, duties: bool, defending: bool, seated: bool, attacking: str) -> bytes:
        """A team in the original's memory; returns the same as the port's sight."""
        r, put, pick = self.r, self.put, self.r.choice
        flip, real = (lambda p: int(r.random() < p)), (lambda a, b: f32(r.uniform(a, b)))
        side, up, phase = r.randrange(2), pick((1, -1)), 0 if defending else 1 if attacking else flip(0.7)
        has_ball = phase if flip(0.8) else 1 - phase
        kind = 1 if attacking in ('build_up', 'keeper') else pick((1, 1, 1, 1, 2, 3)); restart = 1 if block and kind != 1 else pick((0, 1, 2, 3, 4, 5, 6)); restart_kind = flip(0.5); penalty = int(kind != 1 and restart == 5 and flip(0.5))
        roles = [0 if flip(0.02) else v for v in pick(FORMATIONS)]
        before = [pick((1, 2, 3, 4, 5, 6, 7, 8, 9)) if v and flip(0.1) else v for v in roles]
        plan_roles = [[pick((1, 2, 3, 4, 5, 6, 7, 8, 9)) if v and flip(0.15) else v for v in roles] for _ in (0, 1)]
        on = [1 - flip(0.04) for _ in range(MEN)]
        if defending: on = [o if v or i == 0 else 0 for i, (o, v) in enumerate(zip(on, roles))]   # only the goalkeeper is on the pitch without a role
        styles = [0 if flip(0.5) else sum(1 << n for n in range(20) if flip(0.15)) for _ in range(MEN)]
        ball = (real(-50, 50), real(0.1, 3), pick((real(-33, 33), real(-8, 8), 0.0)))
        real_ball = (f32(ball[0] + real(-3, 3)), ball[1], f32(ball[2] + real(-3, 3)))
        seen = ball if flip(0.8) else (real(-50, 50), 0.0, real(-33, 33))
        along, across = f32(seen[0] * up), seen[2]
        lines = []
        for t in (0, 1):
            way = up if t == side else -up
            back = real(-45, 15); middle = f32(back + real(4, 18)); front = f32(middle + real(4, 18))
            lines.append([f32(front * way), f32(middle * way), f32(back * way), real(-45, 45)])
        # the other side's offside line lies in front of this team more often than not
        lines[1 - side][3] = f32(real(0, 48) * up) if flip(0.8) else real(-48, 48)
        advanced = [pick((0, 0, 0, 1, 1, 4, 8, 9, 10, 15, 16)) for _ in range(4)]
        whom = [NOBODY if kind_ not in (8, 10, 15) and flip(0.9) else 11 * side + r.randrange(MEN) for kind_ in advanced]
        player = lambda: 11 * side + r.randrange(MEN)
        nearest, last_touch, receiver = player(), pick((player(), player(), NOBODY)), pick((player(), 11 * (1 - side) + r.randrange(MEN), NOBODY))
        needs_goals, level, in_hands, target_man = flip(self.needs_goals), r.randrange(5), flip(0.1), flip(0.3)
        target, holder_level, spare_back, restart_z = pick((NOBODY, NOBODY, player())), r.randrange(4), flip(0.3), real(-34, 34)
        turns = [pick((0.0, 180.0, real(0, 360))) for _ in range(3)]; wants_to, man_way, ball_way = (f32((a + real(-40, 40)) % 360) for a in turns); gait = pick((0, 2, 3, 1, 5, 7))
        best_target, overlapping = pick((NOBODY, player(), player())), pick((NOBODY, player()))
        instructions = [flip(0.5) for _ in range(7)]
        tasks, spare = [pick((0, 0, 0, 1, 1, 34, 54, 12)) for _ in range(MEN)], [flip(0.3) for _ in range(MEN)]
        self.now = dict(styles=styles, target_man=target_man, last_touch=last_touch, in_hands=in_hands, penalty=penalty, instructions=instructions, plan_roles=plan_roles, target=target, holder_level=holder_level, runs_to=man_way)

        # places of both formations, and the block on the pitch
        depth = {0: -48, 1: -20, 2: -16, 3: -6, 4: 0, 5: 4, 6: 9, 7: 15, 8: 16, 9: 20}
        spot = lambda role: [f32(depth[role] + real(-4, 4)), 0.0, pick((real(-30, 30), real(-30, 30), real(-4, 4))) if role not in (2, 5, 8) else f32(pick((1, -1)) * real(8, 30))]
        formation = [[spot(v) for v in roles] for _ in (0, 1)]
        move = real(-20, 30)
        places = [[f32(p[0] + move + real(-3, 3)), 0.0, p[2] if flip(0.8) else 0.0] for p in formation[phase]]
        rows, seats, lists = [], [], []
        for f in formation:
            row, seat = [], [[0, 0]] * MEN
            for n in range(3):
                men = sorted((i for i in range(MEN) if roles[i] and ROW_OF(roles[i]) == n), key=lambda i: f[i][2])
                for k, i in enumerate(men): seat[i] = [n, k]
                xs = [f[i][0] for i in men] or [0.0]
                row.append((f32(max(xs) + move), f32(min(xs) + move), f32(-real(5, 30)), real(5, 30), len(men), sum(on[i] for i in men)))
            rows.append(row), seats.append(seat)
        for n in range(3):
            men = sorted((i for i in range(MEN) if roles[i] and on[i] and ROW_OF(roles[i]) == n), key=lambda i: places[i][2])
            lists.append(men)
        xs = [p[0] for p, v in zip(places, roles) if v] or [0.0]; zs = [p[2] for p, v in zip(places, roles) if v] or [0.0]
        extents = [(f32(max(xs)), f32(min(xs)), f32(min(zs)), f32(max(zs)), real(0, 30)) for _ in range(4)]
        if flip(0.3): extents[3] = (*extents[3][:2], f32(-real(5, 20)), real(4, 20), extents[3][4])
        sent, staying = pick((NOBODY, NOBODY, player())), [pick((NOBODY, player())) for _ in (0, 1)]
        near = (lambda p: (f32(up * p[0] + real(-9, 9)), 0.0, f32(up * p[2] + real(-9, 9)))) if flip(0.6) else lambda p: (real(-50, 50), 0.0, real(-33, 33))
        standing = [near(p) for p in places]
        if seated:
            for men in lists:
                for a, b in zip(men, men[1:]):
                    if flip(0.4): standing[b] = (*standing[b][:2], f32(standing[a][2] + real(-4, 4)))
        kept_by = [pick((-1, -1, -1, 0, 1)) for _ in range(MEN)]   # not on the register, on it, on it and free
        # the numbers of the file, most of them a little changed
        words = list(struct.unpack('<216I', SECTION))
        for n, w in enumerate(words):
            if 0x3A000000 < (w & 0x7FFFFFFF) < 0x45000000 and flip(0.5): words[n] = struct.unpack('<I', struct.pack('<f', struct.unpack('<f', struct.pack('<I', w))[0] * r.uniform(0.7, 1.4)))[0]
        words[(672 - 8) // 4] = 1
        if flip(0.5): words[(528 - 8) // 4] = flip(0.7)
        if flip(0.3): words[(868 - 8) // 4] = flip(0.5)
        if flip(0.5): words[(264 - 8) // 4] = 256 * flip(0.7)
        if defending:
            words[(264 - 8) // 4], words[(176 - 8) // 4] = flip(0.1) | flip(0.7) << 8 | flip(0.8) << 16, flip(0.7)
            words[(308 - 8) // 4] = words[(308 - 8) // 4] & 0xFF00FFFF | flip(0.7) << 16
        if defending: words[(680 - 8) // 4] = flip(0.9)
        self.section = struct.pack('<216I', *words)
        numbers = [r.randrange(1, 11) for _ in range(5)]
        line_moves, line_way, line_given, given_line = flip(0.3), pick((0.5, 1.0, 0.0, real(0, 1), real(0, 1))), flip(0.3), real(-45, 20)
        mode, tier, tier_off, secures = r.randrange(4), r.randrange(0, 600), flip(0.1), flip(0.2)
        now, wins, won_at, given_to, anchor = r.randrange(1000, 9000), flip(0.5), 0, pick((NOBODY, NOBODY, 3)), flip(0.4)
        won_at = now - pick((10, 53, 54, 300))
        long_kick, since, detail, restart_x = (pick((1, 3, 3)), pick((0, 3, 3))), pick((0xFFFFFFFF, r.randrange(0, 600), r.randrange(200, 500))), r.randrange(4), real(-50, 50)
        holder, other_nearest = pick((NOBODY, NOBODY, r.randrange(22))), pick((NOBODY, 11 * (1 - side) + r.randrange(MEN)))
        speed = tuple(f32(x / 54) for x in (r.uniform(-25, 25), r.uniform(-4, 4), r.uniform(-25, 25))) if flip(0.7) else (real(-8, 8), 0.0, real(-8, 8))
        facing = [real(0, 360) for _ in range(22)]
        told, next_task, next_x = [real(-50, 50) for _ in range(MEN)], [pick((0, 0, 0, 50, 3)) for _ in range(MEN)], [real(-50, 50) for _ in range(MEN)]
        if flip(0.5): tasks = [50 if flip(0.1) else v for v in tasks]

        # into the original's memory
        m, v = self.m, self.view
        team, other, kept, ctx = self.team[side], self.team[1 - side], self.kept, self.context
        put(self.info + 4460, 'i', kind), put(self.info + 5460, 'i', restart), put(self.info + 5316, 'i', restart_kind), put(self.info + 5960 + 11 * side, '11B', *on)
        for t, at in ((side, team), (1 - side, other)): put(at + 596, 'bB', up if t == side else -up, has_ball if t == side else 1 - has_ball)
        put(team + 120, 'i', nearest), put(team + 47266, 'B', needs_goals), put(team + 47268, 'i', level), put(team + 41632, '11i', *tasks), put(team + 46920, '11i', *(1 - s for s in spare))
        for t in (0, 1): put(kept + 56 + 20 * t, '4f', *lines[t])
        put(kept + 149548, '3f', *ball), put(kept + 149564, 'i', receiver), put(kept + 154872 + 16 * side, '4i', *advanced), put(kept + 154936 + 16 * side, '4i', *whom)
        put(ctx + 24, 'Q', kept), put(self.real_ball, '3f', *real_ball)
        for i in range(MEN): put(self.data[11 * side + i] + 1372, '3f', *standing[i])
        for n in range(24): put(self.register + 116 * n + 13, 'B', 0), put(self.register + 116 * n + 32, 'i', NOBODY)
        for n, i in enumerate(i for i in range(MEN) if kept_by[i] >= 0): put(self.register + 116 * (n + 3) + 13, 'B', kept_by[i]), put(self.register + 116 * (n + 3) + 32, 'i', 11 * side + i)
        m.write(self.params + 8, self.section)
        put(v + 308, 'f', line_way), put(v + 312, 'B', line_moves)
        put(self.roles, '11i', *roles), put(self.extents, '20f', *(x for e in extents for x in e))
        listed = bytearray()
        for men in lists:
            for n in range(MEN): listed += struct.pack('<BBxxf', men[n], roles[men[n]], places[men[n]][2]) if n < len(men) else struct.pack('<BBxxf', 11, 255, 0)
            listed += struct.pack('<BB6x2f', len(men), len(men), real(-34, -3), real(-2, 34))
        m.write(self.lists, bytes(listed))
        put(v, '5Q', self.pitch, m.pointer(self.registry + 64), team, 0, kept), put(v + 40, 'Q', self.info), put(v + 48, '22Q', *self.data), put(v + 224, '4Q', 0, 0, self.params, ctx)
        put(v + 256, '3fBxxxi', along, abs(across), across, phase, side), put(v + 280, '3Q', self.lists, self.extents, self.roles)
        limit = f32(lines[1 - side][3] * up)
        put(v + 304, 'f', limit)
        elsewhere = [[f32(p[0] + real(-9, 9)), 0.0, f32(p[2] + real(-9, 9))] for p in places]
        shape = bytearray(SHAPE)
        def fill(to: bytearray, roles_: list, formation_: list) -> None:
            for p in (0, 1):
                for i in range(MEN): struct.pack_into('<3f', to, 15004 + 132 * p + 12 * i, *formation_[p][i]), struct.pack_into('<3f', to, 15268 + 132 * p + 12 * i, *(places[i] if p == phase else elsewhere[i])), struct.pack_into('<2i', to, 31624 + 8 * (11 * p + i), *seats[p][i])
                for n in range(3): struct.pack_into('<4f2B', to, 31504 + 60 * p + 20 * n, *rows[p][n])
            struct.pack_into('<11i', to, 16312, *roles_), struct.pack_into('<11i', to, 16268, *plan_roles[1]), struct.pack_into('<2i', to, 16120, sent, best_target), struct.pack_into('<2i', to, 33076, *staying), struct.pack_into('<i', to, 33016, overlapping)
        fill(shape, roles, formation)
        m.write(self.shape, bytes(shape))
        then = bytearray(SHAPE)
        fill(then, before, [[[p[0], 0.0, p[2] if flip(0.9) else f32(-p[2])] for p in f] for f in formation])
        m.write(team + 3144, bytes(then[:SHAPE - 1024]))
        m.write(self.places, struct.pack('<33f', *(x for p in places for x in p)))
        put(team + 47266, 'B', needs_goals), put(team + 47268, 'i', level), put(team + 41632, '11i', *tasks), put(team + 46920, '11i', *(1 - s for s in spare))
        for i in range(MEN): put(team + 620 + 64 * i, 'f', told[i]), put(team + 632 + 64 * i, 'if', next_task[i], next_x[i])
        put(team + 316, 'fB', given_line, line_given), put(team + 41620, '2iB', tier, mode, tier_off), put(team + 47267, 'B', secures), put(team + 42300, 'B', wins), put(team + 42304, 'i', won_at), put(team + 42348, 'i', given_to)
        put(team + 36360, 'i', plan := r.randrange(3)), put(team + 36360 + 4 + 5 * plan, '5B', *numbers), put(team + 36360 + 0x1469 + plan, 'B', anchor), put(other + 120, 'i', other_nearest)
        put(self.info + 4504, 'i', now), put(self.info + 4564, 'i', detail), put(self.info + 5468, 'f', restart_x), put(self.touch, 'i', long_kick[0]), put(self.touch + 28, 'i', long_kick[1])
        put(kept + 155676, 'i', holder), put(self.speed, '3f', *speed)
        for i in range(22): put(self.data[i] + 1364, 'f', facing[i])
        self.now['since'] = since
        put(team + 46824, 'B', spare_back), put(self.info + 5476, 'f', restart_z), put(self.info + 5948, 'i', NOBODY), put(m.pointer(self.registry + 64) + 10564, 'f', ball_way)
        for p in range(22): put(self.action[p] + 292, 'f', wants_to), put(self.action[p] + 64, 'B', gait)
        self.before = m.read(team + 3144, SHAPE)

        # who defends where
        opponents = [(1 - flip(0.04), f32(real(-50, 50) if flip(0.5) else up * (min(xs) + real(-5, 40))), real(-33, 33), pick((0, 0, 1, 54))) for _ in range(MEN)]
        other_roles = pick(FORMATIONS)
        extra, counts_men, keeps, since_touch, toucher, quickest = flip(0.15), flip(0.1), flip(0.1), pick((0, 3, 10, 40)), pick((NOBODY, r.randrange(22))), float(r.randrange(0, 200))
        part_frames, step = pick((20, 161, 162, 500)), pick((22, 22, 22, 22, 21, 20))
        runs_to, kept_frames, follows = [(f32(p[0] + real(-8, 8)), 0.0, f32(p[2] + real(-8, 8))) for p in standing], [pick((0, 107, 108, 500)) for _ in range(MEN)], [pick((NOBODY, 11 * (1 - side) + r.randrange(MEN))) for _ in range(MEN)]
        if duties:
            tasks = [pick((58, 58, 61, 54)) if flip(0.25) else v if flip(0.3) else 0 for v in tasks]
            put(team + 41632, '11i', *tasks), put(team + 46920, '11i', *(1 - s for s in spare))
            self.now['last_touch'] = toucher
        self.now['counts_men'] = counts_men
        put(self.info + 5960 + 11 * (1 - side), '11B', *(o[0] for o in opponents)), put(other + 41632, '11i', *(o[3] for o in opponents)), put(other + 19456, '11i', *other_roles)
        for i, o in enumerate(opponents): put(self.data[11 * (1 - side) + i] + 1372, '3f', o[1], 0, o[2])
        put(team + 46864, 'B', extra), put(kept + 104 + 4 * side, 'i', 2 if keeps else 0), put(self.touch + 16, 'i', now - since_touch), put(kept + 149572 + 88 * (1 - side), 'f', quickest)
        self.now['ball_soon'] = soon = (f32(ball[0] + real(-9, 9)), 0.0, f32(ball[2] + real(-9, 9)))
        restart_side, waits, goes_up, pushes = r.randrange(2), (flip(0.1), flip(0.1)), flip(0.2), flip(0.3)
        put(self.info + 5464, 'i', restart_side), put(team + 46858, '6B', waits[0], goes_up, 0, waits[1], 0, draws := flip(0.7)), put(team + 42252, 'i', zone := r.randrange(5)), put(team + 49450, 'B', pushes), put(team + 592, 'f', 90 if up == 1 else 270), put(other + 592, 'f', 270 if up == 1 else 90)
        put(self.info + 4516, 'i', part_frames), put(self.info + 4528, 'B', step)
        for i in range(MEN):
            put(self.data[11 * side + i] + 4, 'B', 0), put(self.data[11 * side + i] + 8, '3f', *runs_to[i])
            at, slot = team + 41676 + 52 * i, r.randrange(4)
            put(at, '13i', *(0,) * 12, slot), put(at + 12 * slot + 4, '2i', 100, 100 + kept_frames[i]), put(team + 1368 + 4 * i, 'i', follows[i])
        apart = []
        for i in range(MEN):
            to, q = standing[i], follows[i]
            apart.append(f32((to[0] - opponents[q % 11][1]) ** 2 + (to[2] - opponents[q % 11][2]) ** 2) if q < 22 else 0)
            if q < 22:
                at = kept + 142924 + 200 * (11 * side + i)
                put(at + 178 + q, 'B', rank := q % 11), put(at + 4 + 8 * (rank + 11 * (q > 10)), 'f', apart[i])
        line = [f32(up * p[0] + self.measures[0]) for p in standing]; goal = [f32(f32(f32(up * p[0] + self.measures[0]) ** 2) + f32(p[2] ** 2)) for p in standing]
        ranks = []
        for start, values in ((141748 if up == 1 else 142236, line), (141548 if up == 1 else 142036, goal)):
            order = sorted((i for i in range(MEN) if on[i]), key=lambda i: values[i]); rank = [10] * 22
            for n in range(11): put(kept + start + 8 * (n + 11 * side), 'if', 11 * side + order[n] if n < len(order) else NOBODY, values[order[n]] if n < len(order) else 0)
            for n, i in enumerate(order): rank[11 * side + i] = n
            m.write(kept + start + 178, bytes(rank)); ranks.append(rank[11 * side:][:11])
        # the list of the goal that the other team attacks has all its men
        facing_goal = 142236 if up == -1 else 141748
        for n in range(11): put(kept + facing_goal + 8 * (n + 11 * (1 - side)), 'if', 11 * (1 - side) + n if opponents[n][0] else NOBODY, 0)
        rows_kept = bytearray(464)
        for start, chance in ((8, 0.3), (96, 0.3), (184, 0.25), (272, 0.3)):
            for i in range(MEN): struct.pack_into('<ib', rows_kept, start + 8 * i, *((pick((0, 1, 2, 3)), r.randrange(5)) if flip(chance) else (ROW_OF(roles[i]) if roles[i] else 3, seats[0][i][1])))
        struct.pack_into('<11i2i2i', rows_kept, 360, *(pick((0, 33, 34, 35, 500, 500)) for _ in range(MEN)), pick((0, 0, 1, 2, 90)), 0, 11, 11)
        struct.pack_into('<I', rows_kept, 420, r.getrandbits(11) if flip(0.3) else 0), struct.pack_into('<I', rows_kept, 428, r.getrandbits(11) if flip(0.3) else 0), struct.pack_into('<B', rows_kept, 432, not flip(0.1))
        struct.pack_into('<4i2fB', rows_kept, 436, *(pick((11, r.randrange(11))) for _ in (0, 1)), flip(0.5), flip(0.5), real(0, 1), real(0, 1), pick((0, 0, 2)))
        if seated:   # everybody where the lists have him
            for i in range(MEN): struct.pack_into('<ib', rows_kept, 8 + 8 * i, 3, -1)
            for n, men in enumerate(lists):
                for k, i in enumerate(men): struct.pack_into('<ib', rows_kept, 8 + 8 * i, n, k)
        m.write(self.duties, bytes(rows_kept))
        put(shape_at := self.shape + 16132, '33f', *(f32(up * v) for p in places for v in p)), put(team + 3144 + 16132, '33f', *(f32(up * v) for p in places for v in p))
        self.before = m.read(team + 3144, SHAPE)

        given = [struct.pack('<9f', *(self.measures[i] for i in (0, 1, 4, 5, 6, 7, 8, 17, 2))), struct.pack('<if', side, up), struct.pack('<13i', phase, has_ball, kind == 1, restart, restart_kind, penalty, needs_goals, level, nearest, last_touch, receiver, in_hands, target_man),
                 struct.pack('<9f', *real_ball, *ball, along, abs(across), across), struct.pack('<8f', *lines[0], *lines[1]), struct.pack('<12i', *instructions, *numbers), struct.pack('<8i', *advanced, *whom)]
        for i in range(MEN): given.append(struct.pack('<3iI3fifif3f2if2i2f', on[i], tasks[i], spare[i], styles[i], *standing[i], kept_by[i] == 0, told[i], next_task[i], next_x[i],
                                                                 *runs_to[i], kept_frames[i], follows[i], apart[i], ranks[0][i], ranks[1][i], line[i], goal[i]))
        given += [struct.pack('<11i', *roles), struct.pack('<20f', *(x for e in extents for x in e)),
                  struct.pack('<fififiiiiiiIif2i3f22f', 54, line_moves, line_way, line_given, given_line, mode == 3, 0 if tier_off else tier // 100, secures, (wins and now - won_at >= 54) or given_to < 22, anchor, long_kick == (3, 3), since, detail, f32(up * restart_x), holder, other_nearest, *speed, *facing)]
        given += [struct.pack('<i3fi', o[0], o[1], 0, o[2], o[3]) for o in opponents] + [struct.pack('<11i3i2if3i', *other_roles, extra, counts_men, keeps, since_touch, toucher, quickest, kind, part_frames, step),
                  struct.pack('<3f6i', *soon, restart_side, not any(waits), goes_up, pushes, draws, zone),
                  struct.pack('<2i3f2if', target, gait not in (1, 5), wants_to, man_way, ball_way, holder_level, spare_back, restart_z)]
        # heading, jump and height: now and in the roster
        in_air = [[(r.randrange(40, 100), r.randrange(40, 100), r.randrange(160, 200)) for _ in (0, 1)] for _ in range(MEN)]
        self.now['plan_forwards'] = forwards = [pick((-1, r.randrange(1, MEN))) for _ in range(3)]
        for i in range(MEN):
            for at, offsets, values in ((self.live, (29, 44, 49), in_air[i][0]), (self.listed, (37, 52, 57), in_air[i][1])):
                for offset, value in zip(offsets, values): put(at[11 * side + i] + offset, 'B', value)
        put(kept + 141524, '2f', 270, 90), put(self.keeper, 'i', 11 * side)
        given += [bytes(v for one in both for v in one) for both in in_air] + [struct.pack('<3i', *forwards), bytes(176), *(struct.pack('<11i', *roles_) + bytes(132) for roles_ in plan_roles), bytes(32 * MEN + 28)]   # what only a whole frame reads is 0
        return b''.join(given)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, only: str = '') -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, lib = Teams(m, r), ctypes.CDLL(library)
    lib.match_port_call.restype = ctypes.c_char_p
    steps, seen, wrong = only.split(',') if only else list(STEPS), collections.Counter(), 0
    for n in range(int(count)):
        step = steps[n % len(steps)]
        k.needs_goals = 0.8 if step in ('sent', 'best') else 0.3
        given = k.made_up(step in ('rows', 'sides', 'keeper', *ATTACKING), step in ('duties', 'defence', 'trade'), step in DEFENDING, step in DEFENDING[3:-1], step if step in (*ATTACKING, 'keeper') else '')
        if step == 'duties' and not (done := m.call(0x1405CC070, k.world, k.context, k.shape, struct.unpack('<i', m.read(k.view + 272, 4))[0], m.read(k.view + 268, 1)[0], 0, k.params)).ok: sys.exit(done.stop)
        if step == 'extents': m.write(k.extents, struct.pack('<5f', -10000, 10000, 10000, -10000, 0) * 4)
        if step == 'lists': m.write(k.lists, (struct.pack('<hxxf', -1, 0) * 11 + bytes(16)) * 3)
        if step == 'duty_lists': m.write(k.lists, (struct.pack('<hxxf', -1, 0) * 11 + bytes(16)) * 3)
        if step == 'sides': [m.write(k.lists + 104 * n + 88, bytes(16)) for n in range(3)]
        read = lambda: (m.read(k.places, 132), m.read(k.shape, SHAPE), m.read(k.lists, 312), m.read(k.extents, 80), m.read(k.duties, 464))
        places, shape, lists, extents, duties = read()
        for function, takes in STEPS[step]:
            if not (done := m.call(function, *({'v': k.view, 's': k.shape, 'p': k.places, 'l': k.lists, 'e': k.extents, 'd': k.duties, 'o': k.owner, 'c': k.context, 'r': k.roles, 'w': k.world, 'k': k.keeper, '0': 0, '1': 1, '2': 2, 'f': m.read(k.view + 268, 1)[0]}[x] for x in takes))).ok: sys.exit(f'{step}: the original stopped: {done.stop}')
        want = read()
        parts = [ctypes.create_string_buffer(x, len(x)) for x in (step.encode(), given, k.section, k.before, shape, places, lists, extents, duties)]
        if bad := lib.match_port_call(b'shape', (Block * len(parts))(*(Block(ctypes.addressof(p), len(p)) for p in parts)), len(parts)): sys.exit(bad.decode())
        got, compared = tuple(parts[i].raw for i in (5, 4, 6, 7, 8)), {'extents': 4, 'lists': 3, 'duty_lists': 3, 'widths': 3, 'duties': 5, 'defence': 5}.get(step, 2)
        seen[step, 'changed' if want != (places, shape, lists, extents, duties) else 'same as before'] += 1
        mens = lambda x: [None if x[104 * n + 8 * i] >= MEN else (x[104 * n + 8 * i], x[104 * n + 8 * i + 1], x[104 * n + 8 * i + 4:104 * n + 8 * i + 8]) for n in range(3) for i in range(x[104 * n + 88])] + ([x[104 * n + 88:104 * n + 90] + x[104 * n + 96:104 * n + 104] for n in range(3)] if step in ('duty_lists', 'widths', 'defence') else [])
        if step == 'lists': got, want = ((x[0], x[1][:31624] + x[1][31800:], *x[2:]) for x in (got, want))   # the original writes the seats after this function
        if step == 'attack': got, want = ((x[0], x[1][:31828] + x[1][31872:], *x[2:]) for x in (got, want))   # who stays forward after a corner (0x14067C4B0): not in the port
        # 0 / 0 is one value, whatever its sign
        got, want = ((x[0].replace(b'\0\0\xc0\x7f', b'\0\0\xc0\xff'), x[1], mens(x[2]), x[3], x[4])[:compared] for x in (got, want))
        if got != want:
            wrong += 1; seen[step, 'WRONG'] += 1
            if seen[step, 'WRONG'] <= 3:
                a, b, was = (struct.unpack('<33f', x) for x in (want[0], got[0], places))
                print(step, n, 'man/axis was original port:', *(f'{i // 3}{"xyz"[i % 3]} {was[i]:.3f} {a[i]:.4f} {b[i]:.4f};' for i in range(33) if a[i] != b[i]), 'shape at', [i for i in range(0, SHAPE, 4) if want[1][i:i + 4] != got[1][i:i + 4]][:6], 'lists' if compared > 2 and want[2] != got[2] else '', [round(x, 4) for x in (*struct.unpack('<20f', want[3]), *struct.unpack('<20f', got[3]))] if compared == 4 else '')
                if compared == 5: print('   duties at', [(i, duties[i:i + 4].hex(), want[4][i:i + 4].hex(), got[4][i:i + 4].hex()) for i in range(0, 464, 4) if want[4][i:i + 4] != got[4][i:i + 4]][:8])
    print(dict(sorted(seen.items())))
    print(f'{count} teams, {wrong} different')
    return wrong != 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
