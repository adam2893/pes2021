#!/usr/bin/env python3
"""The port of the movement rules against the original's, in play: every outfield player who moves, in every frame.

The match runs in the original, all twenty-two players and the ball. Where a player's frame of movement begins (0x1406B8340) it is stopped, and the port works
out that frame from the same memory (the facts of move_check.py, read with the original's readers). The original goes on, and what it has kept and asked of
the body at the end of the routine is compared with the port, bit for bit. Nothing of the port is written back. Where the clips then take the player is the
subject of body_trace.py and body_check. Research tool (docs/me/slice-b.md, B9: criterion B-8).

usage: move_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <player> <case> [store=<file>] [bad=<file>] [written]
The player is the one the first controller steers (-: whoever it is in the image); the case is as in request_trace.py: <type, hex>:<degrees>:<strength>*<frames>,... or none:0:0*<frames>.
store, bad: keeps the calls that are equal, or what the port was given where they are not, for match_port_test.
written: lists what the comparison leaves behind in the match's memory (it must be nothing).
"""
from __future__ import annotations

import collections
import ctypes
import os
import re
import struct
import sys
import time

from unicorn import UC_HOOK_MEM_WRITE
from unicorn.x86_const import UC_X86_REG_RIP

from dribble_live import Play
from match_frames import PLAYERS
from move_check import CONSTANTS, FRAME, GENERATOR, INFO, KEPT, MOVE, OBJECT, ORDER, PATH, CBlock, Case, get, wishes
import pesemu
from pesemu import RET_GUARD, STACK, STACK_SIZE
from port_check import write_calls

TURN, TURN_OF_FACING = 0x141EB35A0, 0x141EB571C
# 0x1406D1760: how far and how long he needs to start, to stop and to change. Not ported; no ported rule reads it.
RUN_CLIPS = [tuple(int(x) for x in row.split(',')) for row in re.findall(r'\{(\d+, \d+, \d+, \d+)\}', re.search(r'kRunClips = (.*?);', open('src/game/match/move_tables.h').read(), re.S)[1])]
NOT_PORTED = ('start_way', 'start_seconds', 'stop_way', 'stop_seconds', 'change_way', 'change_seconds')


class MovePlay(Play):
    def __init__(self, library: str, exe: str, image: str, crt: str, player: int, list_writes: bool = False) -> None:
        super().__init__(library, exe, image, crt, max(player, 0))
        m, self.player = self.m, player
        self.move = ctypes.CDLL(os.path.abspath(library)).match_port_call
        self.move.restype = ctypes.c_char_p
        world = m.pointer(m.pointer(PLAYERS))
        self.who = {m.pointer(m.pointer(PLAYERS + 8 * p) + 2008): p for p in range(22)}
        self.reader: Case | None = None
        self.begins: tuple[int, int, int] | None = None      # action object, request, where the routine returns to
        self.running: dict | None = None
        self.returns: set[int] = set()
        self.world, self.left = world, collections.Counter() if list_writes else None
        m.on(FRAME, lambda e: self.begin())
        m.mu.ctl_flush_tb()

    def steer(self) -> None:
        if self.player >= 0: super().steer()

    def choose(self) -> None: pass      # of a player with the ball: dribble_live.py

    def begin(self) -> None:
        m = self.m
        if self.comparing or self.running is not None or m.reg('rcx') not in self.who or self.begins == (m.reg('rcx'), m.reg('rdx'), m.pointer(m.reg('rsp'))): return
        self.begins = m.reg('rcx'), m.reg('rdx'), m.pointer(m.reg('rsp'))
        m.mu.emu_stop()

    def end(self) -> None:
        m, run = self.m, self.running
        if self.comparing or run is None or m.reg('rsp') != run['stack'] + 8: return
        run['theirs'], run['path_after'], self.running = m.read(run['a'], OBJECT), None, None
        run['asked'] = dict(self.reader.asked)
        self.ended.append(run)

    def frames(self, message: bytes) -> tuple[str, list[dict]]:
        m, self.ended = self.m, []
        self.begins = None
        if message: m.messages[0] = message
        end = m.frame()
        while self.begins is not None and m.mu.reg_read(UC_X86_REG_RIP) == FRAME:
            context, stack = m.mu.context_save(), m.reg('rsp')
            self.note(*self.begins[:2], stack)
            m.mu.context_restore(context)
            m._stop = None
            before = self.begins
            m.mu.emu_start(FRAME, RET_GUARD, count=100_000_000)
            if self.begins == before: self.begins = None
            end = m._stop or ('returned' if m.mu.reg_read(UC_X86_REG_RIP) == RET_GUARD else 'stopped at %#x' % m.mu.reg_read(UC_X86_REG_RIP))
        return end, self.ended

    def note(self, a: int, request: int, stack: int) -> None:
        """At the beginning of a player's frame of movement: what the port is given, and its answer."""
        m, p = self.m, self.who[a]
        kept_stack = m.read(STACK, STACK_SIZE)
        self.comparing, pesemu.STACK_SIZE = True, STACK_SIZE // 2        # calls start further down than the match's own
        if self.reader is None:
            m._on_replaced, before = (lambda real: lambda uc, address, size, data: real(uc, address, size, data) if self.replaced else None)(m._on_replaced), m._on_replaced
            self.replaced = False
            self.reader = Case(m)
            m._on_replaced = before
            m.define(self.reader.scratch, bytes(8192), 'movement', 'results of the readers')
            def hears(address: int, call) -> None:
                # A turn to a facing asks for a turn itself (0x141EB56D0); the rules did not.
                m.on(address, lambda e: None if self.comparing or self.running is None or (address == TURN and m.pointer(m.reg('rsp')) == TURN_OF_FACING) else call(e))
            self.reader.record(hears)
            m.mu.ctl_flush_tb()
        back = m.pointer(stack)
        if back not in self.returns:
            self.returns.add(back)
            m.on(back, lambda e: self.end())
            m.mu.ctl_flush_tb()
        c, hook = self.reader, None
        if self.left is not None:
            def write(uc, access, address, size, value, data) -> None:
                if not STACK <= address < STACK + STACK_SIZE and not c.scratch <= address < c.scratch + 8192: self.left[address] += 1
            hook = m.mu.hook_add(UC_HOOK_MEM_WRITE, write)
            m.mu.ctl_flush_tb()
        c.asked.clear()
        c.made = self.made(a, p)
        c.moves = [c.moving(x) for x in range(22)]
        self.replaced = True
        facts = c.facts(p, c.neighbours()) + self.run_frames(a)
        self.replaced = False
        if hook is not None:
            m.mu.hook_del(hook)
            m.mu.ctl_flush_tb()
        given = m.read(a, OBJECT)
        blocks = [given, m.read(request, ORDER), facts, m.read(c.path, PATH), given[GENERATOR:GENERATOR + 4], bytes(MOVE), CONSTANTS]
        buffers = [ctypes.create_string_buffer(b, len(b)) for b in blocks]
        error = self.move(b'move_frame', (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
        m.write(STACK, kept_stack)
        self.comparing, pesemu.STACK_SIZE = False, STACK_SIZE
        self.running = {'a': a, 'player': p, 'stack': stack, 'error': error.decode() if error else '', 'blocks': blocks, 'ours': [b.raw for b in buffers]}

    def run_frames(self, a: int) -> bytes:
        """The frames played of the four clips that can stand for his run."""
        run_set = self.m.read(a + 10161, 1)[0]
        labels = RUN_CLIPS[run_set] if run_set < len(RUN_CLIPS) else (0,) * 4
        return struct.pack('<4i', *(self.reader.call(0x1406E68C0, a, x)[0] & 0xffffffff for x in labels))

    def made(self, a: int, p: int) -> dict:
        """What move_check.py makes up, from the original's own readers."""
        m, c = self.m, self.reader
        body, team = m.pointer(c.registry + 40 * 0xF3 + 40 * p), 1 if p > 10 else 0
        whole = lambda address, *arguments: c.call(address, *arguments)[0] & 0xffffffff
        run_on, staged = m.pointer(c.registry + 384), m.pointer(c.registry + 944)
        table = m.pointer(m.pointer(a + INFO + 0x3008) + 24) + 0x24840
        return {'energy': whole(0x140A58550, body, p), 'short': whole(0x140A581C0, body, p) & 0xff, 'elapsed': whole(0x1406E6960, a + INFO), 'takes': whole(0x140A638C0, self.world, p) & 0xff,
                'covers': whole(0x140A62960, self.world, team), 'team_frames': c.call(0x14044E020, table, p)[1], 'wet': whole(0x140A3F560, m.pointer(c.registry + 704)) & 0xff,
                'staged': whole(0x1423E7FD0, staged) & 0xff if staged else 0, 'gets_pass': whole(0x140A54130, self.world, p, 3) & 0xff, 'number': whole(0x140A62D90, self.world, p, 0),
                'may_run': not c.b(run_on + 13) and c.i(run_on + 32) == p}

    def compare(self, run: dict) -> list[tuple[str, object, object]]:
        """Everything that differs: name, the original's, the port's."""
        given, theirs, ours, asked = run['blocks'][0], run['theirs'], run['ours'], run['asked']
        values = [(name, get(theirs, at, kind), get(ours[0], at, kind)) for at, kind, name in KEPT if name not in NOT_PORTED]
        values += [(name, asked.get(name), x) for name, x in wishes(self.m, ours[5], get(ours[0], 10164, 'f')).items()]
        values += [('other turns', asked.get('other', False), False), ('random', theirs[GENERATOR:GENERATOR + 4], ours[4])]
        if 'spin' not in asked and 'facing' not in asked: values.append(('spin ended', get(given, 1240, 'i') != 0 and get(theirs, 1240, 'i') == 0, get(given, 1240, 'i') != 0 and bool(ours[5][408])))
        return [v for v in values if v[1] != v[2]]


def main() -> None:
    library, exe, image, crt, player, case = sys.argv[1:7]
    store = next((x[6:] for x in sys.argv[7:] if x.startswith('store=')), '')
    bad_store = next((x[4:] for x in sys.argv[7:] if x.startswith('bad=')), '')
    play = MovePlay(library, exe, image, crt, -1 if player == '-' else int(player), 'written' in sys.argv[7:])
    held = [part.split('*')[0] for part in case.split(',') for _ in range(int(part.split('*')[1]))]
    good, bad, stored, wrong, t, bad_ends = collections.Counter(), collections.Counter(), [], [], time.time(), 0
    for n, now in enumerate(held, 1):
        kind, degrees, strength = now.split(':')
        end, runs = play.frames(struct.pack('<4BI8x', int(kind, 16), 0, 0, 0, round(float(degrees)) | int(strength) << 9) if kind != 'none' else b'')
        if end != 'returned': print('frame', n, end, flush=True); bad_ends += 1
        for run in runs:
            state, differs = run['blocks'][0][9308], [] if run['error'] else play.compare(run)
            goalkeeper = run['player'] in (0, 11)
            if not run['error'] and not differs:
                good['goalkeeper' if goalkeeper else state] += 1
                if not goalkeeper: stored.append([(b, x) for b, x in zip(run['blocks'], run['ours'])])
                continue
            what = run['error'] or ', '.join(x[0] for x in differs[:4])
            bad['goalkeeper' if goalkeeper else state, what] += 1
            if not goalkeeper: wrong.append([(b, x) for b, x in zip(run['blocks'], run['ours'])])
            if not goalkeeper and bad[state, what] <= 3: print('frame', n, 'player', run['player'], 'state', state, what, '; '.join('%s %.12r/%.12r' % v for v in differs)[:220], flush=True)
    outfield = sum(v for k, v in good.items() if k != 'goalkeeper'), sum(v for k, v in bad.items() if k[0] != 'goalkeeper')
    print('%s: %d frames in %d s; steps of outfield players %d equal, %d different; by state %s; goalkeepers (not ported) %d, %d' %
          (image.rsplit('/', 1)[-1], len(held), time.time() - t, *outfield, dict(sorted((k, v) for k, v in good.items() if k != 'goalkeeper')), good['goalkeeper'], sum(v for k, v in bad.items() if k[0] == 'goalkeeper')))
    for (state, what), count in bad.most_common(12):
        if state != 'goalkeeper': print('   %4d  state %s: %s' % (count, state, what))
    if play.left is not None: print('left behind:', [(hex(a), n) for a, n in sorted(play.left.items())][:20], len(play.left))
    if store and stored: write_calls(store, {'move_frame': stored})
    if bad_store and wrong: write_calls(bad_store, {'move_frame': wrong})
    sys.exit(bool(outfield[1] or bad_ends))


if __name__ == '__main__':
    if len(sys.argv) < 7: sys.exit(__doc__)
    main()
