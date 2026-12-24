#!/usr/bin/env python3
"""The match engine's ports against the original functions, inside the original game running offline (match_frames.py). Research tool.

watch: at every call of a ported function the port gets a copy of the memory first, the original runs, and both results are compared byte for
       byte. The calls can be recorded for tests/game/match_port_test.cpp.
outside: as watch (slow), and reports memory that the original changes outside the declared blocks.
made-up: as watch, for calls with made-up values instead of frames (`frames` is their number, number:seed, or for kicks number:seed:methods).
swap:  the port runs instead of the original. The frames are stored as a run for match_report.py, to compare with a run without the swap.
fault: as swap, with one number of the tuning constants changed in its last places: the comparison must then fail.

With ME_PORT_OTHER=<library of a port with a fault>, made-up kicks run in the original only when that port gives another result: this finds
inputs for rare branches.

usage: port_check.py watch|outside|made-up <library> <exe> <image> <ucrtbase.img> <functions|all> <frames> [<calls to write> [<at most, per function>]]
       port_check.py swap|fault <library> <exe> <image> <ucrtbase.img> <functions|all> <frames> <recording> <first frame> <run to write>
"""
from __future__ import annotations

import collections
import ctypes
import math
import os
import random
import struct
import sys
from typing import Callable, NamedTuple

from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.x86_const import UC_X86_REG_RCX, UC_X86_REG_RIP, UC_X86_REG_RSP, UC_X86_REG_XMM1

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import MatchFrames  # noqa: E402
from pesemu import IMAGE_BASE, STACK, STACK_SIZE  # noqa: E402
from spec_ball_motion import random_state  # noqa: E402

REGISTRY, ENVIRONMENT, MODE, FRAME_RATE = 0x1436F3DC8, 704, 26, 0x14351AE54
CONTACT, SHAKES = 60, ((2408, 228), (2448, 288))    # of the ball object: references to the corner flags and the goals, and where their shakes are
CONSTANTS = os.path.join(os.environ.get('PES_PRIVATE', ''), 'me/ball/cases.bin')  # holds the shipped ball.o section
BALL_PATH, BALL_STATE, BALL_OBJECT, KICK_RECORD = 10608, 268, 704, 288
BALL_USED = 140                                     # of a state; behind it the inertia, which is the same in all
ACTION_B, LIVE = 8 * 5 * 0xF3, 0x70                   # GetActionState_B (0x140A489F0): registry offset of player 0, 40 apart; the live data in it
PLAYER_DATA, TEAM_DATA, LINEUP = 40 * 0xBF, 40 * 0xA1, 40 * 0xA3  # GetPlayerData (0x140A48A10), GetTeamData (0x140A48A30), 0x140A489D0
PLAYERS, ACTION, STATE_OF_PLAYER = 0x1436F3FC0, 2008, 0x1406EAAF0  # the player objects; the action object in one; from there to the match's shared state
TUNING = 0x1437F4808                                # the constant files' sections, by number
PATH_REFERENCE, PATH_CHANGED = 1248, 0x140445670    # the ball's reference to the shared path; "changed", which asks for the copy at the end of the frame


class Block(NamedTuple):
    address: int                                    # 0: not in the game's memory, only an input of the port
    data: bytes


class Original(NamedTuple):
    address: int
    blocks: Callable[['PortCheck'], list[Block]]
    finish: tuple[int, int] | None = None           # function to run after a swap, and the offset from rcx of its argument


def path_blocks(c: 'PortCheck') -> list[Block]: return c.ball_world() + [c.block(c.m.reg('rcx'), BALL_STATE), c.block(c.m.reg('rdx'), BALL_PATH)]


def advance_blocks(c: 'PortCheck') -> list[Block]:
    ball = c.m.reg('rcx')
    step = struct.pack('<QQ', *divmod(c.m.mu.reg_read(UC_X86_REG_XMM1), 2**64)[::-1])[:4]
    data = c.m.pointer(c.m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH
    return c.ball_world() + [c.block(ball, BALL_OBJECT), c.block(data, BALL_PATH), Block(0, step + struct.pack('<I', c.m.reg('r8') & 0xff))]


def launch_blocks(c: 'PortCheck') -> list[Block]:
    record, more = c.m.reg('rdx'), c.arguments(3)
    return c.ball_world() + [c.block(c.m.reg('rcx'), BALL_USED), c.block(record, KICK_RECORD if record else 0), c.block(c.m.reg('r8'), BALL_PATH), c.block(c.m.reg('r9'), 12),
                             c.block(more[0], 12), c.block(more[1], 12), Block(0, struct.pack('<I', more[2] & 0xff))]


def solve_blocks(c: 'PortCheck') -> list[Block]:
    context = c.m.reg('rcx')
    record, path = c.m.pointer(context + 8), c.m.pointer(context + 16)
    live = lambda player: c.m.pointer(c.m.pointer(REGISTRY) + ACTION_B + 40 * (player if player < 22 else 0)) + LIVE  # as the original does it
    receiver, kicker = (struct.unpack('<I', c.m.read(at, 4))[0] for at in (record + 8, context + 48))
    return c.ball_world() + [c.block(record, KICK_RECORD), c.block(path, BALL_PATH), c.block(live(receiver) + 49, 1),
                             c.block(live(kicker) + 64, 4), c.block(c.m.reg('rdx'), 12), c.block(c.m.reg('r8'), 12)]


def touch_blocks(c: 'PortCheck') -> list[Block]:
    m, control = c.m, c.m.reg('rcx')
    registry = m.pointer(REGISTRY)
    info, ball, log, teams = m.pointer(registry + 624), m.pointer(control + 32), m.pointer(control + 272) + 1574552, m.pointer(registry + 10960)
    records, players = b'', b''
    for p in range(22):
        records += m.read(m.pointer(control + 352 + 40 * p), KICK_RECORD)
        action, live, data = m.pointer(registry + 6600 + 40 * p), m.pointer(registry + ACTION_B + 40 * p) + LIVE, m.pointer(registry + PLAYER_DATA + 40 * p)
        players += (m.read(info + 5960 + p, 1) + m.read(live + 49, 1) + m.read(action + 1, 1) + m.read(action + 5, 1) + m.read(action + 52, 2) + m.read(action + 26, 4) + bytes(2) +
                    m.read(live + 64, 4) + m.read(data + 1372, 4) + m.read(data + 1380, 4) + m.read(m.pointer(registry + LINEUP + 40 * (p // 11)) + 4 + 4 * (p % 11), 4) + bytes(4))
    match = m.read(info + 4504, 4) + struct.pack('<ii', m.read(m.pointer(registry + TEAM_DATA) + 597, 1) == b'\0', m.read(teams, 1) == b'\7') + m.read(log, 12) + m.read(log + 16, 4)
    return c.ball_world() + [c.block(ball, BALL_OBJECT), c.block(m.pointer(registry + 64), BALL_PATH), Block(0, records), Block(0, players), Block(0, match)]


def rebuild_blocks(c: 'PortCheck') -> list[Block]:
    m, ball = c.m, c.m.reg('rcx')
    registry = m.pointer(REGISTRY)
    data = m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH
    return c.ball_world() + [c.block(ball, BALL_OBJECT), c.block(data, BALL_PATH), c.block(m.pointer(registry + 10920), 8), c.block(m.pointer(registry + 624) + 4456, 8),
                             c.block(m.pointer(registry + 784) + 4, 4)]


def place_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rcx'), BALL_OBJECT), c.block(c.m.reg('rdx'), 12), c.block(c.m.reg('r8'), 16)]


def begin_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rcx'), BALL_OBJECT)]


def contact_blocks(c: 'PortCheck') -> list[Block]:
    m, ball = c.m, c.m.reg('rcx')
    registry, body = m.pointer(REGISTRY), m.pointer(ball + 704)
    info, actions = m.pointer(registry + 624), [m.pointer(registry + 6600 + 40 * p) for p in range(22)]
    contacts, node = b'', m.pointer(body + 32) if body else 0
    while node: contacts, node = contacts + m.read(m.pointer(node), CONTACT), m.pointer(node + 16)
    holder = next((p for p, a in enumerate(actions) if m.read(a + 8, 1)[0] & 0x20), 255)
    more = struct.pack('<3i', m.read(info + 4528, 1)[0] >= 20, holder, m.read(actions[holder] + 5, 1)[0] if holder < 22 else 0)
    shakes = (c.block(m.pointer(m.pointer(ball + at + 16) + 16) + offset, 64) if m.read(ball + at + 8, 1) != b'\0' else Block(0, bytes(64)) for at, offset in SHAKES)
    return c.ball_world() + [c.block(ball, BALL_OBJECT), c.block(m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH, BALL_PATH), c.block(m.pointer(registry + 10920), 68), Block(0, contacts),
                             Block(0, b''.join(m.read(a + 220, 64) for a in actions)), Block(0, more), *shakes]


def no_spin_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rcx'), BALL_USED), Block(0, struct.pack('<I', c.m.reg('rdx') & 0xffffffff))]


def set_piece_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    registry, player = m.pointer(REGISTRY), struct.unpack('<i', m.read(m.reg('rdx'), 4))[0]
    team, info, tables = player // 11, m.pointer(registry + 624), m.pointer(m.pointer(TUNING))
    number = lambda at: struct.unpack('<i', m.read(at, 4))[0]
    table = lambda n: m.pointer(m.pointer(tables + 8 * n) + 8)
    direct, left = (v & 0xff for v in c.arguments(2))
    side = struct.unpack('<b', m.read(m.pointer(registry + TEAM_DATA + 40 * team) + 596, 1))[0]
    more = struct.pack('<iiI', side, number(info + 5460) == 3, number(info + 4504)) + m.read(info + 5468, 12) + struct.pack(
        '<5i', number(table(21) + 56), struct.unpack('<f', m.read(table(18) + 12, 4))[0] > 0, direct, left, number(player_number(m, player)) == 1624)
    return c.ball_world() + [c.block(m.reg('r9'), KICK_RECORD), c.block(m.reg('r8'), 336), c.block(m.pointer(registry + 64), BALL_PATH), c.block(m.pointer(registry + 10920), 68),
                             c.block(m.pointer(registry + ACTION_B + 40 * player) + LIVE, 72), Block(0, more)]


KICK_KIND, COMMAND, GENERATOR = 2761, 11208, 13008 + 16  # in the action object: kind of kick, the command, the word of the generator kicks use
GET_ABILITY, PLACE_KICKING = 0x1406E6660, 32


def set_piece_error_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    registry, action, velocity, spin = m.pointer(REGISTRY), m.reg('rdx'), m.reg('r9'), m.pointer(m.reg('rsp') + 40)
    group = {32: 0, 38: 0, 50: 0, 33: 1, 39: 1, 63: 2}[m.read(action + KICK_KIND, 1)[0]]
    left = m.read(m.pointer(registry + ACTION_B + 40 * c.player_of[action]) + LIVE + 52, 1)[0] != 0
    return c.ball_world() + [c.block(velocity, 12), c.block(spin, 12), c.block(action + COMMAND, 336), c.block(m.pointer(registry + 64), BALL_PATH), c.block(m.pointer(registry + 10920), 68),
                             c.block(action + GENERATOR, 4), Block(0, struct.pack('<3i', group, c.ability, left))]


def player_number(m: MatchFrames, player: int) -> int:
    """Where the squad list keeps the number the game knows a player by (0x140A62D90)."""
    squad = m.pointer(m.pointer(REGISTRY) + LINEUP + 40 * (player // 11))
    return squad + 296 * struct.unpack('<i', m.read(squad + 4 + 4 * (player % 11), 4))[0] + 448


ORIGINALS = {
    'predict_path': Original(0x140876020, path_blocks),
    'extend_path': Original(0x140876200, path_blocks),
    'advance_ball': Original(0x140870E90, advance_blocks, (PATH_CHANGED, PATH_REFERENCE)),
    'launch_ball': Original(0x140874860, launch_blocks),
    'prepare_no_spin': Original(0x14086C1A0, no_spin_blocks),
    'solve_kick': Original(0x140865D70, solve_blocks),
    'take_touches': Original(0x140425010, touch_blocks),
    'rebuild_path': Original(0x140872570, rebuild_blocks),
    'place_ball': Original(0x1408722C0, place_blocks),
    'begin_ball_frame': Original(0x140871DA0, begin_blocks),
    'resolve_contacts': Original(0x14086D6F0, contact_blocks),
    'launch_set_piece': Original(0x140816DB0, set_piece_blocks),
    'set_piece_spin': Original(0x14081CBE0, set_piece_blocks),
    'add_set_piece_error': Original(0x140731D80, set_piece_error_blocks),
}


class CBlock(ctypes.Structure): _fields_ = [('data', ctypes.c_char_p), ('size', ctypes.c_size_t)]


class PortCheck:
    def __init__(self, library: str, m: MatchFrames, functions: list[str], mode: str) -> None:
        self.m, self.swap, self.calls_of = m, mode in ('swap', 'fault'), functions
        load = lambda path: ctypes.CDLL(os.path.abspath(path)).match_port_call
        self.port, self.other = load(library), load(os.environ['ME_PORT_OTHER']) if 'ME_PORT_OTHER' in os.environ else None
        for port in filter(None, (self.port, self.other)): port.restype = ctypes.c_char_p
        raw = open(CONSTANTS, 'rb').read()
        self.section = raw[16:16 + struct.unpack_from('<I', raw, 12)[0]]
        self.port_section = self.section
        if mode == 'fault':                         # air resistance, the first number: the seventh digit
            self.port_section = struct.pack('<I', struct.unpack_from('<I', self.section)[0] + 8) + self.section[4:]
        self.open: list[tuple[str, int, list[Block], list[bytes]]] = []
        self.calls: collections.Counter = collections.Counter()
        self.wrong: dict[str, list[str]] = collections.defaultdict(list)
        self.outside: collections.Counter = collections.Counter()
        self.recorded: dict[str, list[bytes]] = collections.defaultdict(list)
        self.record_limit = 0
        self.methods: list[int] = []
        for name in functions:
            o = ORIGINALS[name]
            m.mu.hook_add(UC_HOOK_CODE, self._enter, name, begin=o.address, end=o.address)
            if not self.swap:
                for at in return_sites(m, o.address): m.mu.hook_add(UC_HOOK_CODE, self._leave, name, begin=at, end=at)
        if mode == 'outside': m.mu.hook_add(UC_HOOK_MEM_WRITE, self._write)

    def block(self, address: int, size: int) -> Block: return Block(address, bytes(self.m.read(address, size)) if size else b'')

    def arguments(self, count: int) -> list[int]:
        """The fifth and later arguments, at the entry of a function."""
        return list(struct.unpack('<%dQ' % count, self.m.read(self.m.reg('rsp') + 0x28, 8 * count)))

    def ball_world(self) -> list[Block]:
        mode = self.m.pointer(self.m.pointer(REGISTRY) + ENVIRONMENT) + MODE
        return [Block(0, self.port_section), self.block(FRAME_RATE, 4), self.block(mode, 2)]

    def run_port(self, name: str, blocks: list[Block]) -> list[bytes]:
        buffers = [ctypes.create_string_buffer(b.data, len(b.data)) for b in blocks]
        error = self.port(name.encode(), (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
        if error: raise RuntimeError(error.decode())
        return [b.raw for b in buffers]

    def _enter(self, uc, address, size, name) -> None:
        self.calls[name] += 1
        blocks = ORIGINALS[name].blocks(self)
        results = self.run_port(name, blocks)
        sp = uc.reg_read(UC_X86_REG_RSP)
        if not self.swap:
            self.open.append((name, sp, blocks, results))
            return
        for b, data in zip(blocks, results):
            if b.address and data != b.data: self.m.write(b.address, data)
        if finish := ORIGINALS[name].finish:        # it returns to the caller
            uc.reg_write(UC_X86_REG_RCX, uc.reg_read(UC_X86_REG_RCX) + finish[1])
            uc.reg_write(UC_X86_REG_RIP, finish[0])
        else:
            self.m.reg('rax', uc.reg_read(UC_X86_REG_RCX))
            uc.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0])
            uc.reg_write(UC_X86_REG_RSP, sp + 8)

    def _leave(self, uc, address, size, name) -> None:
        if self.open and self.open[-1][0] == name and self.open[-1][1] + 8 == uc.reg_read(UC_X86_REG_RSP): self.compare(*self.open.pop())

    def compare(self, name: str, sp: int, blocks: list[Block], results: list[bytes]) -> None:
        after = [self.m.read(b.address, len(b.data)) if b.address else b.data for b in blocks]
        for i, (got, want) in enumerate(zip(results, after)):
            if got != want:
                at = [k for k in range(len(want)) if got[k] != want[k]]
                self.wrong[name].append('call %d, block %d: %d bytes differ, first at %d (port %s, original %s)' % (
                    self.calls[name], i, len(at), at[0], got[at[0] & ~3:][:4].hex(), want[at[0] & ~3:][:4].hex()))
        if len(self.recorded[name]) < self.record_limit:
            self.recorded[name].append(struct.pack('<I', len(name)) + name.encode() + struct.pack('<I', len(blocks)) +
                                       b''.join(struct.pack('<I', len(b.data)) + b.data + a for b, a in zip(blocks, after)))

    def call(self, name: str, *arguments: int) -> None:
        """One call of the original outside a frame, compared like the others."""
        if self.other and not self._others_differ(name, arguments): return
        r = self.m.call(ORIGINALS[name].address, *arguments, max_insns=20_000_000)
        if not r.ok: raise RuntimeError('%s: %s' % (name, r.stop))
        self.compare(*self.open.pop())

    def _others_differ(self, name: str, arguments: tuple[int, ...]) -> bool:
        for register, value in zip(('rcx', 'rdx', 'r8', 'r9'), arguments): self.m.reg(register, value)
        blocks = ORIGINALS[name].blocks(self)
        usual = self.run_port(name, blocks)
        self.port, usual_port = self.other, self.port
        try: return self.run_port(name, blocks) != usual
        finally: self.port = usual_port

    def at_first(self, name: str) -> int:
        """Stops a frame at the first call of the function, where the shared data of the match is in place. Returns its first argument."""
        found = []
        def stop(uc, address, size, user) -> None:
            if not found:
                found.append(uc.reg_read(UC_X86_REG_RCX))
                uc.emu_stop()
        self.m.mu.hook_add(UC_HOOK_CODE, stop, begin=ORIGINALS[name].address, end=ORIGINALS[name].address)
        self.m.frame()
        if not found: raise RuntimeError('the frame does not call ' + name)
        self.open.clear()
        self.calls.clear()
        return found[0]

    def _write(self, uc, access, address, size, value, data) -> None:
        if not self.open or STACK <= address < STACK + STACK_SIZE: return
        if any(b.address <= address and address + size <= b.address + len(b.data) for b in self.open[-1][2] if b.address): return
        self.outside[self.open[-1][0], uc.reg_read(UC_X86_REG_RIP), size] += 1

    def report(self) -> bool:
        for name, n in self.calls.items():
            print('%-16s %5d calls, %d with a difference' % (name, n, len({w.split(',')[0] for w in self.wrong[name]})))
            for line in self.wrong[name][:4]: print('    ' + line)
        for (name, at, size), n in sorted(self.outside.items()): print('    %s writes outside its blocks: %d bytes at instruction %#x, %d times' % (name, size, at, n))
        return bool(self.calls) and not any(self.wrong.values())


def return_sites(m: MatchFrames, function: int) -> list[int]:
    """Behind every direct call of the function in the program's code."""
    s = next(s for s in m.secs if s[2] <= function - IMAGE_BASE < s[2] + s[3])
    code_at, code = IMAGE_BASE + s[2], m.X[s[4]:s[4] + s[3]]
    out, at = [], code.find(b'\xe8')
    while at >= 0:
        if at + 5 <= len(code) and code_at + at + 5 + struct.unpack_from('<i', code, at + 1)[0] == function: out.append(code_at + at + 5)
        at = code.find(b'\xe8', at + 1)
    return out


def watch_frames(c: PortCheck, count: int) -> None:
    for number in range(count):
        if (stop := c.m.frame()) != 'returned':
            print('frame %d: %s' % (number, stop))
            break


def set_step(c: PortCheck, step: float) -> None: c.m.mu.reg_write(UC_X86_REG_XMM1, struct.unpack('<I', struct.pack('<f', step))[0])


def made_up_launches(c: PortCheck, ball: int, r: random.Random) -> None:
    """Kicks of all speeds and directions against a ball that comes in, with and without a body in its way; then their no-spin lists."""
    m, u = c.m, r.uniform
    data = m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH
    state, record, path, place, velocity, spin = (m.alloc(n) for n in (BALL_STATE, KICK_RECORD, BALL_PATH, 12, 12, 12))
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    vector = lambda size: tuple(r.gauss(0, size) for _ in range(3))
    m.write(path, m.read(data, BALL_PATH))
    m.write(record, bytes(KICK_RECORD))
    for _ in range(60):
        n = vector(1)
        size = sum(v * v for v in n) ** 0.5
        m.write(path + 136, floats(*vector(20)))
        way = vector(r.choice((0.0, 0.05, 0.3)))
        q = [r.gauss(0, 0.5) for _ in range(4)]
        m.write(path + 176, floats(*(a + b for a, b in zip(struct.unpack('<3f', m.read(path + 136, 12)), way)), *q, *vector(0.05)))
        m.write(path + 10141, struct.pack('<b', r.randrange(6)))
        m.write(path + 10568, floats(*(60 * v + r.gauss(0, 0.5) for v in way)))
        m.write(record + 236, floats(r.choice((0.0, u(0, 1), 1.0)), *(v / size for v in n), *vector(r.choice((0.0, 0.05, 0.2))), r.choice((0.0, u(0, 1), 1.0))) + struct.pack('<B', r.random() < 0.5))
        m.write(place, floats(u(-52, 52), u(0.108, 2.5), u(-34, 34)))
        m.write(velocity, floats(*r.choice((vector(12), vector(3), (0.0, u(0, 9), 0.0), (0.0, 0.0, 0.0), (0.0, u(0, 5), u(-30, 30)), (u(-30, 30), 0.0, 0.0)))))
        m.write(spin, floats(*r.choice((vector(4), (0.0, 0.0, 0.0), (u(-8, 8), 0.0, 0.0)))))
        c.call('launch_ball', state, r.choice((record, record, record, 0)), path, place, velocity, spin, r.random() < 0.7)
        m.write(state + 44, floats(*(u(-1, 1) for _ in range(18))))
        m.write(state + 116, struct.pack('<BB', r.random() < 0.9, r.randrange(4)))
        c.call('prepare_no_spin', state, r.choice((0, 1, 10, 11, r.randrange(200), r.randrange(100000), r.randrange(2**32))))


def made_up_record(c: PortCheck, r: random.Random, record: int, place: tuple[float, float, float], method: int) -> None:
    """A kick from `place` for one method, with an aim a player could have. Two numbers are not the game's: 5 many bounces, 9 a lofted pass."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    put = lambda at, *v: m.write(record + at, floats(*v))
    whole = lambda at, v: m.write(record + at, struct.pack('<i', v))
    m.write(record, bytes(KICK_RECORD))
    way, angle = r.choice((u(1, 4), u(2, 15), u(5, 40), u(20, 60))), u(0, 6.2831853)
    aim = (place[0] + way * math.sin(angle), r.choice((0.0, 0.10868593, u(0, 2.4))), place[2] + way * math.cos(angle))
    kind, frames = r.choice((1, 2, 2, 3, 4, 6, 7, 16)), r.choice((int(way * u(2, 6)) + 1, r.randrange(5, 200)))
    whole(8, r.randrange(22))
    put(32, *aim)
    m.write(record + 22, struct.pack('<B', r.choice((0, 0, 2))))
    m.write(record + 81, struct.pack('<B', r.random() < 0.2))
    put(84, u(0, 1))
    if method in (0, 9):
        if method == 9: kind = 2
        put(92, r.choice((0.0, u(0, 5), u(5, 40), u(20, 50), u(86, 95), u(-95, -86))), r.choice((60.0, 80.0, u(20, 150))))
        whole(100, r.choice((frames, frames, frames, 0)) if kind != 2 else frames)
        put(104, u(0.1, 2) if method == 9 else r.choice((0.0, 0.0, -u(0, 1))), r.choice((0.0, 0.0, u(-20, 380))), u(30, 130))
    elif method in (1, 5):
        whole(116, frames)
        m.write(record + 120, struct.pack('<bB', r.choice((0, 0, 1, 2, 3, 4)) if method == 1 else r.randrange(5, 13), r.random() < 0.5))
    elif method == 2:
        slow, low, steep = u(10, 60), u(-5, 30), u(0, 40)
        put(124, slow, slow + u(0, 80), low, low + steep, u(10, 90))
    elif method == 3:
        low = u(-40, 40)
        put(144, u(20, 130), low, low + u(0, 60))
    elif method == 4: put(156, *(r.gauss(0, 0.2) for _ in range(3)))
    elif method == 6:
        slow = u(12, 28)
        put(168, slow + u(1, 15), slow, u(14, 38), u(0, 40), u(0, 15), u(0.11, 2.5))
        put(32, r.choice((-52.5, 52.5)), u(0.11, 2.4), u(-3.6, 3.6))
        whole(4, r.choice((0, 1, 2, 3, 4)))
        if r.random() < 0.3: put(32, r.choice((-52.5, 52.5)), u(1.8, 2.4), u(-3.6, 3.6)), put(168, 30.0, 16.0, u(10, 18), u(8, 25), 0.0, u(1.5, 2.4))  # slow, from above
    elif method == 7: put(196, u(0.5, 14), *sorted((u(10, 60), u(30, 110))))
    elif method == 8: whole(208, r.choice((frames, 0)) if r.random() < 0.1 else frames)
    whole(0, kind)
    whole(88, {5: 1, 9: 0}.get(method, method))
    if r.random() < 0.2: whole(216, 1)                      # no spin at all
    else:
        if r.random() < 0.5: whole(216, 1), put(220, r.choice((u(-10, 10), u(-10, -4))))
        if r.random() < 0.5: whole(224, 1), put(228, u(-8, 8))
        if r.random() < 0.3: put(232, u(-3, 3))
    if r.random() < 0.2: put(240, 0.0, 0.0, 1.0, *(r.gauss(0, 0.1) for _ in range(3)), u(0, 1))


def made_up_kicks(c: PortCheck, ball: int, r: random.Random) -> None:
    """Kicks for every method."""
    m = c.m
    data = m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH
    context, record, path, pitch, info, velocity, spin = (m.alloc(n) for n in (56, KICK_RECORD, BALL_PATH, 72, 5600, 12, 12))
    m.write(path, m.read(data, BALL_PATH))
    m.write(pitch, struct.pack('<2f', 52.5, 34.0))
    for method in c.methods or (0, 1, 2, 3, 6, 7, 8, 9):
        made_up_record(c, r, record, made_up_place(c, r, path), method)
        m.write(info + 4460, struct.pack('<i', r.choice((0, 1))))
        kicker = r.randrange(22)
        m.write(m.pointer(m.pointer(REGISTRY) + ACTION_B + 40 * kicker) + LIVE + 64, struct.pack('<I', r.choice((0, 0x2000, 0x20000, 0x22000))))
        m.write(context, struct.pack('<QQQQQQi', 0, record, path, pitch, info, 0, kicker))
        c.call('solve_kick', context, velocity, spin)


def made_up_place(c: PortCheck, r: random.Random, path: int) -> tuple[float, float, float]:
    """The path of a ball that comes in. Returns the place ahead, where kicks start."""
    u = r.uniform
    place = (u(-50, 50), r.choice((0.10868593, 0.10868593, u(0.11, 2.5))), u(-32, 32))
    before = [v + (r.gauss(0, 0.1) if v != 0.10868593 else 0.0) for v in place]
    c.m.write(path + 176, struct.pack('<3f', *place))
    c.m.write(path + 136, struct.pack('<3f', *before))
    c.m.write(path + 10141, struct.pack('<b', r.randrange(6)))
    c.m.write(path + 10568, struct.pack('<3f', *(60 * (v - w) + r.gauss(0, 0.1) for v, w in zip(place, before))))
    return place


def made_up_touches(c: PortCheck, control: int, r: random.Random) -> None:
    """Frames in which one or several players kick the ball, or it is put somewhere; then the new path."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    registry, ball, log = m.pointer(REGISTRY), m.pointer(control + 32), m.pointer(control + 272) + 1574552
    info, path, frame = m.pointer(registry + 624), m.pointer(registry + 64), r.randrange(10, 60000)
    records, actions = ([m.pointer(at + 40 * p) for p in range(22)] for at in (control + 352, registry + 6600))
    for _ in range(12):
        place = made_up_place(c, r, path)
        for record in records: m.write(record, bytes(KICK_RECORD))
        for p in r.sample(range(22), r.choice((0, 1, 1, 1, 2, 2, 3))):
            made_up_record(c, r, records[p], place, r.choice(c.methods or (4,)))
            if r.random() < 0.1: m.write(records[p], struct.pack('<i', 8))
            m.write(records[p] + 44, bytes(r.randrange(1, 60) for _ in range(12)))
            m.write(records[p] + 56, struct.pack('<BB', r.random() < 0.3, r.randrange(3)))
            m.write(records[p] + 269, struct.pack('<B3x16s', r.choice((1, 1, 3)), r.randbytes(16)))
            m.write(info + 5960 + p, struct.pack('<B', r.random() < 0.8))
            m.write(actions[p] + 1, struct.pack('<B', r.choice((18, 3))))
            m.write(actions[p] + 5, struct.pack('<B', r.choice((20, 5))))
            m.write(actions[p] + 52, struct.pack('<h', r.choice((21, 22, 23, 24))))
            m.write(actions[p] + 26, struct.pack('<Hh', *r.choice(((7, 0), (1, 0), (7, 8), (7, 9), (9, 8)))))
            near = m.pointer(registry + PLAYER_DATA + 40 * p)
            m.write(near + 1372, floats(struct.unpack('<f', m.read(path + 136, 4))[0] + u(-1, 1)))
            m.write(near + 1380, floats(struct.unpack('<f', m.read(path + 144, 4))[0] + u(-1, 1)))
            if r.random() < 0.5:                # given nearly the way the ball goes already: a repeated kick
                m.write(records[p] + 88, struct.pack('<i', 4))
                m.write(records[p] + 156, floats(*(v / struct.unpack('<f', m.read(FRAME_RATE, 4))[0] + r.gauss(0, 0.005) for v in struct.unpack('<3f', m.read(path + 10568, 12)))))
            m.write(log, m.read(records[p], 4) + struct.pack('<i', p // 11) + m.read(m.pointer(registry + LINEUP + 40 * (p // 11)) + 4 + 4 * (p % 11), 4))
            if r.random() < 0.3: m.write(log + r.choice((4, 8)), struct.pack('<i', r.choice((0, 1, 30))))
            m.write(log + 16, struct.pack('<i', frame - r.randrange(5)))
        m.write(m.pointer(registry + 10960), struct.pack('<B', r.choice((7, 0))))
        m.write(m.pointer(registry + TEAM_DATA) + 597, struct.pack('<B', r.randrange(2)))
        m.write(info + 4504, struct.pack('<i', frame))
        now = [v + r.gauss(0, 0.2) for v in place]
        m.write(ball + 100, floats(*now))
        m.write(ball + 84, floats(*(v + r.gauss(0, 0.05) for v in now)) if r.random() < 0.5 else floats(0.0, -1.0, 0.0))
        m.write(ball + 660, struct.pack('<ii', r.choice((0, 4)), r.randrange(4)))
        m.write(ball + 652, struct.pack('<i', r.choice((255, r.randrange(22)))))
        m.write(ball + 659, struct.pack('<B', r.random() < 0.3))
        c.call('take_touches', control)
        if r.random() < 0.3:
            at, turn = m.alloc(12), m.alloc(16)
            q = [r.gauss(0, 1) for _ in range(4)]
            m.write(at, floats(u(-60, 60), u(0, 0.3), u(-40, 40)))
            m.write(turn, floats(*(v / math.hypot(*q) for v in q)))
            c.call('place_ball', ball, at, turn)
        if r.random() < 0.6:
            m.write(ball + 659, struct.pack('<B', r.random() < 0.8))
            m.write(m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH + 76, b'\1')
            m.write(info + 4456, struct.pack('<ii', r.randrange(12), r.randrange(4)))
            m.write(m.pointer(registry + 784) + 4, struct.pack('<i', r.randrange(4)))
            c.call('rebuild_path', ball)
        c.call('begin_ball_frame', ball)


def made_up_contacts(c: PortCheck, ball: int, r: random.Random) -> None:
    """Frames in which the ball meets goals, corner flags, boards and bodies, one or several at once."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    registry, body = m.pointer(REGISTRY), m.pointer(ball + 704)
    info, path, goal, mode = m.pointer(registry + 624), m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH, m.pointer(registry + 10920), m.pointer(registry + ENVIRONMENT) + MODE
    line, _, half_width, height, *_ = shape = struct.unpack('<17f', m.read(goal, 68))
    actions, bar, post = [m.pointer(registry + 6600 + 40 * p) for p in range(22)], shape[15], shape[16]
    nodes = [(m.alloc(24), m.alloc(CONTACT)) for _ in range(5)]
    unit = lambda v: [x / (math.hypot(*v) or 1.0) for x in v]
    around = lambda n: unit([r.gauss(0, 1) for _ in range(n)])

    def write(contacts: list[bytes]) -> None:
        for i, data in enumerate(contacts):
            m.write(nodes[i][1], data)
            m.write(nodes[i][0], struct.pack('<QQQ', nodes[i][1], 0, nodes[i + 1][0] if i + 1 < len(contacts) else 0))
        m.write(body + 32, struct.pack('<Q', nodes[0][0] if contacts else 0))

    def contact(kind: int, player: int, part: int, state: int, gap: float, place, normal, velocity) -> bytes:
        return struct.pack('<hhBBBBf12f', 0, player, kind, part, state, 0, gap, *place, *normal, *(v + r.gauss(0, 0.3) for v in place), *velocity)

    def settle(place, speed) -> None:
        m.write(path + 136, floats(*(v + r.gauss(0, 0.05) for v in place)))
        m.write(ball + 100, floats(*place, *speed, *(r.gauss(0, r.choice((0.0, 0.002, 0.05))) for _ in range(3))))
        m.write(ball + 64, struct.pack('<ii', r.choice((0, 0, 1, 3)), r.randrange(22)))
        m.write(ball + 76, bytes(4) + floats(r.choice((0.0, 0.0, 1.0, u(0, 1)))))
        m.write(ball + 648, struct.pack('<iiBBBBiiii', 255, r.choice((255, r.randrange(22))), 0, 0, 0, r.random() < 0.05, r.choice((0, 2)), r.randrange(4), 0, 0))
        m.write(info + 4528, struct.pack('<B', 5 if r.random() < 0.03 else r.choice((20, 40))))
        m.write(info + 4460, bytes(4))              # not in play: a hit on the goal then makes no sound
        m.write(mode, struct.pack('<H', 10 if r.random() < 0.05 else 0))

    if m.read(ball + 2416, 1) == b'\0' or m.read(ball + 2456, 1) == b'\0':       # the original prepares the shakes at the first hit
        settle((line + 3.0, 0.5, 0.0), (5.0, 0.0, 0.0))
        m.write(ball + 659, b'\0'), m.write(info + 4528, b'\x20')
        write([contact(kind, 255, 0, 0, 0.0, (line + 3.1, 0.5, 0.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 0.0)) for kind in (10, )]), m.call(ORIGINALS['resolve_contacts'].address, ball, max_insns=20_000_000)
        write([contact(11, 255, 0, 0, 0.0, (line + 3.1, 0.5, 0.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 0.0))]), m.call(ORIGINALS['resolve_contacts'].address, ball, max_insns=20_000_000)
        for noted in (c.open, c.wrong, c.recorded, c.calls): noted.clear()
    for _ in range(25):
        for a in actions:
            m.write(a + 220, b''.join(floats(*around(4)) for _ in range(4)))
            m.write(a + 5, struct.pack('<BBBB', r.randrange(30), 0, 0, 0x20 if r.random() < 0.05 else 0))
        end, speed = r.choice((-1.0, 1.0)), u(0, 1) ** 2 * 35
        scene, contacts = r.choice(('post', 'bar', 'rear', 'flag', 'boards', 'body', 'body', 'body', 'mixed', 'on the bar', 'other')), []
        out, reach = around(3), post / 2 + 0.10868593
        if scene in ('post', 'mixed'): out[1] = 0.0
        if scene == 'bar': out[2] = 0.0
        out = unit(out)
        way = [speed * v for v in unit([-v + r.gauss(0, 0.6) for v in out])]
        deep = u(0, 1.2) * speed / 54 + u(-0.02, 0.02)      # how far behind the first contact the ball is
        if scene in ('post', 'mixed', 'bar'):
            centre = (end * (line - post / 2), u(0.1, height), r.choice((-1.0, 1.0)) * (half_width + post / 2)) if scene != 'bar' else (end * (line - post / 2), height + bar / 2, u(-half_width, half_width))
            first = [v + reach * w for v, w in zip(centre, out)]
            place = [v + deep * w for v, w in zip(first, unit(way))]
            contacts.append(contact(10, 255, 0, 0, r.choice((0.0, u(0, 0.02))), [v + post / 2 * w for v, w in zip(centre, out)], unit([v + r.gauss(0, 0.2) for v in out]), (0.0, 0.0, 0.0)))
            if r.random() < 0.3: contacts.append(contact(10, 255, 0, 0, 0.0, [v + u(-0.2, 0.2) for v in centre], around(3), (0.0, 0.0, 0.0)))
        elif scene == 'on the bar':
            place, way = [end * (line - post / 2 + u(-0.12, 0.12)), height + bar + u(-0.02, 0.25), u(-4, 4)], [r.gauss(0, 0.08), r.gauss(0, 0.2), r.gauss(0, 0.05)]
        else:
            place = [end * u(line + 1, line + 8) if scene in ('rear', 'boards') else u(-61, 61), r.choice((0.10868593, u(0.1, 3))), u(-5, 5) if scene == 'rear' else u(-41, 41)]
            kinds = {'rear': (10,), 'flag': (11,), 'boards': (6, 9), 'other': (13, 14, 14, 16, 1, 12)}.get(scene, ())
            for kind in [r.choice(kinds) for _ in range(r.choice((1, 1, 2)))] if kinds else ():
                normal = (0.0, 1.0, 0.0) if kind == 14 and r.random() < 0.2 else unit([v + r.gauss(0, 0.3) for v in out])
                contacts.append(contact(kind, 255, 0, 0, r.choice((0.0, u(0, 0.05))), [v - 0.1 * w for v, w in zip(place, out)], normal, [r.gauss(0, 0.02) for _ in range(3)] if kind > 12 else (0.0, 0.0, 0.0)))
        if scene in ('body', 'mixed'):
            for _ in range(r.choice((1, 1, 2, 3))):
                normal = unit([v + r.gauss(0, 0.3) for v in out])
                contacts.append(contact(r.choice((2, 4, 4, 4, 4, 7, 7)), r.randrange(22), r.randrange(19), r.choice((0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6)), r.choice((0.0, u(0, 0.08))),
                                        [v - 0.1 * w for v, w in zip(place, normal)], normal, [r.gauss(0, r.choice((0.0, 0.03, 0.15))) for _ in range(3)]))
        r.shuffle(contacts)
        settle(place, way)
        if contacts and r.random() < 0.1: m.write(ball + 68, contacts[0][2:4] + bytes(2))        # the player who has just kicked it
        write(contacts[:5])
        c.call('resolve_contacts', ball)
    write([])


def made_up_set_pieces(c: PortCheck, ball: int, r: random.Random) -> None:
    """Corners, free kicks, goal kicks and direct shots with any command, taker and place."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    registry = m.pointer(REGISTRY)
    info, path, tables = m.pointer(registry + 624), m.pointer(registry + 64), m.pointer(m.pointer(TUNING))
    player_at, command, record = m.alloc(4), m.alloc(336), m.alloc(KICK_RECORD + 32)
    m.call(STATE_OF_PLAYER, m.pointer(m.pointer(PLAYERS) + ACTION) + 2744)
    state = m.reg('rax')
    for _ in range(25):
        player, side = r.randrange(22), r.choice((-1, 1))
        live, number = m.pointer(registry + ACTION_B + 40 * player) + LIVE, player_number(m, player)
        kind, stick = r.choice((3, 4, 5, 6)), lambda: r.choice((0.0, u(-1, 1), u(-1, 1), u(-0.3, 0.3), -1.0, 1.0))
        place = {3: (-side * 47.0, 0.10868593, u(-9, 9)), 4: (side * 52.3, 0.10868593, r.choice((-33.8, 33.8)))}.get(kind, (u(-52, 52), 0.10868593, u(-34, 34)))
        made_up_record(c, r, record, place, r.randrange(9))
        wish = m.read(record, KICK_RECORD)
        made_up_record(c, r, record, place, r.randrange(9))
        m.write(record + 56, struct.pack('<BB', r.random() < 0.2, r.randrange(4)))
        m.write(command, floats(u(0, 360), stick(), r.choice((u(0, 1), u(0, 0.4), 1.0, 0.15, 0.4, 0.5))) + wish + bytes(16) + floats(stick(), 0.0, stick()) + struct.pack('<BBBBBBBB', 0, r.randrange(4), 0, 0, r.choice((0, 0, 4)), 0, 0, 0))
        m.write(player_at, struct.pack('<i', player))
        kept = [(at, m.read(at, n)) for at, n in ((live, 72), (number, 4), (m.pointer(registry + TEAM_DATA + 40 * (player // 11)) + 596, 1))]
        for at in (42, 32, 33): m.write(live + at, bytes([r.randrange(35, 100)]))
        m.write(live + 14, bytes([r.choice((0, 3, 8))]))
        m.write(live + 64, struct.pack('<Q', r.choice((0, 0x8000)) | r.choice((0, 0x100)) | r.choice((0, 0x200000000))))
        m.write(number, struct.pack('<i', r.choice((1624, 7, 7, 7))))
        m.write(kept[2][0], struct.pack('<b', side))
        m.write(path + 136, floats(*place))
        m.write(info + 5460, struct.pack('<iiifi', kind, player // 11, 0, 0, 0)[:8] + floats(*(v + u(-1, 1) for v in place)))
        m.write(info + 4504, struct.pack('<i', r.choice((0, 1, r.randrange(50000)))))
        backspin, forced = r.choice((4.0, 4.0, 0.0)), r.choice((-1, -1, -1, r.randrange(40, 100)))
        m.write(m.pointer(m.pointer(tables + 8 * 18) + 8) + 12, floats(backspin))
        for table in (19, 20, 21, 22, 23): m.write(m.pointer(m.pointer(tables + 8 * table) + 8) + 56, struct.pack('<i', forced))
        for name in c.calls_of: c.call(name, state, player_at, command, record, r.random() < 0.4, r.random() < 0.5)
        for at, data in kept: m.write(at, data)


def made_up_set_piece_errors(c: PortCheck, ball: int, r: random.Random) -> None:
    """Kicks of all three groups with any command and taker. Half of the direct shots go to the goal's corners, where the second draw can happen."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    registry = m.pointer(REGISTRY)
    path, velocity, spin = m.pointer(registry + 64), m.alloc(16), m.alloc(16)
    for _ in range(25):
        player = r.randrange(22)
        action, live = m.pointer(m.pointer(PLAYERS + 8 * player) + ACTION), m.pointer(registry + ACTION_B + 40 * player) + LIVE
        kept = [(at, m.read(at, n)) for at, n in ((live, 72), (action + KICK_KIND, 1), (action + COMMAND, 336), (action + GENERATOR, 4))]
        kind = r.choice((32, 38, 50, 63, 33, 39, 33, 39, 33, 39))
        side, place = r.choice((-1, 1)), (u(-52, 52), 0.10868593, u(-34, 34))
        speed, up, way = u(8, 36), u(-0.05, 0.9), u(0, 2 * math.pi)
        v = (speed * math.cos(up) * math.sin(way), speed * math.sin(up), speed * math.cos(up) * math.cos(way))
        if kind in (33, 39) and r.random() < 0.7:
            place = (side * (52.5 - u(6, 30)), 0.10868593, u(-15, 15))
            to, time = (side * 53.0, u(0.2, 2.6), r.choice((-1, 1)) * u(2.4, 4.2)), u(0.4, 1.1)
            if r.random() < 0.3: place, time = (side * (52.5 - u(2, 6)), 0.10868593, math.copysign(u(12, 20), to[2])), u(0.3, 0.6)  # so flat that few places lie near the post
            v = ((to[0] - place[0]) / time, (to[1] - place[1]) / time + 4.9 * time, (to[2] - place[2]) / time)
        m.write(path + 136 + 40, floats(*place))
        m.write(live + PLACE_KICKING, bytes([r.randrange(30, 100)])), m.write(live + 52, bytes([r.randrange(2)]))
        m.write(action + KICK_KIND, bytes([kind])), m.write(action + GENERATOR, struct.pack('<I', r.getrandbits(31)))
        m.write(action + COMMAND + 4, floats(r.choice((u(-1, 1), u(-1, 1), 0.0, -0.1, 0.1, 0.4, 0.9, -0.9, 1.0, -1.0)), r.choice((u(0, 1), 0.35, 0.5, 0.65, 1.0))))
        m.write(velocity, floats(*(x / 54 for x in v))), m.write(spin, floats(u(-4, 3), r.choice((0.0, u(-7, 7))), 0.0))
        m.call(GET_ABILITY, action, PLACE_KICKING)
        c.ability, c.player_of = m.reg('rax') & 0xffffffff, {action: player}
        for name in c.calls_of: c.call(name, 0, action, 0, velocity, spin)
        for at, data in kept: m.write(at, data)


def made_up_flight(c: PortCheck, ball: int, r: random.Random) -> None:
    """A launch and a few frames of it, then many single frames on paths that no launch would give."""
    m, u = c.m, r.uniform
    path = m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    state = bytearray(random_state(r, r.choice(('flight', 'flight', 'bounce', 'roll', 'flat', 'rest'))))
    if r.random() < 0.4: state[4:8], state[16:20] = floats(u(0.85, 1.05)), floats(u(-1.0, 0.0))
    elif r.random() < 0.3: state[12:24] = floats(u(30, 38), u(8, 12), u(-9, 9))  # never slower than 25 km/h
    for at in (100, 368): m.write(ball + at, bytes(state))
    m.write(ball + 28, floats(0.0))
    m.write(path + 128, b'\0')
    c.call('predict_path', ball + 368, path)
    set_step(c, 1.0)
    for _ in range(3): c.call('advance_ball', ball, 0, 0)

    place = lambda: floats(u(-50, 50), r.choice((u(0, 3), -1.0)), u(-35, 35))
    for _ in range(40):
        x, y, z, rows = u(-50, 50), u(0.1, 1.5), u(-35, 35), b''
        pace, turn = r.choice((0.0, 0.007, 0.3)), r.choice((0.003, 0.03, 1.0))
        q = [r.gauss(0, 1) for _ in range(4)]
        for _ in range(250):
            n = sum(v * v for v in q) ** 0.5
            rows += floats(x, y, z, *(v / n for v in q), u(-0.1, 0.1), u(-0.1, 0.1), u(-0.1, 0.1))
            x, y, z, q = x + u(-pace, pace), max(0.10868593, y + u(-0.3, 0.3)), z + u(-pace, pace), [v + r.gauss(0, turn) for v in q]
        m.write(path, place() + place() + floats(u(0, 5)) + place() + place() + place() + struct.pack('<3iB3x', *(r.choice((0, 1, r.randrange(250))) for _ in range(3)), r.randrange(2)) +
                place() + place() + place() + struct.pack('<3iBxHH', *(r.choice((0, 1, r.randrange(250))) for _ in range(3)), r.random() < 0.3, r.randrange(60), r.randrange(60)))
        m.write(path + 136, rows)
        m.write(ball + 112, floats(u(-9, 9), u(-5, 5), u(-9, 9)))
        end = bytearray(random_state(r, r.choice(('flight', 'bounce', 'bounce', 'roll'))))
        if r.random() < 0.5: end[4:8], end[16:20] = floats(u(0.109, 0.12)), floats(r.choice((u(-6, -3), u(-25, -5))))
        m.write(ball + 368, bytes(end))
        step = r.choice((1.0, 0.5, u(0, 1), 1.1111112, 2.0, u(0, 3)))
        m.write(ball + 28, floats(r.choice((0.0, u(0, 0.999)))))
        set_step(c, step)
        c.call('advance_ball', ball, 0, r.random() < 0.2)


def main() -> None:
    if len(sys.argv) < 8 or sys.argv[1] not in ('watch', 'outside', 'made-up', 'swap', 'fault'): sys.exit(__doc__)
    mode, library, exe, image, crt, names, frames = sys.argv[1:8]
    m = MatchFrames(exe, image, crt)
    c = PortCheck(library, m, list(ORIGINALS) if names == 'all' else names.split(','), mode)
    if not c.swap:
        if len(sys.argv) > 8: c.record_limit = int(sys.argv[9]) if len(sys.argv) > 9 else 100
        if mode == 'made-up':
            touches = 'take_touches' in c.calls_of
            contacts = 'resolve_contacts' in c.calls_of
            first = c.at_first('take_touches' if touches else 'resolve_contacts' if contacts else 'advance_ball')
            count, seed, methods = (frames.split(':') + ['1', ''])[:3] if ':' in frames else (frames, '1', '')
            c.methods, r = [int(n) for n in methods.split(',') if n], random.Random(int(seed))
            make = made_up_touches if touches else made_up_set_pieces if set(c.calls_of) <= {'launch_set_piece', 'set_piece_spin'} else made_up_set_piece_errors if 'add_set_piece_error' in c.calls_of else made_up_contacts if contacts else made_up_kicks if 'solve_kick' in c.calls_of else made_up_launches if 'launch_ball' in c.calls_of else made_up_flight
            for _ in range(int(count)): make(c, first, r)
        else: watch_frames(c, int(frames))
        good = c.report()
        if c.record_limit:
            with open(sys.argv[8], 'wb') as out: out.write(b'MEPORT01' + b''.join(r for rows in c.recorded.values() for r in rows))
        sys.exit(0 if good else 1)
    import recording
    import replay_frames
    prefix, first, run = sys.argv[8], int(sys.argv[9]), sys.argv[10]
    watched = replay_frames.Watched(m, prefix, first)

    def rows():
        yield first, watched.frame(first).data
        for number in range(first + 1, first + int(frames) + 1):
            if (stop := m.frame()) != 'returned': sys.exit('frame %d: %s' % (number, stop))
            yield number, watched.frame(number).data

    recording.write(run, watched.areas, rows())
    c.report()


if __name__ == '__main__': main()
