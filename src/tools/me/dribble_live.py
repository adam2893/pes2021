#!/usr/bin/env python3
"""The port of the rules for a player with the ball against the original's, in play: a steered player dribbles and every choice of a step is compared.

The match runs in the original. Where it chooses the next step of the player (0x1407B37D0) it is stopped, the port and the original choose from the same
memory (dribble_check.py), the memory is put back and the original goes on. Research tool (docs/me/slice-b.md, B5).

usage: dribble_live.py <library> <exe> <image> <ucrtbase.img> <player> <case> [same=<file>.jsonl] [written] [store=<file>]
A case is as in request_trace.py: <type, hex>:<degrees>:<strength>*<frames>,...
same: a run of dribble_trace.py with this case first; the player must go the same way, which shows that the comparison leaves nothing behind.
written: lists what the original writes while it chooses and what is not put back.
"""
from __future__ import annotations

import collections
import json
import struct
import sys
import time

from unicorn import UC_HOOK_MEM_WRITE
from unicorn.x86_const import UC_X86_REG_RIP

from dribble_check import CHOOSE, ENTRIES, ENTRY, OBJECT, ORDER, OWN, DribbleCase, compare, load_port
from match_frames import PLAYERS, MatchFrames
from move_check import PATH, REGISTRY, get
import pesemu
from pesemu import RET_GUARD, STACK, STACK_SIZE
from port_check import write_calls

ONLY_HERE = (0x141AF5100,)      # what the comparison replaces; the match itself runs the original


class Play:
    def __init__(self, library: str, exe: str, image: str, crt: str, player: int) -> None:
        self.m = m = MatchFrames(exe, image, crt)
        self.port, self.player, self.comparing = load_port(library), player, False
        self.action, self.stopped, self.case = m.pointer(m.pointer(PLAYERS + 8 * player) + 2008), None, None
        real = m._on_replaced
        def gate(uc, address, size, data) -> None:
            if self.comparing and address in ONLY_HERE: real(uc, address, size, data)
        self.gate = gate
        m.on(0x1404294C0, lambda e: self.steer())
        m.on(CHOOSE, lambda e: self.choose())
        m.mu.ctl_flush_tb()
        self.written: collections.Counter | None = None

    def steer(self) -> None:
        """The first controller's player is ours."""
        m, first = self.m, self.m.pointer(self.m.pointer(REGISTRY) + 384)
        mine = next(first + ENTRY * i for i in range(ENTRIES) if m.read(first + ENTRY * i + 13, 1)[0] == 0 and get(m.read(first + ENTRY * i + 32, 4), 0, 'I') <= 21)
        if get(m.read(mine + 32, 4), 0, 'I') != self.player: m.write(mine + 32, struct.pack('<I', self.player))

    def choose(self) -> None:
        if self.comparing or self.stopped is not None or self.m.reg('rdx') != self.action: return
        self.stopped = self.m.reg('rcx'), self.m.reg('r8')
        self.m.mu.emu_stop()

    def frame(self, message: bytes):
        """One frame of the match. Returns how it ended and the verdict about the choice in it, if there was one."""
        m, self.stopped = self.m, None
        if message: m.messages[0] = message
        end, verdict = m.frame(), None
        if self.stopped is None: return end, None
        if m.mu.reg_read(UC_X86_REG_RIP) != CHOOSE: raise RuntimeError('stopped at %#x' % m.mu.reg_read(UC_X86_REG_RIP))
        context = m.mu.context_save()
        verdict = self.judge(*self.stopped)
        m.mu.context_restore(context)
        m._stop = None
        m.mu.emu_start(CHOOSE, RET_GUARD, count=100_000_000)
        return m._stop or ('returned' if m.mu.reg_read(UC_X86_REG_RIP) == RET_GUARD else 'stopped at %#x' % m.mu.reg_read(UC_X86_REG_RIP)), verdict

    def judge(self, own: int, order_at: int):
        m, a = self.m, self.action
        anim = m.pointer(a + 2568)
        path = m.pointer(m.pointer(REGISTRY) + 64)
        request = m.pointer(order_at)
        regions = [(STACK, STACK_SIZE), (a, OBJECT), (own, OWN), (path, PATH), (request, 2304), (anim, 1024), (m.pointer(anim + 240), 1024)]
        before = [(at, m.read(at, size)) for at, size in regions]
        self.comparing, pesemu.STACK_SIZE = True, STACK_SIZE // 2        # calls start further down than the match's own
        if self.case is None:
            m._on_replaced, kept = self.gate, m._on_replaced
            self.case = DribbleCase(m, own, a)
            m._on_replaced = kept
            m.define(self.case.scratch, bytes(8192), 'movement', 'results of the readers')
            places: list[int] = []      # where the animation keeps the speed of the clip he is in
            m.on(0x141AF33A9, lambda e: self.comparing and places.append(m.reg('rax') + 8 * m.reg('rcx') + 0x14))
            self.places = places
            m.mu.ctl_flush_tb()
        c = self.case
        c.own = own
        self.places.clear()
        c.call(0x141AF3330, c.anim, 0, 0)
        c.clip_speed = c.f(self.places[0])
        body = m.pointer(c.registry + 40 * 0xF3 + 40 * self.player)
        clip = get(m.read(a + 2784, 2), 0, 'h')
        c.seconds = next((c.f(a + 860 + 20 * row) for row in range(min(c.i(a + 1056), 10)) if c.i(a + 852 + 20 * row) == clip), 0.0)
        run_on = m.pointer(c.registry + 384)
        c.made = {'energy': c.call(0x140A58550, body, self.player)[0] & 0xffffffff, 'short': c.call(0x140A581C0, body, self.player)[0] & 0xffffffff, 'elapsed': int(c.rate * c.seconds + 0.5),
                  'may_run': not c.b(run_on + 13) and c.i(run_on + 32) == self.player, 'takes': 0, 'covers': 255, 'team_frames': 0, 'wet': 0, 'staged': 0, 'gets_pass': 0, 'number': 7}
        c.moves = [c.moving(p) for p in range(22)]
        hook = None
        if self.written is not None:
            def write(uc, access, address, size, value, data) -> None:
                if not any(at <= address < at + n for at, n in regions) and not c.scratch <= address < c.scratch + 8192: self.written[address] += 1
            hook = m.mu.hook_add(UC_HOOK_MEM_WRITE, write)
            m.mu.ctl_flush_tb()
        verdict = compare(self.port, m, c, self.player, own, a, order_at, m.read(request, 2304).ljust(ORDER, b'\0'))
        if hook is not None:
            m.mu.hook_del(hook)
            m.mu.ctl_flush_tb()
        for at, data in before: m.write(at, data)
        self.comparing, pesemu.STACK_SIZE = False, STACK_SIZE
        return verdict, 'step %d clip %d at %.4f s, speed %.4f' % (get(before[1][1], 9308, 'b'), clip, c.seconds, c.clip_speed)


def main() -> None:
    library, exe, image, crt, player, case = sys.argv[1:7]
    options = dict(x.split('=', 1) for x in sys.argv[7:] if '=' in x)
    play = Play(library, exe, image, crt, int(player))
    if 'written' in sys.argv: play.written = collections.Counter()
    same = [json.loads(x) for x in open(options['same'])] if 'same' in options else []
    held = [part.split('*')[0] for part in case.split(',') for _ in range(int(part.split('*')[1]))]
    m, count, stored, off, t = play.m, collections.Counter(), [], 0, time.time()
    for n, now in enumerate(held, 1):
        kind, degrees, strength = now.split(':')
        end, judged = play.frame(struct.pack('<4BI', int(kind, 16), 0, 0, 0, round(float(degrees)) | int(strength) << 9) if kind != 'none' else b'')
        place = struct.unpack('<3f', m.read(m.pointer(PLAYERS + 8 * play.player) + 1572, 12))
        if n <= len(same) and (same[n - 1]['held'] != now or list(place) != same[n - 1]['place'] or get(m.read(play.action + 2784, 2), 0, 'h') != same[n - 1]['clip']):
            off += 1
            if off == 1: print('frame', n, 'goes another way than the recorded run', place, same[n - 1]['place'])
        if end != 'returned': print('frame', n, end)
        if judged is None:
            count['no choice'] += 1
            continue
        v, step = judged
        count[v.kind] += 1
        if v.kind != 'equal': print('frame', n, step, v.kind, v.note, {k: d for k, d in list(v.differs.items())[:6]}, flush=True)
        if v.kind == 'equal' and v.calls: stored.append(v.calls)
    print('%d frames in %d s:' % (len(held), time.time() - t), dict(count), '| frames off the recorded run:', off if same else 'not checked')
    if play.written: print('written and not put back:', [(hex(a), n) for a, n in sorted(play.written.items())][:40], len(play.written))
    if 'store' in options and stored: write_calls(options['store'], {'dribble': stored})


if __name__ == '__main__':
    if len(sys.argv) < 7: sys.exit(__doc__)
    main()
