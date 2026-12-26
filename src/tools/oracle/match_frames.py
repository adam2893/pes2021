#!/usr/bin/env python3
"""Runs whole frames of a captured match offline with the game's own code: its dispatcher, its job list and every match step. Research tool.

The state is a full memory image of the running game (match_image.py). One thing is replaced: the thread pool. Its jobs run one after another
in the order of the game's own phase graph. Further stated substitutions: locks and Sleep do nothing (there is one thread); the performance
counter moves on by 10 microseconds per reading; the thread block and its storage are those of a captured thread; the allocator is pesemu's.
Listeners outside the match (interface, scripts, sound) are left out and listed in `skipped`. Fail closed as in pesemu.

usage: m = MatchFrames(exe, image, ucrtbase); m.frame()       -> 'returned' or the reason for the stop
       m.rewind()                                             back to the captured frame
       m.messages[0] = kick(SHORT_PASS, 5, 245, 0.3); m.frame()     controller 0 releases a kick button, for player 5
Evidence for the addresses: docs/me/findings.md, "a whole frame offline".
"""
from __future__ import annotations

import os
import struct
import sys
from typing import Callable, NamedTuple

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RIP, UC_X86_REG_RSP

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pesemu  # noqa: E402
from match_image import MatchImage  # noqa: E402

FRAMEWORK = 0x1437F0AC8                             # -> object: +16 registry, +24 dispatcher, +32 the 40 bytes given to every frame
COMMIT, FRAME, RUN_JOB = 0x141B6EED0, 0x141B4F730, 0x141B4F930
POOL_START, POOL_START_2, POOL_WAIT = 0x141B66D90, 0x141B66DA0, 0x141B65E70
CLOCK_BASE = 0x1436EDE68                            # subtracted from the performance counter by 0x1403E8827
TLS_INDEX, TLS_ONCE = 0x1437067A0, 0x84             # the per-thread counter of initialised function statics
KIND = {0x142598FB8: 'begin', 0x142599D18: 'command', 0x14259B1A8: 'exec', 0x14259A150: 'collision init', 0x14259A130: 'collision',
        0x14259A170: 'collision end', 0x142596DE8: 'post collision', 0x14259B1D8: 'commit registry', 0x142599578: 'camera',
        0x142596E30: 'draw', 0x14259A350: 'record', 0x14259A708: 'record replay', 0x1425991E8: 'end'}
ACTIONS = 0x1436F3DC8, 6600 - 8                      # -> references to the players' action states, 40 bytes apart (GetActionState, 0x140A48910)
PLAYERS = 0x1436F3FC0                               # 22 pointers
TABLES = {0x1425988B0: 'ballcontrol', 0x142597020: 'main', 0x142597580: 'sub', 0x1425984C0: 'control', 0x1426420F0: 'referee',
          0x142642348: 'linesman'}
COMMANDS, NODE, MESSAGE_SIZE = 0x1404294C0, 832, 180  # reads one message per controller; the listener's reference to them
TLS_SLOTS = pesemu.TEB + 0x1480                      # the 64 slots of TlsGetValue in the thread block
LEFTOVER_ROOM = 0x40000
# Kick messages. Names: the game's action table (0x1434A4D50), reached through its message table (0x1426468F0).
LONG_PASS, SHORT_PASS, THROUGH_PASS, SHOOT, CENTERING = 0x50, 0x52, 0x53, 0x55, 0x57
PURE = ('_finite', '_isnan', '_fdtest', 'ceil', 'ceilf', 'floor', 'floorf', 'fmod', 'fmodf', 'modf', 'roundf', 'sqrt', 'sqrtf', 'qsort', 'memchr')


class Job(NamedTuple):
    phase: int
    kind: str
    wrapper: int
    listener: int


class Action(NamedTuple):
    kind: int                                       # seen so far: 4 dribble, 8 long pass and cross, 9 short and through pass, 10 shot
    frame: int
    contact: int                                    # the frame in which the ball is touched


def kick(kind: int, player: int, degrees: int, power: float) -> bytes:
    """The message of a released kick button as the game decodes it (0x140A65A00). 0x140927600 drops it for every player but the one named in it.
    The other bytes are as recorded: stick 0, flags 0, no receiver (0xFF)."""
    return struct.pack('<B3xHBBIBB', kind, degrees, 0, round(power * 127), 0, 0xFF, player)


def master_first(jobs: list[Job]) -> list[Job]:
    """The last collision job carries out the step; the others help and then wait for it, which never ends when they run first and alone."""
    turn = [j for j in jobs if j.kind == 'collision']
    return [turn.pop() if j.kind == 'collision' else j for j in jobs]


class MatchFrames(MatchImage):
    def __init__(self, exe: str, dump: str, library: str) -> None:
        """dump: an image, or <image>+<file of save()>, a later moment that the emulator has reached from that image."""
        dump, _, state = dump.partition('+')
        super().__init__(exe, dump, library)
        for name in ('EnterCriticalSection', 'LeaveCriticalSection', 'AcquireSRWLockShared', 'ReleaseSRWLockShared', 'Sleep'): self.import_handlers[name] = lambda e: None
        for name in ('memcpy', 'memmove'):          # a copy of 0 bytes reads nothing, also from a null pointer
            self.import_handlers[name] = lambda e, copy=self.import_handlers[name]: copy(e) if e.reg('r8') else e.reg('rax', e.reg('rcx'))
        for name in PURE:                           # the captured library's own code
            if name not in self.import_handlers: self.route_import_to_minidump(name)
        self.ticks = self.pointer(CLOCK_BASE) + 10**7
        self.import_handlers['QueryPerformanceCounter'] = self._performance_counter
        tid = self._use_captured_thread()
        self.import_handlers['GetCurrentThreadId'] = lambda e: e.reg('rax', tid)
        self.import_handlers['TlsGetValue'] = self._tls_get
        self.import_handlers['TlsSetValue'] = self._tls_set
        framework = self.pointer(FRAMEWORK)
        self.registry, self.dispatcher, self._per_frame = self.pointer(framework + 16), self.pointer(framework + 24), framework + 32
        for start in (POOL_START, POOL_START_2): self.replace(start, lambda e: e.reg('rax', 0))
        self.mu.hook_add(UC_HOOK_CODE, self._pool_wait, begin=POOL_WAIT, end=POOL_WAIT)
        self.order: Callable[[list[Job]], list[Job]] = master_first
        self.after_job: Callable[[Job], None] | None = None
        self.leftover: int | None = None            # fills the unused stack before every job, to find values that depend on leftovers
        self.messages: dict[int, bytes] = {}        # controller -> message, for the next frame only
        self.mu.hook_add(UC_HOOK_CODE, self._give_messages, begin=COMMANDS, end=COMMANDS)
        self.done: list[Job] = []
        self.skipped: dict[int, int] = {}           # listener -> its table
        self._queue: list[Job] | None = None
        if state: self.ticks, = self.load_state(state)

    def save(self, path: str) -> None: self.save_state(path, (self.ticks,))

    def _give_messages(self, uc, address, size, user) -> None:
        first = self.pointer(self.pointer(uc.reg_read(UC_X86_REG_RCX) + NODE) + 16) + 4
        for controller, message in self.messages.items(): self.write(first + MESSAGE_SIZE * controller, message)
        self.messages = {}

    def _performance_counter(self, e: pesemu.Emu) -> None:
        self.ticks += 100
        self.write(self.reg('rcx'), struct.pack('<Q', self.ticks))
        self.reg('rax', 1)

    def _tls_slot(self) -> int:
        index = self.reg('rcx') & 0xffffffff
        if index >= 64: raise RuntimeError('thread storage slot %d is not modelled' % index)
        return TLS_SLOTS + 8 * index

    def _tls_get(self, e: pesemu.Emu) -> None: self.reg('rax', self.pointer(self._tls_slot()))

    def _tls_set(self, e: pesemu.Emu) -> None:
        self.write(self._tls_slot(), struct.pack('<Q', self.reg('rdx')))
        self.reg('rax', 1)

    def _use_captured_thread(self) -> int:
        """The block of the thread that has run most of the game's one-time initialisers: in the images so far a worker of the pool. Stack
        bounds and self pointer stay pesemu's."""
        index = struct.unpack('<I', self.read(TLS_INDEX, 4))[0]
        word = lambda at, n, form: struct.unpack(form, self.minidump.read(at, n))[0]
        def progress(t) -> int:
            slots = word(t.teb + 0x58, 8, '<Q')
            return word(word(slots + 8 * index, 8, '<Q') + TLS_ONCE, 4, '<i') if slots else -2**31
        thread = max(self.minidump.threads, key=progress)
        teb = bytearray(self.minidump.read(thread.teb, 2 * pesemu.PAGE))
        teb[8:0x18] = self.read(pesemu.TEB + 8, 0x10)
        teb[0x30:0x38] = struct.pack('<Q', pesemu.TEB)
        self._map(pesemu.TEB, 2 * pesemu.PAGE)
        self.mu.mem_write(pesemu.TEB, bytes(teb))
        self.unknown.remove_range(pesemu.TEB, pesemu.TEB + 2 * pesemu.PAGE)
        self._unknown = list(self.unknown.items)
        self._pristine[pesemu.TEB] = bytes(teb)
        return thread.tid

    def jobs(self) -> list[Job]:
        """The registered listeners of the match, by phase (longest way from the first node of the graph), then by registration."""
        head = self.pointer(self.dispatcher + 0x158)
        found, node = [], self.pointer(head)
        while node != head:
            found.append((self.pointer(node + 16), self.pointer(node + 32)))
            node = self.pointer(node)
        end_of = lambda wrapper, at: self.pointer(self.pointer(wrapper + at) + 8)
        edges = {(end_of(w, 8), end_of(w, 16)) for w, _ in found}
        depth = {self.pointer(self.dispatcher + 0x30): 0}
        for _ in edges:
            for a, b in edges:
                if a in depth: depth[b] = max(depth.get(b, 0), depth[a] + 1)
        out = []
        for wrapper, listener in found:
            table = self.pointer(listener)
            if table in KIND: out.append(Job(depth[end_of(wrapper, 8)], KIND[table], wrapper, listener))
            else: self.skipped[listener] = table
        return sorted(out, key=lambda j: j.phase)

    def objects(self) -> dict[str, int]:
        """Name -> address of every object that has a step in the exec phase."""
        players = [self.pointer(PLAYERS + 8 * i) for i in range(22)]
        out: dict[str, int] = {}
        for job in self.jobs():
            if job.kind != 'exec': continue
            for at in range(self.pointer(job.listener + 48), self.pointer(job.listener + 56), 8):
                target = self.pointer(at)
                name = 'player%d' % players.index(target) if target in players else TABLES.get(self.pointer(target), '%#x' % self.pointer(target))
                out[name + '2' if name in out else name] = target
        return out

    def action(self, player: int) -> Action:
        state = self.read(self.pointer(self.pointer(self.pointer(ACTIONS[0]) + ACTIONS[1] + 40 * player) + 16) + 8, 32)
        return Action(state[1], *struct.unpack_from('<HH', state, 26))

    def _pool_wait(self, uc, address, size, user) -> None:
        """Stands in for "wait until the pool is done": every return of a job comes back here and starts the next one."""
        if self._queue is None:
            self._stack = uc.reg_read(UC_X86_REG_RSP)
            self._queue = self.order(self.jobs())[::-1]
        elif self.after_job: self.after_job(self.done[-1])
        if self._queue:
            job = self._queue.pop()
            self.done.append(job)
            sp = (self._stack - 0x30) // 16 * 16 - 8
            if self.leftover is not None: uc.mem_write(sp - LEFTOVER_ROOM, bytes([self.leftover]) * LEFTOVER_ROOM)
            uc.mem_write(sp, struct.pack('<Q', POOL_WAIT))
            for r, v in ((UC_X86_REG_RSP, sp), (UC_X86_REG_RCX, job.wrapper), (UC_X86_REG_RDX, 0), (UC_X86_REG_RIP, RUN_JOB)): uc.reg_write(r, v)
        else:
            self._queue = None
            uc.reg_write(UC_X86_REG_RSP, self._stack + 8)
            uc.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', bytes(uc.mem_read(self._stack, 8)))[0])

    def frame(self, max_insns: int = 100_000_000) -> str:
        self.done, self._queue = [], None
        stop = self.call(COMMIT, self.registry, max_insns=1_000_000).stop
        if stop != 'returned': return 'commit of the last frame: ' + stop
        stop = self.call(FRAME, self.dispatcher, self._per_frame, max_insns=max_insns).stop
        return stop if stop == 'returned' else '%s (job %d, %s)' % (stop, len(self.done), self.done[-1].kind if self.done else 'none')
