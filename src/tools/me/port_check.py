#!/usr/bin/env python3
"""The match engine's ports against the original functions, inside the original game running offline (match_frames.py). Research tool.

watch: at every call of a ported function the port gets a copy of the memory first, the original runs, and both results are compared byte for
       byte. The calls can be recorded for tests/game/match_port_test.cpp.
outside: as watch (slow), and reports memory that the original changes outside the declared blocks.
made-up: as watch, for calls with made-up values instead of frames (`frames` is their number, number:seed, or for kicks number:seed:<methods, or for the whole step at the ball: actions>).
frames: the ball's part of whole frames: the port gets the ball as it was before the frame and what players and match give to it, and must end
       with the same ball, path and report. Also says when something else changed the ball between two frames. With <number>:steps the match is put
        into another step (restart, scene runs out, play...) for the ball's part of each frame.
swap:  the port runs instead of the original (only compared: functions with an input that is known after the call). The frames are stored as a run for match_report.py, to compare with a run without the swap.
fault: as swap, with one number of the tuning constants changed in its last places: match_report.py must then find a difference.

With ME_PORT_OTHER=<library of a port with a fault>, made-up kicks run in the original only when that port gives another result: this finds
inputs for rare branches.

usage: port_check.py watch|outside|made-up|frames <library> <exe> <image> <ucrtbase.img> <functions|all> <frames> [<calls to write> [<at most, per function>]]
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
from unicorn.x86_const import UC_X86_REG_RCX, UC_X86_REG_RIP, UC_X86_REG_RSP, UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2, UC_X86_REG_XMM3

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import MatchFrames  # noqa: E402
from pesemu import IMAGE_BASE, STACK, STACK_SIZE  # noqa: E402
from spec_ball_motion import random_state  # noqa: E402

REGISTRY, ENVIRONMENT, MODE, FRAME_RATE = 0x1436F3DC8, 704, 26, 0x14351AE54
CONTACT, SHAKES = 60, ((2408, 228), (2448, 288))    # of the ball object: references to the corner flags and the goals, and where their shakes are
CONSTANTS = os.path.join(os.environ.get('PES_PRIVATE', ''), 'me/ball/cases.bin')  # holds the shipped ball.o section
SHOT_SECTION = b''
THROW_SECTION = open(at, 'rb').read()[22288:22432] if os.path.exists(at := os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_match.raw')) else b''  # throwin.o
PASS_SECTION = LOFT_SECTION = CROSS_SECTION = THROUGH_SECTION = b''
if os.path.exists(at := os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_player.raw')):
    SHOT_SECTION, PASS_SECTION, LOFT_SECTION, CROSS_SECTION, THROUGH_SECTION, PENALTY_SECTION = (open(at, 'rb').read()[a:b] for a, b in ((80768, 81088), (77824, 78080), (77312, 77568), (76944, 77104), (81296, 81776), (78432, 78512)))  # shoot.o, grounderpass.o, flypass.o, centering.o, throughpass.o
REST_OF_FRAME = 0x140424D70   # goal line, then the end of the frame unless the match changes from one part of play to the next
BALL_PATH, BALL_STATE, BALL_OBJECT, KICK_RECORD = 10608, 268, 704, 288
PUBLISHED_PATH = 10604  # the path as everybody reads it; the 4 bytes of BALL_PATH behind it are the start of the next copy
BALL_USED = 140                                     # of a state; behind it the inertia, which is the same in all
ACTION_B, LIVE = 8 * 5 * 0xF3, 0x70                   # GetActionState_B (0x140A489F0): registry offset of player 0, 40 apart; the live data in it
PLAYER_DATA, TEAM_DATA, LINEUP = 40 * 0xBF, 40 * 0xA1, 40 * 0xA3  # GetPlayerData (0x140A48A10), GetTeamData (0x140A48A30), 0x140A489D0
PLAYERS, ACTION, STATE_OF_PLAYER = 0x1436F3FC0, 2008, 0x1406EAAF0  # the player objects; the action object in one; from there to the match's shared state
TUNING = 0x1437F4808                                # the constant files' sections, by number
SCENE, EMPTY_RECORD = 944, 0x14058F0F0                # the staged scene; sets up an empty kick record
PATH_REFERENCE, PATH_CHANGED = 1248, 0x140445670    # the ball's reference to the shared path; "changed", which asks for the copy at the end of the frame

TOUCH_NUMBER = 2744 + 6585                          # of the action object: which touch of the movement this is
RESULT, RESULT_INTEGER = -1, -2


class Block(NamedTuple):
    address: int                                    # 0: not in the game's memory, only an input of the port; RESULT: the number the function returns, a float or an integer
    data: bytes


class Original(NamedTuple):
    address: int
    blocks: Callable[['PortCheck'], list[Block]]
    finish: tuple[int, int] | None = None           # function to run after a swap, and the offset from rcx of its argument
    late: Callable[[MatchFrames, list[Block]], Block] | None = None  # an input that is known only after the call. Such a function can only be compared, not swapped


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


def held_place(m: MatchFrames, ball: int) -> int: return m.pointer(m.pointer(ball + 1384) + 16) + 4  # whether, place, rotation at +4, +8, +20


def scene_moves(m: MatchFrames) -> bytes:
    """Whether a running scene moves the ball, and whether the match stands still (0x140424D70)."""
    registry = m.pointer(REGISTRY)
    info, cut, staged, options = (m.pointer(registry + at) for at in (624, 1024, SCENE, 424))
    flag = lambda at: m.read(at, 1) != b'\0'
    return struct.pack('<2i', bool(cut and flag(cut) and flag(cut + 44) or staged and flag(staged + 156) and flag(staged + 58755)), flag(options + 141) or flag(info + 4885))


def scene_place(m: MatchFrames) -> bytes:
    """The place where a scene or a restart puts the ball instead of the players, as 0x140425A90 chooses it."""
    registry = m.pointer(REGISTRY)
    info, playback, cut, staged, options = (m.pointer(registry + at) for at in (624, 504, 1024, SCENE, 424))
    flag = lambda at: m.read(at, 1) != b'\0'
    cut_runs, stage_runs, hidden = cut and flag(cut), staged and flag(staged + 156), flag(options + 141) or flag(info + 4885)
    if not (flag(playback + 16) or flag(info + 4885) or cut_runs and flag(cut + 44) or stage_runs and flag(staged + 58755) or m.read(info + 4528, 1) == b'\3'): return bytes(16)
    if hidden: place = struct.pack('<3f', 0, 0, 100)
    elif cut_runs: place = m.read(cut + 32, 12)
    elif stage_runs:
        part = struct.unpack('<i', m.read(staged + 58564, 4))[0]
        place = m.read(staged + (58756 if flag(staged + 58755) else 56528 if flag(staged + 56540) else 4 * (3 * part + 14072)), 12)
    else: place = m.read(info + 5468, 12)
    return b'\1\0\0\0' + place


def surface(m: MatchFrames) -> int:
    """Of the pitch, from the weather (0x1408723D0)."""
    weather = m.pointer(m.pointer(REGISTRY) + ENVIRONMENT)
    column, row, special = *struct.unpack('<2I', m.read(weather + 120, 8)), m.read(weather + 133, 1) != b'\0'
    return 3 if special else 1 if row > 2 or column > 2 else struct.unpack('<i', m.read(0x14349F718 + 4 * (3 * row + column), 4))[0]


def frame_blocks(c: 'PortCheck', touches: list[Block], ball: int) -> list[Block]:
    m, registry = c.m, c.m.pointer(REGISTRY)
    return (touches + [c.block(m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH, BALL_PATH), c.block(m.pointer(registry + 10920), 72), c.block(m.pointer(registry + 624) + 4456, 8),
                       c.block(m.pointer(registry + 784) + 4, 4), Block(0, struct.pack('<i', surface(m))), Block(0, m.read(held_place(m, ball) + 4, 32)), Block(0, scene_place(m))])


def control_blocks(c: 'PortCheck') -> list[Block]:
    touches = touch_blocks(c)
    touches[4] = c.block(c.m.pointer(c.m.pointer(REGISTRY) + 64), PUBLISHED_PATH)
    return frame_blocks(c, touches, c.m.pointer(c.m.reg('rcx') + 32))


def report_blocks(c: 'PortCheck') -> list[Block]:
    m, ball = c.m, c.m.reg('rcx')
    kicker = struct.unpack('<I', m.read(ball + 648, 4))[0]
    records = b''.join(m.read(m.pointer(ball + 1224), KICK_RECORD) if p == kicker else bytes(KICK_RECORD) for p in range(22))
    return frame_blocks(c, c.ball_world() + [c.block(ball, BALL_OBJECT), c.block(m.pointer(m.pointer(REGISTRY) + 64), PUBLISHED_PATH), Block(0, records), Block(0, bytes(32 * 22)), Block(0, bytes(28))], ball)


def goal_line_blocks(c: 'PortCheck') -> list[Block]:
    m, registry = c.m, c.m.pointer(REGISTRY)
    return c.ball_world() + [c.block(m.pointer(m.reg('rcx') + 32), BALL_OBJECT), c.block(m.pointer(registry + 64), BALL_PATH), c.block(m.pointer(registry + 10920), 72)]


def net_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    return [c.block(FRAME_RATE, 4), c.block(m.pointer(m.pointer(REGISTRY) + 10920), 72), c.block(m.reg('rdx'), 36), Block(0, struct.pack('<I', m.reg('r8') & 0xffffffff)), c.block(m.reg('rcx') + 16, 1)]


def place_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rcx'), BALL_OBJECT), c.block(c.m.reg('rdx'), 12), c.block(c.m.reg('r8'), 16)]


def begin_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rcx'), BALL_OBJECT)]


def contact_blocks(c: 'PortCheck') -> list[Block]:
    m, ball = c.m, c.m.reg('rcx')
    registry, body = m.pointer(REGISTRY), m.pointer(ball + 704)
    info, actions = m.pointer(registry + 624), [m.pointer(registry + 6600 + 40 * p) for p in range(22)]
    contacts, node = b'', m.pointer(body + 32) if body else 0
    while node: contacts, node = contacts + m.read(m.pointer(node), CONTACT), m.pointer(node + 16)
    holder = next((p for p, a in enumerate(actions) if m.read(a + 8, 1)[0] & 0x20), 255)
    step = m.read(info + 4528, 1)[0]
    hidden = m.read(info + 6015, 1) != b'\0' or m.read(m.pointer(registry + 64) + 10536, 1) == b'\0'     # then the ball is not drawn
    more = struct.pack('<4i', step >= 20, holder, m.read(actions[holder] + 5, 1)[0] if holder < 22 else 0, step) + scene_moves(m) + struct.pack('<2i', m.read(ball + 659, 1)[0], hidden)
    shakes = (c.block(m.pointer(m.pointer(ball + at + 16) + 16) + offset, 64) if m.read(ball + at + 8, 1) != b'\0' else Block(0, bytes(64)) for at, offset in SHAKES)
    return c.ball_world() + [c.block(ball, BALL_OBJECT), c.block(m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH, BALL_PATH), c.block(m.pointer(registry + 10920), 68), Block(0, contacts),
                             Block(0, b''.join(m.read(a + 220, 64) for a in actions)), Block(0, more), *shakes]


def no_spin_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rcx'), BALL_USED), Block(0, struct.pack('<I', c.m.reg('rdx') & 0xffffffff))]


def set_piece_facts(m: MatchFrames, player: int, direct: int, left: int) -> bytes:
    registry = m.pointer(REGISTRY)
    team, info, tables = player // 11, m.pointer(registry + 624), m.pointer(m.pointer(TUNING))
    number = lambda at: struct.unpack('<i', m.read(at, 4))[0]
    table = lambda n: m.pointer(m.pointer(tables + 8 * n) + 8)
    side = struct.unpack('<b', m.read(m.pointer(registry + TEAM_DATA + 40 * team) + 596, 1))[0]
    return struct.pack('<iiI', side, number(info + 5460) == 3, number(info + 4504)) + m.read(info + 5468, 12) + struct.pack(
        '<5i', number(table(21) + 56), struct.unpack('<f', m.read(table(18) + 12, 4))[0] > 0, direct, left, number(player_number(m, player)) == 1624)


def set_piece_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    registry, player = m.pointer(REGISTRY), struct.unpack('<i', m.read(m.reg('rdx'), 4))[0]
    more = set_piece_facts(m, player, *(v & 0xff for v in c.arguments(2)))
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


BALL_DISTANCES, FIRST_TOUCH, STEP_OF_CLIP = 149264, 0x1406AFA00, 0x141AFDF10  # in the situation: squared distances of the players; first touch of a clip in seconds; its movement in one frame
CURSORS, ACTION_STATE, BEARINGS = 384, 6600, 147324  # in the registry: users' cursors, actions; in the situation: direction from one player to another
KICK_FLAGS, SHOT_STYLE, SITUATION, PATH_END, PASS_TUNING, KIND_FLAGS = 9312, 2840, 142924, 10136, 49, 0x1426484F0  # in the action object: flags of the movement, of the shot; in the situation: 200 bytes for each player's distances


def slot(player: int, of: int) -> int: return 8 * (of + 11 * (player >= 11)) + 4


def distance_squared(m: MatchFrames, situation: int, a: int, b: int) -> int:
    """Where the match keeps the squared distance of two players, in the list of the first."""
    row = situation + SITUATION + 200 * a
    return row + slot(b, m.read(row + 178 + b, 1)[0])


def by_goal(m: MatchFrames, situation: int, side: int) -> int: return situation + (142036 if side == 1 else 141548)  # players by their distance to one goal


class KickFacts(NamedTuple):
    """What the original asks other functions for while it works out a kick. Read before the call: the emulator cannot call within a call."""
    player: int
    clip_known: int
    left: int
    clip: int
    strength: int
    touches: int                                    # of the movement
    bend: int
    limb: bytes
    keeper: int
    may_move_aim: int
    challenger: int
    pace: bytes
    to_keeper: int


def pace_of(m: MatchFrames, action: int) -> bytes:
    if not m.call(0x1406EA110, action + 2752, 1).ok: raise RuntimeError('pace')
    return (m.mu.reg_read(UC_X86_REG_XMM0) & 0xffffffff).to_bytes(4, 'little')


def kick_facts(m: MatchFrames, player: int) -> KickFacts:
    registry, action = m.pointer(REGISTRY), m.pointer(m.pointer(PLAYERS + 8 * player) + ACTION)
    def ask(function: int, *arguments: int) -> int:
        for register in (UC_X86_REG_XMM2, UC_X86_REG_XMM3): m.mu.reg_write(register, 0)
        if not (r := m.call(function, *arguments, max_insns=20_000_000)).ok: raise RuntimeError('%#x: %s' % (function, r.stop))
        return m.reg('rax')
    word = lambda f, at, n: struct.unpack(f, m.read(at, n))[0]
    left, clip, cross = m.read(action + 2744 + 6586, 1)[0], word('<H', action + 2744 + 40, 2), m.read(action + 9305, 1)[0] == 19
    full_turn = struct.unpack('<I', struct.pack('<f', 360.0))[0]
    pressing, data = 255, m.pointer(registry + PLAYER_DATA + 40 * player)
    if m.read(action + 10262, 1)[0] < word('<i', FRAME_RATE - 4, 4): pressing = ask(0x1406EA340, action, 1, 0, 0, full_turn) & 0xffffffff
    if pressing > 21:
        pressing, other = 255, word('<I', data + 1552, 4)
        if m.read(data + 1633, 1) != b'\0' and other < 22 and other // 11 != player // 11 and word('<I', m.pointer(registry + 6600 + 40 * other) + 8, 4) & 0x18000000: pressing = other
    strength = m.read(m.pointer(registry + ACTION_B + 40 * pressing) + LIVE + 40, 1)[0] if pressing < 22 else -1
    point, velocity = m.alloc(16), m.alloc(16)
    ask(0x1406E6D10, action, point, velocity)
    part = ask(0x1406B0250, ask(0x1406B0ED0), clip, 0) & 0xff
    bend = ask(0x1406D9A90, action, action + 11252, m.read(action + 9308, 1)[0], cross, word('<i', action + 11228, 4), m.read(action + 11412, 1)[0] if cross else 0) & 0xff
    state = m.pointer(action + 2744 + 0x3008)
    scene = m.pointer(registry + 944)
    challenger = ask(0x1406EA340, action, 0, 0, 0, full_turn) & 0xffffffff
    pace = pace_of(m, action)
    to_keeper = ask(0x140A638C0, state, word('<I', action + COMMAND + 20, 4)) & 0xff
    return KickFacts(player, ask(0x140724740, action) & 0xff, left, clip, strength, part, bend, m.read(velocity, 12), ask(0x140A62690, state, player < 11) & 0xffffffff,
                     not scene or m.read(scene + 156, 1) == b'\0' or word('<i', scene + 140, 4) == 23, challenger, pace, to_keeper)


def open_kick_blocks(c: 'PortCheck', action: int) -> list[Block]:
    """The player, his command and what he knows, packed as OpenKick in match_port.cpp unpacks it."""
    m, facts = c.m, c.facts[action]
    registry, live = m.pointer(REGISTRY), m.pointer(m.pointer(REGISTRY) + ACTION_B + 40 * facts.player) + LIVE
    read = lambda at, n: m.read(action + at, n)
    side = struct.unpack('<b', m.read(m.pointer(registry + TEAM_DATA + 40 * (facts.player // 11)) + 596, 1))[0]
    path = m.pointer(registry + 64)
    ability = lambda n: m.read(live + n, 1)
    goal = struct.unpack('<f', m.read(m.pointer(m.pointer(action + 2744 + 0x3008) + 24) + (141540 if side == 1 else 141532), 4))[0]
    packed = (read(10066, 2) + read(10068, 1) + read(10069, 1) + read(10070, 1) + read(9308, 1) + struct.pack('<HiBBxx', facts.clip, read(KICK_KIND, 1)[0], facts.left, facts.clip_known) +
              read(8, 12) + read(20, 12) + read(9344, 12) + read(9340, 4) + read(32, 4) + read(3044, 4) + read(10088, 4) + read(10076, 4) + read(10080, 4) +
              ability(29) + ability(33) + ability(38) + ability(40) + ability(42) + ability(52) + ability(64) + bytes(1) +
              read(COMMAND + 44, 12) + read(COMMAND + 8, 4) + struct.pack('<ii', m.read(path + 10532, 1) != b'\0', facts.strength) +
              struct.pack('<if', side, math.sqrt(goal)) + read(COMMAND + 28, 4) + struct.pack('<BBBx', read(9305, 1)[0] == 19, facts.touches, facts.bend) + facts.limb)
    near = Block(0, m.read(path, 256) + m.read(path + PATH_END, BALL_PATH - PATH_END))  # the three places ahead and what follows the places: no kick reads more
    return c.ball_world() + [Block(0, packed), near, c.block(m.pointer(registry + 10920), 68), c.block(action + GENERATOR, 4), c.block(action + KICK_FLAGS, 4)]


def limits_blocks(c: 'PortCheck') -> list[Block]: return open_kick_blocks(c, c.m.reg('rcx')) + [c.block(c.m.reg('rdx'), 4), c.block(c.m.reg('r8'), 4)]


def spin_blocks(c: 'PortCheck') -> list[Block]: return open_kick_blocks(c, c.m.reg('rcx')) + [c.block(c.m.reg('rdx'), 12)]


def error_facts(m: MatchFrames, action: int, facts: KickFacts) -> Block:
    """What the error of a kick asks beyond the kick itself, as ErrorFacts in match_port.cpp unpacks it."""
    registry, p = m.pointer(REGISTRY), facts.player
    word = lambda f, at: struct.unpack(f, m.read(at, struct.calcsize(f)))[0]
    live = lambda q: m.pointer(registry + ACTION_B + 40 * q) + LIVE
    data, doing = (lambda q: m.pointer(registry + PLAYER_DATA + 40 * q)), (lambda q: m.pointer(registry + ACTION_STATE + 40 * q))
    situation = m.pointer(m.pointer(action + 2744 + 0x3008) + 24)
    cursors = [m.read(m.pointer(registry + CURSORS) + 116 * i, 116) for i in range(24)]
    cursor = next((x for x in cursors if struct.unpack_from('<i', x, 32)[0] == p), None)
    by_user = cursor is not None and cursor[13] == 0
    assisted = by_user and (cursor[109] == 2 if m.read(action + KICK_KIND, 1)[0] == 10 else cursor[107] == 0)
    flags, duel, rival = word('<I', action + COMMAND + 332), -1, word('<I', data(p) + 1552)
    if (word('<I', m.pointer(registry + 624) + 4504) - word('<I', data(p) + 1624)) & 0xffffffff < word('<H', action + 2788) and rival < 22 and word('<f', data(p) + 1596) > struct.unpack('<f', struct.pack('<f', 0.26))[0]:
        duel = m.read(live(rival) + 40, 1)[0]
    packed = (m.read(live(p) + 26, 3) + m.read(action + 2820, 1) + m.read(action + 10084, 4) + m.read(live(p) + 64, 8) + m.read(action + 2844, 4) + m.read(action + 10268, 4) +
              struct.pack('<BBxx', word('<I', action + KICK_FLAGS) >> 29 & 1, facts.to_keeper) + m.read(action + COMMAND, 4) + facts.pace + bytes((flags & 1, flags >> 5 & 1, by_user, assisted)) + struct.pack('<i', duel))
    q = facts.challenger
    if q < 22: packed += struct.pack('<iBBBxf', 1, m.read(live(q) + 40, 1)[0], m.read(doing(q) + 1, 1)[0] == 72, m.read(doing(q) + 44, 1)[0], math.sqrt(word('<f', distance_squared(m, situation, p, q))))
    else: packed += bytes(12)
    for i in range(3):
        q = word('<I', situation + SITUATION + 200 * p + 8 * (i + 11 * (p < 11)))
        if q > 21:
            packed += bytes(20)
            continue
        role = m.read(m.pointer(registry + TEAM_DATA + 40 * (q // 11)) + 19456 + 4 * (q % 11), 4)
        packed += (struct.pack('<i', 1) + m.read(distance_squared(m, situation, p, q), 4) + m.read(situation + BEARINGS + 88 * p + 4 * q, 4) + m.read(data(q) + 1364, 4) +
                   bytes((m.read(doing(q) + 1, 1)[0], m.read(doing(q) + 60, 1)[0], role == bytes(4), 0)))
    return Block(0, packed)


def ability_blocks(c: 'PortCheck') -> list[Block]:
    action = c.m.reg('rcx')
    return open_kick_blocks(c, action) + [error_facts(c.m, action, c.facts[action]), Block(RESULT, bytes(4))]


def error_size_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    mishit, velocity, share, touch = c.arguments(4)
    return open_kick_blocks(c, action) + [error_facts(m, action, c.facts[action]), c.block(velocity, 12), c.block(m.reg('rdx'), 12), c.block(m.reg('r8'), 12), c.block(m.reg('r9'), 12),
                                          c.block(mishit, 4), c.block(share, 4), c.block(touch, 4)]


def error_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    return open_kick_blocks(c, action) + [error_facts(m, action, c.facts[action]), c.block(m.reg('rdx'), KICK_RECORD), c.block(m.reg('r8'), 12), c.block(m.reg('r9'), 12), c.block(c.arguments(1)[0], 12)]


def foot_blocks(c: 'PortCheck') -> list[Block]:
    m, action, record = c.m, c.m.reg('rdx'), c.m.reg('r8')
    return open_kick_blocks(c, action) + [error_facts(m, action, c.facts[action]), c.block(record, KICK_RECORD), c.block(m.reg('r9'), 12), c.block(c.arguments(1)[0], 12), c.block(record + 32, 12),
                                          c.block(action + TOUCH_NUMBER, 1)]


def strike_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    number = lambda register: Block(0, (m.mu.reg_read(register) & 0xffffffff).to_bytes(4, 'little'))
    power, offset, velocity, spin = c.arguments(4)
    return [c.block(m.reg('rcx'), 12), c.block(m.reg('rdx'), 12), number(UC_X86_REG_XMM2), number(UC_X86_REG_XMM3), Block(0, struct.pack('<Q', power)[:4]), c.block(offset, 8), c.block(velocity, 12), c.block(spin, 12)]


def offset_limit_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    path, pace = c.block(m.reg('rdx'), BALL_PATH), Block(0, (m.mu.reg_read(UC_X86_REG_XMM3) & 0xffffffff).to_bytes(4, 'little'))
    return c.ball_world() + [path, c.block(m.reg('r8'), 16), pace, c.block(m.reg('rcx'), 8)]


def stumble_block(m: MatchFrames, blocks: list[Block]) -> Block:
    """The movement a player goes on with when the bad contact costs him his balance. The animation side chooses it, so it is read after the call."""
    action = blocks[7].address - KICK_FLAGS
    if m.read(action + 9308, 1)[0] != 15: return Block(0, bytes(12))
    clip = m.read(action + 2744 + 40, 2)
    part = m.call(0x1406B0ED0) and m.call(0x1406B0250, m.reg('rax'), int.from_bytes(clip, 'little'), 0) and m.reg('rax') & 0xff
    known = m.call(ANIMATION_KNOWN, action) and m.reg('rax') & 0xff
    return Block(0, struct.pack('<iHBB', 1, int.from_bytes(clip, 'little'), known, part) + pace_of(m, action))


def limit_error_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    return open_kick_blocks(c, action) + [error_facts(m, action, c.facts[action]), c.block(m.reg('rdx'), 12)]


def shot_opponents(m: MatchFrames, action: int, facts: KickFacts) -> bytes:
    registry, situation = m.pointer(REGISTRY), m.pointer(m.pointer(action + 2744 + 0x3008) + 24)
    side, opponents = struct.unpack('<b', m.read(m.pointer(registry + TEAM_DATA + 40 * (facts.player // 11)) + 596, 1))[0], b''
    for i in range(11):
        other = struct.unpack('<i', m.read(by_goal(m, situation, side) + 8 * (i + (0 if facts.player >= 11 else 11)), 4))[0]
        if not 0 <= other < 22: continue
        data = m.pointer(registry + PLAYER_DATA + 40 * other)
        opponents += m.read(data + 1372, 12) + m.read(data + 1396, 12) + m.read(distance_squared(m, situation, other, facts.player), 4) + struct.pack('<i', other == facts.keeper)
    return opponents


def blocked_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    distance = struct.pack('<I', m.mu.reg_read(UC_X86_REG_XMM2) & 0xffffffff)
    return [c.block(c.arguments(1)[0], 12), c.block(m.reg('rdx'), 12), Block(0, distance), Block(0, shot_opponents(m, action, c.facts[action])), c.block(FRAME_RATE, 4), Block(RESULT, bytes(4))]


def zone_blocks(c: 'PortCheck') -> list[Block]:
    number = lambda register: Block(0, (c.m.mu.reg_read(register) & 0xffffffff).to_bytes(4, 'little'))
    return [number(UC_X86_REG_XMM0), Block(0, struct.pack('<I', c.m.reg('rdx') & 0xffffffff)), number(UC_X86_REG_XMM2), Block(RESULT_INTEGER, bytes(4))]


def shot_constants_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    return [c.block(m.reg('rdx'), len(SHOT_SECTION)), c.block(m.reg('rcx') + 32, 84), c.block(m.reg('rcx') + 132, 84)]


def shoot_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    facts, registry = c.facts[action], m.pointer(REGISTRY)
    number, f32 = (lambda at: struct.unpack('<i', m.read(at, 4))[0]), (lambda at: struct.unpack('<f', m.read(at, 4))[0])
    live, situation = m.pointer(registry + ACTION_B + 40 * facts.player) + LIVE, m.pointer(m.pointer(action + 2744 + 0x3008) + 24)
    side = struct.unpack('<b', m.read(m.pointer(registry + TEAM_DATA + 40 * (facts.player // 11)) + 596, 1))[0]
    rows = by_goal(m, situation, side)
    keeper = math.sqrt(f32(distance_squared(m, situation, facts.player, facts.keeper))) if facts.keeper < 22 else -1.0
    more = m.read(action + SHOT_STYLE, 4) + struct.pack('<iffii', m.read(action + 2820, 1)[0], keeper, math.sqrt(f32(rows + slot(facts.player, m.read(rows + 178 + facts.player, 1)[0]))),
                                                        facts.may_move_aim, number(m.pointer(registry + 624) + 4460) == 3)
    tuning = m.pointer(m.pointer(m.pointer(m.pointer(TUNING)) + 8 * 58) + 8)
    return open_kick_blocks(c, action) + [c.block(m.reg('rdx'), KICK_RECORD), c.block(action + COMMAND, 336), c.block(tuning, 216), c.block(live, 72),
                                          Block(0, set_piece_facts(m, facts.player, 1, m.read(live + 52, 1)[0] != 0)), Block(0, more), Block(0, shot_opponents(m, action, facts))]


def pitch_block(m: MatchFrames, situation: int) -> Block:
    """The other players, as pitch_view in match_port.cpp unpacks them."""
    registry, packed = m.pointer(REGISTRY), b''
    plays = m.read(m.pointer(registry + 624) + 5960, 22)
    teams = [m.pointer(registry + TEAM_DATA + 40 * t) for t in (0, 1)]
    for q in range(22):
        data, doing = m.read(m.pointer(registry + PLAYER_DATA + 40 * q) + 1364, 96), m.read(m.pointer(registry + ACTION_STATE + 40 * q), 12)
        kind, flags = struct.unpack_from('<b', doing, 1)[0], struct.unpack_from('<I', doing, 8)[0]
        cannot = flags & 0x2000 or kind < 94 and struct.unpack('<I', m.read(KIND_FLAGS + 4 * kind, 4))[0] & 0x2000
        packed += (data[8:20] + data[32:44] + m.read(m.pointer(registry + ACTION_B + 40 * q) + 4796, 12) + data[:4] + data[92:96] +
                   bytes((plays[q] != 0, m.read(teams[q // 11] + 34768 + 8 * (q % 11), 4) == b'\1\0\0\0', cannot != 0, m.read(m.pointer(registry + ACTION_B + 40 * q) + LIVE + 49, 1)[0])))
    packed += b''.join(m.read(situation + SITUATION + 200 * q, 176) for q in range(22)) + m.read(situation + BEARINGS, 1936)
    for t in (0, 1): packed += struct.pack('<i', struct.unpack('<b', m.read(teams[t] + 596, 1))[0]) + m.read(teams[t] + 592, 4) + m.read(situation + 56 + 20 * t, 12)
    return Block(0, packed)


def lane_blocks(c: 'PortCheck', state: int, first: int, second: int, flag: int, target: int) -> list[Block]:
    m = c.m
    return [pitch_block(m, m.pointer(state + 24)), c.block(FRAME_RATE, 4), Block(0, m.read(m.pointer(m.pointer(REGISTRY) + 64) + 136, 12)), Block(0, struct.pack('<iii', first, second, flag)), Block(0, m.read(target, 12))]


def number_block(m: MatchFrames, register: int) -> Block: return Block(0, (m.mu.reg_read(register) & 0xffffffff).to_bytes(4, 'little'))


CROSS_TUNING, LOFT_TUNING, LEAST_POWER = 40, 44, 10092


def tuning_block(c: 'PortCheck', number: int, size: int, start: int = 0) -> Block: return Block(0, c.m.read(c.m.pointer(c.m.pointer(c.m.pointer(c.m.pointer(TUNING)) + 8 * number) + 8) + start, size))


def risk_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    start, more = c.arguments(2)
    return lane_blocks(c, m.pointer(action + 2744 + 0x3008), c.facts[action].player, m.reg('rdx') & 0xffffffff, 0, m.reg('r8')) + [
        number_block(m, UC_X86_REG_XMM3), Block(0, m.read(start, 12)), Block(0, struct.pack('<Q', more)[:4]), Block(RESULT, bytes(4))]


def lob_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    p = m.reg('rdx') & 0xffffffff
    low_pass = m.read(m.pointer(m.pointer(REGISTRY) + ACTION_B + 40 * p) + LIVE + 27, 1)[0]
    return lane_blocks(c, m.reg('rcx'), p, low_pass, m.reg('r9') & 0xff, m.reg('r8')) + [Block(RESULT_INTEGER, bytes(1)), tuning_block(c, PASS_TUNING, 192)]


def side_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    return lane_blocks(c, m.reg('rcx'), m.reg('rdx') & 0xffffffff, m.reg('r8') & 0xffffffff, 0, m.reg('r9')) + [Block(RESULT_INTEGER, bytes(1))]


def wing_blocks(c: 'PortCheck') -> list[Block]: return side_blocks(c) + [c.block(c.m.pointer(c.m.pointer(REGISTRY) + 10920), 32)]


def rise_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    far, least, most = c.arguments(3)
    arguments = Block(0, struct.pack('<i', m.reg('rdx') & 0xff) + number_block(m, UC_X86_REG_XMM2).data)
    return open_kick_blocks(c, action) + [error_facts(m, action, c.facts[action]), arguments, tuning_block(c, PASS_TUNING, 192), c.block(m.reg('r9'), 4), c.block(far, 4), c.block(least, 4), c.block(most, 4)]


def receive_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    level, aimed, gauge, target, start = c.arguments(5)
    arguments = struct.pack('<iiiiiII', c.facts[action].player, struct.unpack('<i', struct.pack('<I', m.reg('rdx') & 0xffffffff))[0], m.reg('r8') & 0xff, m.reg('r9') & 0xff, level & 0xff, aimed & 0xffffffff, gauge & 0xffffffff)
    return open_kick_blocks(c, action) + [error_facts(m, action, c.facts[action]), pitch_block(m, m.pointer(m.pointer(action + 2744 + 0x3008) + 24)), tuning_block(c, PASS_TUNING, 192),
                                          Block(0, arguments), Block(0, m.read(target, 12)), Block(0, m.read(start, 12)), Block(RESULT, bytes(4))]


def cursor_of(m: MatchFrames, p: int) -> bytes:
    """The user's cursor on the player, or nothing."""
    cursors = [m.read(m.pointer(m.pointer(REGISTRY) + CURSORS) + 116 * i, 116) for i in range(24)]
    return next((x for x in cursors if struct.unpack_from('<i', x, 32)[0] == p), b'')


def receiver_motion(m: MatchFrames, action: int, p: int) -> bytes:
    """The movement of the player who gets the ball, as run_ground_pass in match_port.cpp unpacks it. Read before the call."""
    registry, situation = m.pointer(REGISTRY), situation_of(m, p)
    q = struct.unpack('<I', m.read(situation + SITUATION + 200 * p + 88 * (p > 10), 4) if struct.unpack('<I', m.read(action + KICK_FLAGS, 4))[0] & 0x2000000 else m.read(action + COMMAND + 20, 4))[0]
    if q > 21: return struct.pack('<i', -1) + bytes(32)
    doing, data = m.read(m.pointer(registry + ACTION_STATE + 40 * q), 320), m.pointer(registry + PLAYER_DATA + 40 * q)
    kind, clip = struct.unpack_from('<b', doing, 1)[0], struct.unpack_from('<H', doing, 24)[0]
    group = struct.unpack('<I', m.read(KIND_FLAGS + 4 * kind, 4))[0] if kind < 94 else 0
    top = struct.unpack('<f', m.read(data + 16 * m.read(data + 264, 1)[0] + 1020, 4))[0]
    m.call(0x1406B0ED0), m.call(FIRST_TOUCH, m.reg('rax'), clip, 0)
    touch, step = m.mu.reg_read(UC_X86_REG_XMM0) & 0xffffffff, m.alloc(16)
    m.write(step, bytes(16))
    m.mu.reg_write(UC_X86_REG_XMM3, struct.unpack('<I', struct.pack('<f', 1 / struct.unpack('<f', m.read(FRAME_RATE, 4))[0]))[0])
    if not (r := m.call(STEP_OF_CLIP, m.pointer(m.pointer(action + 2568) + 240), step, 0, 0, clip, touch)).ok: raise RuntimeError('step of clip %d: %s' % (clip, r.stop))
    return (struct.pack('<i', q) + doing[84:88] + doing[292:296] + bytes((group & 1, group & 0x610003B != 0, m.read(data + 1012, 1) != b'\0' and top > 22.0, 0)) + struct.pack('<HxxI', struct.unpack_from('<H', doing, 26)[0], touch) +
            m.read(step, 12))


def ground_pass_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    facts, registry = c.facts[action], m.pointer(REGISTRY)
    situation, info, cursor = situation_of(m, facts.player), m.pointer(registry + 624), cursor_of(m, facts.player)
    q = struct.unpack_from('<I', c.motion)[0]
    away = m.read(situation + BALL_DISTANCES + 8 * (m.read(situation + BALL_DISTANCES + 174 + q, 1)[0] + 11 * (q > 10)), 4) if q < 22 else bytes(4)
    phase, restart = (struct.unpack('<i', m.read(info + at, 4))[0] for at in (4460, 5460))
    arguments = struct.pack('<iiiiii', facts.player, struct.unpack('<I', m.read(action + KICK_FLAGS, 4))[0] >> 25 & 1, cursor != b'' and cursor[13] == 0, cursor[107] if cursor else 3, phase == 3,
                            phase == 3 and restart == 1 and m.read(action + KICK_KIND, 1)[0] == 25) + away
    return open_kick_blocks(c, action) + [error_facts(m, action, facts), pitch_block(m, situation), tuning_block(c, PASS_TUNING, 192), Block(0, m.read(action + COMMAND, 336)), Block(0, arguments), Block(0, c.motion),
                                          c.block(m.reg('rdx'), KICK_RECORD)]


def lofted_pass_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    facts, registry = c.facts[action], m.pointer(REGISTRY)
    cursor, live = cursor_of(m, facts.player), m.pointer(registry + ACTION_B + 40 * facts.player) + LIVE
    arguments = struct.pack('<iiiii', facts.player, cursor != b'' and cursor[13] == 0, cursor[107] if cursor else 3, c.to_goalkeeper, m.read(m.pointer(registry + 624) + 4460, 4) == b'\3\0\0\0') + m.read(action + LEAST_POWER, 4)
    return open_kick_blocks(c, action) + [error_facts(m, action, facts), pitch_block(m, situation_of(m, facts.player)), tuning_block(c, LOFT_TUNING, 120, 44), Block(0, m.read(action + COMMAND, 336)), c.block(live, 72),
                                          Block(0, set_piece_facts(m, facts.player, 0, m.read(live + 52, 1)[0] != 0)), Block(0, arguments), c.block(m.reg('rdx'), KICK_RECORD)]


def cross_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    return open_kick_blocks(c, action) + [error_facts(m, action, c.facts[action]), Block(0, m.read(action + COMMAND, 336)), Block(0, CROSS_SECTION), Block(0, m.read(m.pointer(m.pointer(REGISTRY) + PLAYER_DATA + 40 * c.facts[action].player) + 1372, 12)), c.block(m.reg('rdx'), KICK_RECORD)]


def through_pass_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    facts = c.facts[action]
    cursor = cursor_of(m, facts.player)
    return open_kick_blocks(c, action) + [error_facts(m, action, facts), pitch_block(m, situation_of(m, facts.player)), Block(0, THROUGH_SECTION), tuning_block(c, PASS_TUNING, 192), tuning_block(c, LOFT_TUNING, 120, 44), Block(0, m.read(action + COMMAND, 336)),
                                          Block(0, struct.pack('<ii', facts.player, cursor != b'' and cursor[13] == 0)), c.block(m.reg('rdx'), KICK_RECORD)]


def clearance_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    receiver = struct.unpack('<I', m.read(action + COMMAND + 20, 4))[0]
    return open_kick_blocks(c, action) + [error_facts(m, action, c.facts[action]), Block(0, m.read(action + COMMAND, 336)), Block(0, m.read(m.pointer(m.pointer(REGISTRY) + ACTION_B + 40 * (receiver if receiver < 22 else 0)) + LIVE + 49, 1)), c.block(m.reg('rdx'), KICK_RECORD)]


def push_blocks(c: 'PortCheck') -> list[Block]: return [Block(0, c.m.read(c.m.reg('rcx') + 8, 12)), Block(0, c.m.read(c.m.reg('rcx') + COMMAND, 336)), c.block(FRAME_RATE, 4), c.block(c.m.reg('rdx'), KICK_RECORD)]


def chip_blocks(c: 'PortCheck') -> list[Block]:
    """Those of a shot, the constants as in the game's file. made_up_chip changes the game's copy, so the part that chip shots read comes from there."""
    blocks, section = shoot_blocks(c), bytearray(SHOT_SECTION)
    peak, loop = (struct.unpack_from('<I', section, at)[0] for at in (0, 20))
    section[peak:peak + 24], section[loop:loop + 16] = blocks[10].data[8:32], blocks[10].data[116:132]
    return blocks[:10] + [Block(0, bytes(section))] + blocks[11:]


def ball_place(m: MatchFrames) -> Block: return Block(0, m.read(m.pointer(m.pointer(REGISTRY) + 64) + 136, 12))


def penalty_blocks(c: 'PortCheck') -> list[Block]:
    m = c.m
    registry = m.pointer(REGISTRY)
    return [c.block(m.reg('r8'), KICK_RECORD), c.block(m.reg('rdx'), 336), c.block(m.pointer(registry + ACTION_B + 40 * c.facts[m.reg('rcx')].player) + LIVE + 42, 1), ball_place(m), c.block(m.pointer(registry + 10920), 68),
            Block(0, PENALTY_SECTION), c.block(FRAME_RATE, 4)]


def throw_in_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    player = c.facts[action].player
    skills = struct.unpack('<Q', m.read(m.pointer(m.pointer(REGISTRY) + ACTION_B + 40 * player) + LIVE + 64, 8))[0]
    return [pitch_block(m, situation_of(m, player)), Block(0, m.read(action + COMMAND, 336)), Block(0, THROW_SECTION), Block(0, struct.pack('<ii', player, skills >> 19 & 1)), c.block(FRAME_RATE, 4), c.block(m.reg('rdx'), KICK_RECORD)]


def kick_off_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rdx'), 336), c.block(c.m.reg('r8'), KICK_RECORD)]


def keep_still_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rdx'), 336), ball_place(c.m), c.block(c.m.reg('r8'), KICK_RECORD)]


def free_kick_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    registry, player = m.pointer(REGISTRY), c.facts[action].player
    live = m.pointer(registry + ACTION_B + 40 * player) + LIVE
    return c.ball_world() + [c.block(m.reg('rdx'), KICK_RECORD), Block(0, m.read(action + COMMAND, 336)), c.block(m.pointer(registry + 64), BALL_PATH), c.block(m.pointer(registry + 10920), 68), c.block(live, 72),
                             Block(0, set_piece_facts(m, player, 1, m.read(live + 52, 1)[0] != 0))]


def goal_kick_table(m: MatchFrames) -> int: return m.pointer(m.pointer(m.pointer(m.pointer(TUNING)) + 8 * 18) + 8)


def goal_kick_blocks(c: 'PortCheck') -> list[Block]:
    m, own_power = c.m, struct.unpack('<i', c.m.read(goal_kick_table(c.m) + 16, 4))[0] != 0
    blocks, player = free_kick_blocks(c), c.facts[m.reg('rcx')].player
    left = m.read(m.pointer(m.pointer(REGISTRY) + ACTION_B + 40 * player) + LIVE + 52, 1)[0] != 0
    return blocks[:3] + [c.block(m.reg('r8'), KICK_RECORD), c.block(m.reg('rdx'), 336)] + blocks[5:8] + [Block(0, set_piece_facts(m, player, own_power, left))]


def number_of(m: MatchFrames, function: int, *arguments: int) -> int:
    if not (r := m.call(function, *arguments)).ok: raise RuntimeError('%#x: %s' % (function, r.stop))
    return m.reg('rax')


def in_scene(m: MatchFrames, player: int) -> bool:
    """A staged scene has a part for the player."""
    scene = m.pointer(m.pointer(REGISTRY) + SCENE)
    if not scene or m.read(scene + 156, 1) == b'\0': return False
    return any(m.read(scene + 160 + 1404 * i, 8) == struct.pack('<i', player) + m.read(scene + 160 + 4 * (14641 + i), 4) for i in range(40))


def staged(m: MatchFrames, player: int) -> bool:
    """His kick goes as planned."""
    return in_scene(m, player) and m.read(m.pointer(m.pointer(REGISTRY) + SCENE) + 160 + 58016, 1) != b'\0'


def next_touch(m: MatchFrames, action: int, facts: KickFacts) -> bytes:
    """The second touch of the movement, as Scene in match_port.cpp unpacks it: only at the first of several touches of a kick in open play. Read before the call."""
    if m.read(action + 2760, 1)[0] not in (8, 9, 10) or m.read(action + TOUCH_NUMBER, 1) != b'\0' or facts.touches < 2: return bytes(28)
    first, second, motions = m.alloc(16), m.alloc(16), number_of(m, 0x1406B0ED0)
    here, there = (struct.unpack('<3f', m.read(number_of(m, function, action, at, facts.clip, facts.left, touch, 0), 12)) for function, at, touch in ((0x1406E8690, first, 0), (0x1406E8CC0, second, 1)))
    number_of(m, 0x1406B00D0, motions, facts.clip, facts.left, 1, 0)
    turn = m.mu.reg_read(UC_X86_REG_XMM0) & 0xffffffff
    m.mu.reg_write(UC_X86_REG_XMM2, 0x3f800000)
    frame = number_of(m, 0x1406B03D0, motions, facts.clip, 0, 1, 0) & 0xffffffff
    m.mu.reg_write(UC_X86_REG_XMM2, 0)
    now = number_of(m, m.pointer(m.pointer(action + 2744) + 56), action + 2744) & 0xffffffff
    return struct.pack('<i3fIi', 1, *(b - a for a, b in zip(here, there)), turn, struct.unpack('<i', struct.pack('<I', (frame - now) & 0xffffffff))[0]) + m.read(action + 14168, 4)


def hands_facts(m: MatchFrames, player: int, kind: int) -> bytes:
    """FromHands of kick_choice.h."""
    registry = m.pointer(REGISTRY)
    state = m.read(m.pointer(registry + ACTION_STATE + 40 * player), 68)
    return struct.pack('<bxxxii', struct.unpack_from('<b', state, 66 if kind == 66 else 67)[0], state[5], m.read(m.pointer(registry + 624) + 4460, 4) == struct.pack('<i', 1))


def scene_blocks(c: 'PortCheck') -> list[Block]:
    """Everything that the choice of a kick reads, whatever the kick (Scene in match_port.cpp)."""
    m, action = c.m, c.m.reg('rcx')
    facts, registry = c.facts[action], m.pointer(REGISTRY)
    player, info, cursor = facts.player, m.pointer(registry + 624), cursor_of(m, facts.player)
    live, situation, kind = m.pointer(registry + ACTION_B + 40 * player) + LIVE, situation_of(m, player), m.read(action + KICK_KIND, 1)[0]
    tuning = b''.join(struct.pack('<I', len(s)) + s for s in (PASS_SECTION, LOFT_SECTION, CROSS_SECTION, THROUGH_SECTION, SHOT_SECTION, PENALTY_SECTION, THROW_SECTION))
    q = struct.unpack_from('<I', c.motion)[0]
    away = m.read(situation + BALL_DISTANCES + 8 * (m.read(situation + BALL_DISTANCES + 174 + q, 1)[0] + 11 * (q > 10)), 4) if q < 22 else bytes(4)
    takers = [cursor_of(m, p) for p in struct.unpack('<2i', m.read(info + 5948, 8)) if 0 <= p < 22]
    shot = shoot_blocks(c)
    scene = (struct.pack('<iiii', player, struct.unpack('<b', m.read(action + 9305, 1))[0], cursor[107] if cursor else 3, struct.unpack('<I', m.read(action + KICK_FLAGS, 4))[0] >> 25 & 1) + away +
             m.read(action + LEAST_POWER, 4) + struct.pack('<i', any(t and t[13] == 0 for t in takers)) + m.read(info + 4460, 4) + struct.pack('<ii', staged(m, player), struct.unpack('<h', m.read(action + 2814, 2))[0]) +
             m.read(live + 53, 1) + bytes(3) + m.read(action + 11584, 4) + m.read(action + 11576, 4) + struct.pack('<i', m.read(goal_kick_table(m) + 16, 4) != bytes(4)) + c.next_touch + hands_facts(m, player, kind))
    return open_kick_blocks(c, action) + [error_facts(m, action, facts), pitch_block(m, situation), Block(0, tuning), Block(0, m.read(action + COMMAND, 336)), c.block(live, 72),
                                          Block(0, set_piece_facts(m, player, kind in (33, 39, 10, 43), m.read(live + 52, 1)[0] != 0)), shot[13], shot[14], Block(0, scene), Block(0, c.motion), c.block(m.reg('rdx'), KICK_RECORD)]


def choice_blocks(c: 'PortCheck') -> list[Block]: return scene_blocks(c) + [c.block(c.m.reg('rcx') + 14140, 1)]


def play_blocks(c: 'PortCheck') -> list[Block]: return scene_blocks(c) + [c.block(c.m.reg('rcx') + TOUCH_NUMBER, 1)]


def restart_aim_blocks(c: 'PortCheck') -> list[Block]:
    m, action = c.m, c.m.reg('rcx')
    registry, player, kind = m.pointer(REGISTRY), m.read(action + 9304, 1)[0], m.read(action + KICK_KIND, 1)[0]
    live, team, cursor = m.pointer(registry + ACTION_B + 40 * player) + LIVE, m.pointer(registry + TEAM_DATA + 40 * (player // 11)), cursor_of(m, player)
    level = 0 if m.read(team + 41628, 1) != b'\0' else struct.unpack('<I', m.read(team + 41620, 4))[0] // 100
    keeps = kind == 54 and in_scene(m, player) and not (cursor and cursor[13] == 0)
    facts = struct.pack('<i4B', kind, m.read(live + 32, 1)[0], m.read(live + 26, 1)[0], m.read(live + 52, 1) != b'\0', keeps) + m.read(live + 64, 8) + struct.pack('<i', level)
    return [c.block(action + COMMAND, 336), ball_place(m), c.block(m.pointer(registry + 10920), 68), Block(0, facts), c.block(action + GENERATOR, 4)]


def loft_constants_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rdx'), len(LOFT_SECTION)), c.block(c.m.reg('rcx') + 44, 120)]


def pass_constants_blocks(c: 'PortCheck') -> list[Block]: return [c.block(c.m.reg('rdx'), len(PASS_SECTION)), c.block(c.m.reg('rcx') + 8, 32), c.block(c.m.reg('rcx') + 56, 1), c.block(c.m.reg('rcx') + 60, 112)]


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
    'goal_net': Original(0x140456290, net_blocks),
    'follow_goal_line': Original(0x140425E20, goal_line_blocks),
    'control_ball': Original(0x140425A90, control_blocks),
    'report_ball': Original(0x140872C10, report_blocks),
    'launch_set_piece': Original(0x140816DB0, set_piece_blocks),
    'set_piece_spin': Original(0x14081CBE0, set_piece_blocks),
    'add_set_piece_error': Original(0x140731D80, set_piece_error_blocks),
    'rise_limits': Original(0x14071E050, limits_blocks),
    'kick_speed': Original(0x14071ECF0, limits_blocks),
    'kick_spin': Original(0x140721630, spin_blocks),
    'shoot': Original(0x1408183C0, shoot_blocks),
    'chip_shot': Original(0x140817AF0, chip_blocks),
    'penalty': Original(0x140815BE0, penalty_blocks),
    'throw_in': Original(0x14081C640, throw_in_blocks),
    'kick_off': Original(0x1408145B0, kick_off_blocks),
    'keep_still': Original(0x140816C80, keep_still_blocks),
    'free_kick_at_height': Original(0x140810510, free_kick_blocks),
    'goal_kick': Original(0x140810840, goal_kick_blocks),
    'set_up_restart': Original(0x1406E3210, restart_aim_blocks),
    'choose_kick': Original(0x1406E47A0, choice_blocks),
    'play_kick': Original(0x1406E2EA0, play_blocks, late=stumble_block),
    'kick_ability': Original(0x14071D770, ability_blocks),
    'kick_pressure': Original(0x140723320, ability_blocks),
    'kick_error_size': Original(0x14083CC30, error_size_blocks),
    'add_kick_error': Original(0x1408397A0, error_blocks, late=stumble_block),
    'kick_with_foot': Original(0x140717C50, foot_blocks, late=stumble_block),
    'strike': Original(0x140720AE0, strike_blocks),
    'offset_limit': Original(0x140840130, offset_limit_blocks),
    'limit_spoiled_kick': Original(0x14083C590, limit_error_blocks),
    'kick_zone': Original(0x140723DE0, zone_blocks),
    'blocked_share': Original(0x1406DC250, blocked_blocks),
    'decode_shot_constants': Original(0x141E61150, shot_constants_blocks),
    'decode_pass_constants': Original(0x141E7E270, pass_constants_blocks),
    'interception_risk': Original(0x1406DB3E0, risk_blocks),
    'lobs_over_opponent': Original(0x1406DDF00, lob_blocks),
    'changes_sides': Original(0x1406DD4A0, side_blocks),
    'crosses_from_wing': Original(0x1406DDA60, wing_blocks),
    'pass_rise': Original(0x14071CDE0, rise_blocks),
    'receive_speed': Original(0x1406DBB30, receive_blocks),
    'ground_pass': Original(0x140819200, ground_pass_blocks),
    'decode_lofted_pass_constants': Original(0x141E6A0A0, loft_constants_blocks),
    'lofted_pass': Original(0x140814640, lofted_pass_blocks),
    'cross': Original(0x14080FA80, cross_blocks),
    'through_pass': Original(0x14081B950, through_pass_blocks),
    'clearance': Original(0x140810010, clearance_blocks),
    'push': Original(0x14081B7B0, push_blocks),
}


def differing(got: bytes, want: bytes) -> list[int]:
    """Bytes that differ. Two results that are not a number count as equal: their sign depends on the processor."""
    if got == want: return []
    nan = lambda data, at: struct.unpack_from('<I', data, at)[0] & 0x7fffffff > 0x7f800000
    return [k for k in range(len(want)) if got[k] != want[k] and not ((at := k & ~3) + 4 <= len(want) and nan(got, at) and nan(want, at))]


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
        self.recorded: dict[str, list[list[tuple[bytes, bytes]]]] = collections.defaultdict(list)
        self.record_limit = 0
        self.methods: list[int] = []
        self.facts: dict[int, KickFacts] = {}        # by action object
        self.motion = b''                            # of the receiver of a pass
        self.next_touch = bytes(28)
        self.busy, self.in_frames = False, mode != 'made-up'
        self.to_goalkeeper = 0
        for name in functions:
            o = ORIGINALS[name]
            m.mu.hook_add(UC_HOOK_CODE, self._enter, name, begin=o.address, end=o.address)
            if not self.swap or o.late:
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

    def aside(self, work: Callable[[], object]) -> object:
        """Other functions of the game in the middle of a running one, which then goes on as if nothing had happened."""
        m = self.m
        kept, stack, state = m.mu.context_save(), bytes(m.mu.mem_read(STACK, STACK_SIZE)), (m.fp, m._stop, m._count, m._verified)
        self.busy = True
        try: return work()
        finally:
            self.busy = False
            m.mu.mem_write(STACK, stack)
            m.mu.context_restore(kept)
            m.fp, m._stop, m._count, m._verified = state

    def look_at_kick(self, action: int) -> None:
        m, player = self.m, self.m.read(action + 9304, 1)[0]
        self.facts[action], self.motion = kick_facts(m, player), receiver_motion(m, action, player)
        self.next_touch = next_touch(m, action, self.facts[action])
        self.to_goalkeeper = self.facts[action].to_keeper

    def _enter(self, uc, address, size, name) -> None:
        if self.busy: return
        if self.in_frames and name in STEP: self.aside(lambda: self.look_at_kick(uc.reg_read(UC_X86_REG_RCX)))
        blocks = ORIGINALS[name].blocks(self)
        results = [] if ORIGINALS[name].late else self.run_port(name, blocks)
        sp = uc.reg_read(UC_X86_REG_RSP)
        if not self.swap or ORIGINALS[name].late:
            self.open.append((name, sp, blocks, results))
            return
        self.calls[name] += 1
        for b, data in zip(blocks, results):
            if b.address == RESULT: uc.reg_write(UC_X86_REG_XMM0, int.from_bytes(data, 'little'))
            elif b.address > 0 and data != b.data: self.m.write(b.address, data)
        if finish := ORIGINALS[name].finish:        # it returns to the caller
            uc.reg_write(UC_X86_REG_RCX, uc.reg_read(UC_X86_REG_RCX) + finish[1])
            uc.reg_write(UC_X86_REG_RIP, finish[0])
        else:
            self.m.reg('rax', uc.reg_read(UC_X86_REG_RCX))
            uc.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0])
            uc.reg_write(UC_X86_REG_RSP, sp + 8)

    def _leave(self, uc, address, size, name) -> None:
        if self.open and self.open[-1][0] == name and self.open[-1][1] + 8 == uc.reg_read(UC_X86_REG_RSP):
            name, sp, blocks, results = self.open.pop()
            if late := ORIGINALS[name].late:
                if not self.in_frames: return       # within another call that is compared
                blocks.append(self.aside(lambda: late(self.m, blocks)))
                results = self.run_port(name, blocks)
            self.compare(name, sp, blocks, results)

    def compare(self, name: str, sp: int, blocks: list[Block], results: list[bytes]) -> None:
        self.calls[name] += 1
        returned = {RESULT: (self.m.mu.reg_read(UC_X86_REG_XMM0) & 0xffffffff).to_bytes(4, 'little'), RESULT_INTEGER: struct.pack('<Q', self.m.reg('rax'))[:4]}
        after = [returned[b.address][:len(b.data)] if b.address < 0 else self.m.read(b.address, len(b.data)) if b.address else b.data for b in blocks]
        for i, (got, want) in enumerate(zip(results, after)):
            if at := differing(got, want):
                self.wrong[name].append('call %d, block %d: %d bytes differ, first at %d (port %s, original %s)' % (
                    self.calls[name], i, len(at), at[0], got[at[0] & ~3:][:4].hex(), want[at[0] & ~3:][:4].hex()))
        if len(self.recorded[name]) < self.record_limit:
            self.recorded[name].append([(b.data, a) for b, a in zip(blocks, after)])

    def call(self, name: str, *arguments: int) -> None:
        """One call of the original outside a frame, compared like the others."""
        if name not in self.calls_of or self.other and not self._others_differ(name, arguments): return
        r = self.m.call(ORIGINALS[name].address, *arguments, max_insns=20_000_000)
        if not r.ok: raise RuntimeError('%s: %s' % (name, r.stop))
        name, sp, blocks, results = self.open.pop()
        if late := ORIGINALS[name].late:
            blocks.append(late(self.m, blocks))
            results = self.run_port(name, blocks)
        self.compare(name, sp, blocks, results)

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
            if self.swap and not ORIGINALS[name].late: print('%-16s %5d calls replaced, not compared here: match_report.py compares the frames' % (name, n)); continue
            print('%-16s %5d calls, %d with a difference' % (name, n, len({w.split(',')[0] for w in self.wrong[name]})))
            for line in self.wrong[name][:4]: print('    ' + line)
        for (name, at, size), n in sorted(self.outside.items()): print('    %s writes outside its blocks: %d bytes at instruction %#x, %d times' % (name, size, at, n))
        return bool(self.calls) and not any(self.wrong.values())


def write_calls(path: str, recorded: dict[str, list[list[tuple[bytes, bytes]]]]) -> None:
    """For tests/game/match_port_test.cpp. Equal memory is stored once; later the place of the first copy stands for it."""
    out, places = bytearray(b'MEPORT02'), {}
    for name, calls in recorded.items():
        for blocks in calls:
            out += struct.pack('<I', len(name)) + name.encode() + struct.pack('<I', len(blocks))
            for before, after in blocks:
                out += struct.pack('<I', len(before))
                for data in (before, after):
                    data = bytes(data)
                    if len(data) > 8 and data in places: out += struct.pack('<I', places[data])
                    else:
                        out += bytes(4)
                        places[data] = len(out)
                        out += data
    with open(path, 'wb') as f: f.write(out)


def return_sites(m: MatchFrames, function: int) -> list[int]:
    """Behind every direct call of the function in the program's code, also the calls that reach it through a stub of one jump."""
    s = next(s for s in m.secs if s[2] <= function - IMAGE_BASE < s[2] + s[3])
    code_at, code = IMAGE_BASE + s[2], m.X[s[4]:s[4] + s[3]]
    def behind(opcode: bytes, targets: set[int]) -> list[int]:
        out, at = [], code.find(opcode)
        while at >= 0:
            if at + 5 <= len(code) and code_at + at + 5 + struct.unpack_from('<i', code, at + 1)[0] in targets: out.append(code_at + at + 5)
            at = code.find(opcode, at + 1)
        return out
    stubs = {at - 5 for at in behind(b'\xe9', {function}) if code[at - code_at] == 0xcc and code[at - code_at - 6] == 0xcc}
    return behind(b'\xe8', {function} | stubs)


class BallFrames:
    """Collects what one frame gives to the ball, from its start (begin_ball_frame) to the end of control_ball, and compares the ball and its path when
    the next frame starts: the port then carries on from exactly what the original has, frame after frame. The last frame is not compared.
    With `force` the match is in another step in each frame while the ball moves, and stands still in some."""
    STEPS = b'\1\0', b'\3\0', b'\2\0', b'\1\1', b'\x08\0', b'\x14\0', b'\x15\0', b'\x16\1', b'\x16\0'

    def __init__(self, c: PortCheck, force: bool) -> None:
        self.c, self.parts, self.done, self.sp, self.force, self.frame, self.real, self.info = c, {}, None, 0, force, 0, b'', 0
        at = lambda address, work: c.m.mu.hook_add(UC_HOOK_CODE, lambda uc, *_: work(), begin=address, end=address)
        at(ORIGINALS['begin_ball_frame'].address, self.begin)
        at(ORIGINALS['advance_ball'].address, lambda: self.parts.update(step=advance_blocks(c)[-1]))
        at(ORIGINALS['resolve_contacts'].address, lambda: self.parts.update(contacts=contact_blocks(c)[6:9]))
        at(REST_OF_FRAME, self.control)
        for site in return_sites(c.m, REST_OF_FRAME): at(site, self.end)

    def begin(self) -> None:
        ball = self.c.m.reg('rcx')
        path = self.c.m.pointer(self.c.m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH
        if self.done:
            blocks, results = self.done
            only_picture = (3, 96), (4, 10540)
            for i, at in only_picture:     # how worn the ball looks and the time it was played with (0x140873BA0): only for the picture, not in the port
                results[i] = results[i][:at] + self.c.m.read(blocks[i].address + at, 4) + results[i][at + 4:]
            self.c.compare('ball_frame', 0, blocks, results)
            if (calls := self.c.recorded['ball_frame']) and len(calls) == self.c.calls['ball_frame']:
                for i, at in only_picture:
                    before, after = calls[-1][i]
                    calls[-1][i] = before, after[:at] + before[at:at + 4] + after[at + 4:]
        self.parts, self.done = {'ball': [self.c.block(ball, BALL_OBJECT), self.c.block(path, BALL_PATH)]}, None
        if self.force:
            self.info = self.c.m.pointer(self.c.m.pointer(REGISTRY) + 624)      # set only inside a running frame
            self.real = self.c.m.read(self.info + 4528, 1) + self.c.m.read(self.info + 4885, 1)
            self._step(self.STEPS[self.frame % len(self.STEPS)])
            self.frame += 1

    def _step(self, step: bytes) -> None: self.c.m.write(self.info + 4528, step[:1]), self.c.m.write(self.info + 4885, step[1:])

    def control(self) -> None:
        b = control_blocks(self.c)
        self.sp = self.c.m.reg('rsp')
        self.parts.update(published=b[4:5], touches=b[5:8], end=b[9:])

    def end(self) -> None:
        p = self.parts
        if self.c.m.reg('rsp') != self.sp + 8 or len(p) != 6: return
        given = lambda blocks: [Block(0, b.data) for b in blocks]
        blocks = given(self.c.ball_world()) + p['ball'] + given([p['step']] + p['contacts'] + p['published'] + p['touches'] + p['end'])
        self.done = blocks, self.c.run_port('ball_frame', blocks)
        if self.force: self._step(self.real)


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


def made_up_touches(c: PortCheck, control: int, r: random.Random, frames: int = 12) -> None:
    """Frames in which one or several players kick the ball, or it is put somewhere; then the new path."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    registry, ball, log = m.pointer(REGISTRY), m.pointer(control + 32), m.pointer(control + 272) + 1574552
    info, path, frame = m.pointer(registry + 624), m.pointer(registry + 64), r.randrange(10, 60000)
    records, actions = ([m.pointer(at + 40 * p) for p in range(22)] for at in (control + 352, registry + 6600))
    for _ in range(frames):
        place = made_up_place(c, r, path)
        for record in records: m.write(record, bytes(KICK_RECORD))
        for p in r.sample(range(22), r.choice((0, 1, 1, 1, 2, 2, 3))):
            made_up_record(c, r, records[p], place, r.choice(c.methods or (4,)))
            if r.random() < 0.1: m.write(records[p], struct.pack('<i', 8))
            m.write(records[p] + 44, bytes(r.randrange(1, 60) for _ in range(12)))
            m.write(records[p] + 56, struct.pack('<BB', r.random() < 0.3, r.randrange(3)))
            m.write(records[p] + 269, struct.pack('<B2x16s', r.choice((1, 1, 3)), r.randbytes(16)))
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
        if 'control_ball' in c.calls_of:
            for record in records: m.write(record + 20, bytes([r.random() < 0.02]))
            c.call('control_ball', control)
        c.call('begin_ball_frame', ball)


FRAME_END = {'goal_net', 'follow_goal_line', 'control_ball', 'report_ball'}


def made_up_frame_end(c: PortCheck, control: int, r: random.Random) -> None:
    """The ball at the ends and lines of the pitch and in the nets; scenes and players that hold it; the report."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    registry, ball = m.pointer(REGISTRY), m.pointer(control + 32)
    info, path, weather, pitch = (m.pointer(registry + at) for at in (624, 64, ENVIRONMENT, 10920))
    length, width = struct.unpack('<2f', m.read(pitch, 8))
    data, motion, scene = m.pointer(m.pointer(ball + PATH_REFERENCE + 16) + 16) + BALL_PATH, m.alloc(36), [m.pointer(registry + 504) + 16, info + 4885, m.pointer(registry + 424) + 141]
    kept = [(at, m.read(at, 1)) for at in (*scene, info + 4528)]

    def go(at_goal: bool) -> tuple[list[float], list[float], list[float]]:
        """Place before, place and speed around a goal or a line."""
        end, side = r.choice((-1, 1)), r.choice((-1, 1))
        if at_goal: now = [end * (length + r.choice((u(-0.7, 0.7), u(0, 3)))), r.choice((0.10868593, u(0.1, 2.5), u(2, 4))), r.choice((u(-3.7, 3.7), side * u(3, 5), u(-8, 8)))]
        else: now = [u(-60, 60), r.choice((0.10868593, u(0.1, 5))), side * (width + u(-0.5, 0.5))] if r.random() < 0.5 else [end * (length + u(-0.5, 0.5)), u(0.1, 5), u(-40, 40)]
        speed = [r.gauss(0, r.choice((1, 8, 20))) for _ in range(3)]
        if at_goal and r.random() < 0.2:  # steeply past the bar, over the line within this frame
            now, speed = [end * (length + u(0.02, 0.15)), 2.5 + u(-0.15, 0.15), u(-3, 3)], [end * u(9, 20), r.choice((-1, 1)) * u(8, 20), 0.0]
        if r.random() < 0.1: speed[0] = 0.0
        return [v - w / 60 for v, w in zip(now, speed)], now, speed

    for _ in range(12):
        before, now, speed = go(True)
        m.write(motion, floats(*now, *speed, *(r.gauss(0, 0.05) for _ in range(3))))
        c.call('goal_net', m.pointer(control + 40), motion, r.choice((0, 1, 1, 1, 2, 2, 2)))
        m.write(path + 10580, floats(*before)), m.write(path + 136, floats(*now))
        m.write(ball + 4, floats(*(now if r.random() < 0.8 else before))), m.write(ball + 60, struct.pack('<i', r.choice((0, 0, 1, 2))))
        m.write(ball + 100, floats(*(v + w / 60 for v, w in zip(now, speed)), *speed, *(r.gauss(0, 0.05) for _ in range(3))))
        c.call('follow_goal_line', control)

        before, now, speed = go(False)
        if r.random() < 0.3: before, now = (([u(-60, 60), 0.2, u(-40, 40)]) for _ in range(2))
        m.write(ball + 4, floats(*before, *speed)), m.write(ball + 100, floats(*now, *speed)), m.write(data + 136, floats(*now)), m.write(data + 10136, struct.pack('<I', r.choice((0, 1, 1, 1, 2))))
        m.write(ball + 648, struct.pack('<2i', r.choice((255, r.randrange(22))), r.choice((255, r.randrange(22)))) + bytes([r.randrange(9), r.randrange(16), r.randrange(2)]))
        m.write(ball + 660, struct.pack('<4i', r.randrange(16) * 2, r.randrange(4), r.choice((1, 2, 4)), r.randrange(2)))
        record = m.pointer(control + 352 + 40 * r.randrange(22))
        made_up_record(c, r, record, tuple(now), 4), m.write(ball + 1224, struct.pack('<Q', record))
        m.write(weather + 120, struct.pack('<2I', r.randrange(4), r.randrange(4))), m.write(weather + 133, bytes([r.random() < 0.1]))
        turn = [r.gauss(0, 1) for _ in range(4)]
        m.write(held_place(m, ball) + 4, struct.pack('<I', r.random() < 0.3) + floats(*(v + r.gauss(0, 0.1) for v in now), *(v / math.hypot(*turn) for v in turn)))
        c.call('report_ball', ball)
        if r.random() < 0.3: m.write(r.choice(scene), b'\1')
        if r.random() < 0.2: m.write(info + 4528, b'\3'), m.write(info + 5468, floats(u(-52, 52), 0.0, u(-34, 34)))
        if 'control_ball' in c.calls_of: made_up_touches(c, control, r, 1)
        for at, value in kept: m.write(at, value)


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
        m.write(ball + 648, struct.pack('<iiBBBBiiii', 255, r.choice((255, r.randrange(22))), 0, 0, 0, r.random() < 0.05, r.choice((0, 2)), r.randrange(4), r.randrange(5), 0))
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


STEP = {'set_up_restart', 'choose_kick', 'play_kick'}                 # the whole step at the ball, the second with what the first made
RESTARTS = {'penalty', 'throw_in', 'kick_off', 'keep_still', 'free_kick_at_height', 'goal_kick'}
OPEN_KICKS = RESTARTS | STEP | {'chip_shot', 'through_pass', 'clearance', 'push', 'decode_lofted_pass_constants', 'lofted_pass', 'cross', 'rise_limits', 'kick_speed', 'kick_spin', 'shoot', 'blocked_share', 'decode_shot_constants', 'kick_zone', 'kick_ability', 'kick_pressure', 'kick_error_size', 'add_kick_error', 'limit_spoiled_kick', 'kick_with_foot', 'strike', 'offset_limit', 'decode_pass_constants',
              'interception_risk', 'lobs_over_opponent', 'changes_sides', 'crosses_from_wing', 'pass_rise', 'receive_speed', 'ground_pass'}
ERROR_TYPES = (7, 8, 9, 12, 13, 14, 15, 16, 17, 19, 20, 22, 24, 26, 27, 29, 30, 35, 37, 40, 41, 43, 54, 58, 62, 71, 110, *range(135, 149))  # the ones that have rules of their own
ERROR_CLIPS = (2082, 2092, 2096, 2108, 2110, 2113, 2115, 2116, 2119, 2121, 2122, 2123, 2124, 2129, 2131, 2132, 2134, 2136, 2145, 2146, 2147, 2148, 2155, 2165, 2166, 2169, 2170, 2172, 2173, 2176, 2179, 2180, 2191, 4243, 2428, 2436, 2474, 2477, 2480, 2484, 2494, 2545, 2554, 2563, 2564, 2579, 2592, 2594, 2617, 2625, 2626, 2629, 2643, 2685)  # movements with an error of their own
RULED_CLIPS = (2197, 2327, 2390, 2399, 2401, 2407, 2413, 2416, 2474, 2477, 2528, 2567, 2592, 2594, 2599, 2617)  # movements with rules of their own
CLIPS_WITH_TOUCH = ((*RULED_CLIPS,), range(1, 4200), range(2000, 2300))
RISE_CLIPS = (2100, 2109, 2113, 2119, 2126, 2129, 2130, 2131, 2132, 2138, 2143, 2145, 2146, 2153, 2154, 2164, 2165, 2168, 2170, 2171, 2172, 2173, 2176, 2179, 2180, 2187, 2188, 2428, 2592, 2594, 2696, 2757)  # movements with a rise of their own
HEADER_ZONE_TYPES = [7, 8, 9, 12, 13, 24, 27]
NOTED_PASSES = (31, 101, 116, 117)  # a kick with one of them leaves a note in the record
KICK_TYPES, ANIMATION_KNOWN, DIRECTION = 0x14344E380, 0x140724740, 0x14046F230
RULED_TYPES = (10, 28, 31, 32, 42, 46, 60, 61, 65, 65, 66, 70, 73, 81, 84, 100, 101, 102, 103, 104, 105, 105, 106, 107, 108, 119, 121, 132, 133)


def made_up_error_facts(m: MatchFrames, r: random.Random, p: int, action: int, live: int, data: int, situation: int, others: list[int]) -> None:
    u, registry = r.uniform, m.pointer(REGISTRY)
    path, direction = m.pointer(registry + 64), m.alloc(16)
    if not m.call(DIRECTION, path + 10568, direction).ok: raise RuntimeError('direction')
    m.write(path + 10564, m.read(direction, 4))     # the game keeps it together with the velocity
    f32 = lambda v: struct.pack('<f', v)
    for at in (26, 27, 28): m.write(live + at, bytes([r.choice((r.randrange(35, 100), r.randrange(85, 100)))]))
    skills = struct.unpack('<Q', m.read(live + 64, 8))[0]
    m.write(live + 64, struct.pack('<Q', skills | sum(1 << bit for bit in (6, 8, 9, 10, 11, 12, 14, 24, 31, 39, 40) if r.random() < 0.4)))
    m.write(action + 10084, f32(r.choice((720.0, u(0, 360), u(0, 360))))), m.write(action + 2844, f32(r.choice((0.0, u(0, 28))))), m.write(action + 10268, f32(r.choice((0.0, 100.0, u(0, 100)))))
    m.write(action + 10066 + 2, bytes([r.choice((0, 0, 1, 2, 3, 4, 5, 6, 9)) if r.random() < 0.2 else m.read(action + 10068, 1)[0]]))
    if r.random() < 0.3: m.write(action + 2744 + 40, struct.pack('<H', r.choice(ERROR_CLIPS)))
    if r.random() < 0.3: m.write(action + 10066, struct.pack('<h', r.choice(ERROR_TYPES)))
    if r.random() < 0.4: m.write(action + 10069, bytes([r.randrange(18)]))
    if r.random() < 0.15: m.write(action + KICK_FLAGS, struct.pack('<I', struct.unpack('<I', m.read(action + KICK_FLAGS, 4))[0] | 0x20000000))
    m.write(action + 2788, struct.pack('<H', r.choice((1, 10, 30))))
    frame = struct.unpack('<i', m.read(m.pointer(registry + 624) + 4504, 4))[0]
    m.write(data + 1624, struct.pack('<i', frame - r.choice((0, 5, 20, 100)))), m.write(data + 1596, f32(r.choice((0.0, u(0, 0.6)))))
    cursor = m.pointer(registry + CURSORS) + 116 * r.randrange(24)
    if r.random() < 0.6:
        m.write(cursor + 32, struct.pack('<i', p)), m.write(cursor + 13, bytes([r.random() < 0.2])), m.write(cursor + 107, bytes([r.random() < 0.7])), m.write(cursor + 109, bytes([r.randrange(3)]))
    for i in range(3):
        q = struct.unpack('<I', m.read(situation + SITUATION + 200 * p + 8 * (i + 11 * (p < 11)), 4))[0]
        if q not in others: continue
        state = m.pointer(registry + ACTION_STATE + 40 * q)
        m.write(state + 1, bytes([r.choice((0, 8, 10, 11, 13, 14, 21, 72, 72))])), m.write(state + 44, bytes([r.randrange(70)])), m.write(state + 60, bytes([r.randrange(3)]))
        m.write(m.pointer(registry + PLAYER_DATA + 40 * q) + 1364, f32(u(0, 360))), m.write(situation + BEARINGS + 88 * p + 4 * q, f32(u(-180, 540)))
        if r.random() < 0.6:
            away = f32(r.choice((u(0.3, 2.5), u(0.3, 6))) ** 2)
            for one, other in ((p, q), (q, p)): m.write(distance_squared(m, situation, one, other), away)  # the match keeps both, always equal


OWN_GOALKEEPER = 0x140A638C0                       # (state, player): keeps the goal of their team
LANES, PASSES = {'interception_risk', 'lobs_over_opponent', 'changes_sides', 'crosses_from_wing'}, {'pass_rise', 'receive_speed', 'ground_pass', 'lofted_pass', 'cross', 'through_pass', 'clearance', 'push'} | RESTARTS | STEP


def direction_between(a: tuple[float, ...], b: tuple[float, ...]) -> float: return math.degrees(math.atan2(b[0] - a[0], b[2] - a[2])) % 360


def pitch_places(m: MatchFrames, p: int) -> list[tuple[int, int]]:
    """Where the values are that made_up_pitch changes."""
    registry = m.pointer(REGISTRY)
    kept = [(m.pointer(registry + 624) + 5960, 22)]
    for q in range(22): kept += [(m.pointer(registry + PLAYER_DATA + 40 * q), 1460), (m.pointer(registry + ACTION_B + 40 * q) + 4796, 12), (m.pointer(registry + ACTION_STATE + 40 * q), 320)]
    for t in (0, 1): kept += [(m.pointer(registry + TEAM_DATA + 40 * t) + 592, 5), (m.pointer(registry + TEAM_DATA + 40 * t) + 34768, 88)]
    return kept + [(situation_of(m, p) + 56, 32), (situation_of(m, p) + BALL_DISTANCES - 4, 200)]


def situation_of(m: MatchFrames, p: int) -> int: return m.pointer(m.pointer(m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION) + 2744 + 0x3008) + 24)


def made_up_pitch(c: PortCheck, r: random.Random, p: int, side: int, place: tuple[float, ...]) -> list[tuple[int, tuple[float, float, float]]]:
    """All 22 players around a ball at `place`, with distances, directions and lines that fit together. Returns team mates and where a pass to them goes."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    registry, situation, own = m.pointer(REGISTRY), situation_of(m, p), p // 11
    places: list[tuple[float, float, float]] = [(0.0, 0.0, 0.0)] * 22
    for q in range(22): places[q] = (u(-52, 52), 0.0, u(-33, 33))
    places[p] = (place[0] + r.gauss(0, 0.4), 0.0, place[2] + r.gauss(0, 0.4))
    mates, others = [q for q in range(11 * own, 11 * own + 11) if q != p], list(range(11 * (1 - own), 11 * (1 - own) + 11))
    passes, across = [], r.random() < 0.5            # across: from the middle to a wing, or from a wing to the middle
    outwards, close = abs(place[2]) < 19, not across and r.random() < 0.4  # close: a short pass with somebody right in the way
    for q in r.sample(mates, 4):
        away, heading = r.choice((u(3, 14), u(8, 25), u(22, 40))), math.radians(r.choice((u(0, 360), 90.0 * side + r.gauss(0, 40), r.choice((0, 180)) + r.gauss(0, 25))))
        if across: away, heading = u(19, 42), math.radians((0 if (place[2] >= 0) == outwards else 180) + u(-60, 60))
        places[q] = (place[0] + away * math.sin(heading), 0.0, place[2] + away * math.cos(heading))
        if close: places[q] = tuple(a + (b - a) * u(4, 14) / away for a, b in zip(place, places[q]))
        if r.random() < 0.05: places[q] = (-side * u(46, 53), 0.0, u(-7, 7))  # the own goal mouth
        passes.append((q, tuple(v + r.choice((0.0, r.gauss(0, 1.5))) for v in places[q])))
    r.shuffle(others)
    for q, (_, to) in zip(others, (r.choice(passes) for _ in range(r.randrange(8)))):  # in the way, or close to a receiver
        share, beside = r.choice((u(0.05, 0.6), u(0.6, 1.0), u(1.0, 1.2))), r.choice((0.4, 1.5, 4.0))
        places[q] = tuple(a + share * (b - a) + r.gauss(0, beside) for a, b in zip(place, to))
    if close:
        (_, to), away = r.choice(passes), r.choice((u(0.9, 5.2), u(1, 4)))
        places[others[0]] = tuple(a + (b - a) * away / math.dist(place, to) + r.gauss(0, 0.7) for a, b in zip(place, to))
    if across:                                      # nobody near but a few at the limits of the rules: beside the way, and around the receiver
        _, to = r.choice(passes)
        for q in others[:8]: places[q] = (u(-52, 52), 0.0, -math.copysign(u(10, 33), to[2]) if outwards else u(-33, 33))
        for q in others[8:10]:
            share, turn = u(0.15, 0.9) * math.dist(place, to), math.radians(direction_between(place, to) + u(-30, 30))
            places[q] = (place[0] + share * math.sin(turn), 0.0, place[2] + share * math.cos(turn))
        if r.random() < 0.5: places[others[10]] = (to[0] + u(-8, 8), 0.0, to[2] + u(-8, 8))
    places = [(x, 0.0, z) for x, _, z in places]
    for q in range(22):
        data, speed, heading, doing = m.pointer(registry + PLAYER_DATA + 40 * q), r.choice((0.0, 0.004, u(0, 0.05), u(0, 0.15))), u(0, 2 * math.pi), m.pointer(registry + ACTION_STATE + 40 * q)
        m.write(data + 1364, floats(r.choice((math.degrees(heading), u(0, 360))))), m.write(data + 1372, floats(*places[q])), m.write(data + 1396, floats(speed * math.sin(heading), 0.0, speed * math.cos(heading)))
        m.write(data + 1456, struct.pack('<i', r.choice((1, 3, 3, 4, 5, 5)))), m.write(m.pointer(registry + ACTION_B + 40 * q) + 4796, floats(r.gauss(0, 1), 0.0, r.gauss(0, 1)))
        m.write(doing + 1, bytes([r.choice((2, 3, 3, r.randrange(94)))])), m.write(doing + 8, struct.pack('<I', 0x2000 if r.random() < 0.05 else 0))
        near = b''
        for half in (0, 11):
            away = sorted((sum((a - b) ** 2 for a, b in zip(places[q], places[o])), o) for o in range(half, half + 11) if o != q)
            near += b''.join(struct.pack('<if', o, d) for d, o in away) + (struct.pack('<if', 255, 0.0) if len(away) < 11 else b'')
        order = [struct.unpack_from('<i', near, 8 * i)[0] for i in range(22)]
        index = bytes(order.index(o if o != q else 255) % 11 for o in range(22))
        m.write(situation + SITUATION + 200 * q, near), m.write(situation + SITUATION + 200 * q + 178, index)
        m.write(situation + BEARINGS + 88 * q, floats(*(direction_between(places[q], places[o]) if o != q else 0.0 for o in range(22))))
    if across:
        m.write(m.pointer(registry + PLAYER_DATA + 40 * p) + 1364, floats(((0 if passes[0][1][2] > place[2] else 180) + u(-100, 100)) % 360))
        for q, to in passes:                        # on the way to the ball, to the goal or away from both, slow and fast
            speed, heading = r.choice((0.0, u(0.03, 0.07), u(0, 0.15))), math.radians(r.choice((direction_between(places[q], to) + u(-80, 80), 90 * side + u(-80, 80), u(0, 360))))
            m.write(m.pointer(registry + PLAYER_DATA + 40 * q) + 1396, floats(speed * math.sin(heading), 0.0, speed * math.cos(heading)))
    for t in (0, 1):
        team, way = m.pointer(registry + TEAM_DATA + 40 * t), side if t == own else -side
        rows = sorted((places[q][0] * way for q in range(11 * t, 11 * t + 11)), reverse=True)
        m.write(team + 592, floats(90.0 if way > 0 else 270.0) + struct.pack('<b', way)), m.write(situation + 56 + 20 * t, floats(*(way * rows[i] for i in (1, 5, 8))))
        for i in range(11): m.write(team + 34768 + 8 * i, struct.pack('<i', 0 if i < 5 else 1 if i < 10 else 2))
    m.write(m.pointer(registry + 624) + 5960, bytes(r.random() < 0.95 for _ in range(22)))
    return passes


def made_up_receiver(m: MatchFrames, r: random.Random, p: int, action: int, q: int, to: tuple[float, ...], place: tuple[float, ...]) -> None:
    """The command of a pass to player q, what he is doing and how much the user is helped."""
    u, registry = r.uniform, m.pointer(REGISTRY)
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    m.write(action + KICK_KIND, bytes([r.choice((9, 9, 9, 9, 8, 25))]))
    m.write(action + COMMAND + 20, struct.pack('<i', r.choice((q, q, q, q, q, q, 255)))), m.write(action + COMMAND + 44, floats(to[0], r.choice((to[1], to[1], u(0, 1))), to[2]))
    m.write(action + COMMAND, floats((direction_between(place, to) + r.gauss(0, 10)) % 360)), m.write(action + COMMAND + 332, bytes([r.choice((0, 0, 0, 0, 0, 0x20, 1, 0x21))]))
    flags = struct.unpack('<I', m.read(action + KICK_FLAGS, 4))[0]
    m.write(action + KICK_FLAGS, struct.pack('<I', flags | (0x2000000 if r.random() < 0.1 else 0)))
    cursor = m.pointer(registry + CURSORS) + 116 * r.randrange(24)
    for i in range(24): m.write(m.pointer(registry + CURSORS) + 116 * i + 32, struct.pack('<i', 255))
    if r.random() < 0.7: m.write(cursor + 32, struct.pack('<i', p)), m.write(cursor + 13, bytes([r.random() < 0.15])), m.write(cursor + 107, bytes([r.choice((0, 1, 1, 2, 2, 3, 3, 4))]))
    for t in range(11 * (p // 11), 11 * (p // 11) + 11):
        doing, data, kind = m.pointer(registry + ACTION_STATE + 40 * t), m.pointer(registry + PLAYER_DATA + 40 * t), r.choice((3, 3, r.randrange(94), r.choice((0, 1, 3, 4, 5, 24, 29, 30))))
        facing = struct.unpack('<f', m.read(data + 1364, 4))[0]
        m.write(doing + 1, bytes([kind])), m.write(doing + 84, floats(r.choice((0.0, u(0, 12), u(8, 30))))), m.write(doing + 292, floats(r.choice(((facing + r.gauss(0, 30)) % 360, u(0, 360)))))
        m.write(doing + 26, struct.pack('<H', r.choice((0, 1, 2, 3, 4, 10, 30)))), m.write(doing + 24, struct.pack('<H', r.choice(r.choice(CLIPS_WITH_TOUCH))))
        m.write(data + 1012, bytes([r.random() < 0.9])), m.write(data + 264, bytes(1)), m.write(data + 1020, floats(r.choice((u(0, 22), u(22, 32)))))
        m.write(m.pointer(registry + ACTION_B + 40 * t) + 4796, floats(r.gauss(0, 1.2), 0.0, r.gauss(0, 1.2)))
    situation = situation_of(m, p)
    for t in range(22): m.write(situation + BALL_DISTANCES + 8 * (m.read(situation + BALL_DISTANCES + 174 + t, 1)[0] + 11 * (t > 10)), floats(r.choice((u(1, 14), u(1, 40))) ** 2))


def made_up_loft(m: MatchFrames, r: random.Random, p: int, action: int, q: int, side: int, place: tuple[float, ...]) -> None:
    """A far pass, to a receiver near the opponents' last line, or on the free way that the low pass needs."""
    u, registry, situation = r.uniform, m.pointer(REGISTRY), situation_of(m, p)
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    live, data = m.pointer(registry + ACTION_B + 40 * p) + LIVE, m.pointer(registry + PLAYER_DATA + 40 * q)
    m.write(action + LEAST_POWER, floats(u(0, 1)))
    m.write(live + 64, struct.pack('<Q', struct.unpack('<Q', m.read(live + 64, 8))[0] | (0x20000 if r.random() < 0.6 else 0)))
    if r.random() < 0.6:
        away, heading = u(18, 48), math.radians(90.0 * side + r.choice((r.gauss(0, 30), u(-180, 180))))
        there = (place[0] + away * math.sin(heading), 0.0, place[2] + away * math.cos(heading))
        m.write(data + 1372, floats(*there)), m.write(action + COMMAND + 44, floats(*(v + r.choice((0.0, r.gauss(0, 1.5))) for v in there)))
        m.write(action + COMMAND, floats((math.degrees(heading) + r.gauss(0, 10)) % 360))
    x = struct.unpack('<f', m.read(data + 1372, 4))[0]
    if r.random() < 0.6: m.write(situation + 64 + 20 * (1 - p // 11), floats(x + side * u(-6, 10)))
    if r.random() < 0.05: m.write(action + COMMAND + 20, struct.pack('<i', 11 * (p // 11)))
    if r.random() < 0.5:                            # nobody near the kicker
        for half in (0, 88): m.write(situation + SITUATION + 200 * p + half + 4, floats(u(1, 15) ** 2))
    if r.random() < 0.2: m.write(action + COMMAND + 316, bytes(12))


def made_up_cross(m: MatchFrames, r: random.Random, p: int, action: int, q: int, side: int, place: tuple[float, ...]) -> None:
    u = r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    here = struct.unpack('<3f', m.read(m.pointer(m.pointer(REGISTRY) + PLAYER_DATA + 40 * p) + 1372, 12))
    away, heading = r.choice((u(3, 70), u(11, 42))), u(0, 2 * math.pi)
    m.write(action + COMMAND + 44, floats(here[0] + away * math.sin(heading), r.choice((0.0, u(0, 3))), here[2] + away * math.cos(heading)))
    m.write(action + COMMAND + 12 + 168, floats(u(5, 40), u(1, 40), u(5, 30), u(-5, 40))), m.write(action + COMMAND + 12 + 192, bytes([r.random() < 0.2]))
    m.write(action + COMMAND + 12 + 16, struct.pack('<i', r.randrange(5)))
    if r.random() < 0.6: m.write(action + 9305, bytes([19]))


def made_up_through(m: MatchFrames, r: random.Random, p: int, action: int, q: int, side: int, place: tuple[float, ...]) -> None:
    u = r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    if r.random() < 0.6:
        away, heading = u(5, 50), u(0, 2 * math.pi)
        m.write(action + COMMAND + 44, floats(place[0] + away * math.sin(heading), r.choice((0.0, u(0, 1))), place[2] + away * math.cos(heading)))
    m.write(action + COMMAND + 12 + 28, floats(r.choice((u(15, 120), u(40, 95))))), m.write(action + COMMAND + 330, bytes([r.choice((2, 2, 0, 1, 3))]))
    m.write(action + COMMAND + 12 + 80, bytes([r.random() < 0.2])), m.write(action + COMMAND + 12 + 16, struct.pack('<i', r.randrange(5)))
    if r.random() < 0.4: m.write(action + 10066, struct.pack('<h', r.randrange(100, 105)))


def made_up_restart(c: PortCheck, name: str, r: random.Random, p: int, action: int, q: int, place: tuple[float, ...]) -> None:
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    here = struct.unpack('<3f', m.read(m.pointer(m.pointer(REGISTRY) + PLAYER_DATA + 40 * p) + 1372, 12))
    m.write(action + COMMAND + 20, struct.pack('<i', q if r.random() < 0.9 else 255)), m.write(action + COMMAND + 330, bytes([r.choice((0, 1, 2, 2, 3))]))
    if name == 'throw_in':
        live, away, heading = m.pointer(m.pointer(REGISTRY) + ACTION_B + 40 * p) + LIVE + 64, r.choice((u(2, 40), u(8, 25))), u(0, 2 * math.pi)
        m.write(live, struct.pack('<Q', r.choice((0, 0x80000))))
        m.write(action + COMMAND + 44, floats(here[0] + away * math.sin(heading), r.choice((0.0, u(0, 2))), here[2] + away * math.cos(heading)))
        if r.random() < 0.5:                        # the receiver at any distance from where he gets the ball
            m.write(m.pointer(m.pointer(REGISTRY) + PLAYER_DATA + 40 * q) + 1372, floats(*(v + r.gauss(0, r.choice((1.5, 5))) for v in struct.unpack('<3f', m.read(action + COMMAND + 44, 12)))))
    elif name == 'goal_kick':
        spot, away, heading = struct.unpack('<3f', m.read(m.pointer(m.pointer(REGISTRY) + 624) + 5468, 12)), u(3, 75), u(0, 2 * math.pi)
        m.write(action + KICK_KIND, bytes([63])), m.write(goal_kick_table(m) + 16, struct.pack('<i', r.randrange(2)))
        if r.random() < 0.4: m.write(action + COMMAND + 8, bytes(4))
        m.write(action + COMMAND + 324, floats(r.choice((u(-1.2, 1.2), 0.0, 1.0, -1.0))))
        m.write(action + COMMAND + 44, floats(spot[0] + away * math.sin(heading), 0.0, spot[2] + away * math.cos(heading)))
    else: m.write(action + COMMAND + 44, floats(math.copysign(52.5, place[0]), r.choice((u(0, 2.6), u(0, 2.6), 0.1, 2.44)), u(-3.8, 3.8)))


def made_up_restart_aim(c: PortCheck, r: random.Random, p: int, action: int, side: int, place: tuple[float, ...]) -> None:
    """The set-up of any restart; afterwards the command is as before."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    live, team = m.pointer(m.pointer(REGISTRY) + ACTION_B + 40 * p) + LIVE, m.pointer(m.pointer(REGISTRY) + TEAM_DATA + 40 * (p // 11))
    kept = [(at, m.read(at, n)) for at, n in ((action + COMMAND, 336), (action + KICK_KIND, 1), (action + GENERATOR, 4), (live + 26, 1), (live + 32, 1), (live + 64, 8), (team + 41620, 12))]
    m.write(action + KICK_KIND, bytes([r.choice((32, 33, 38, 39, 42, 43, 50, 54, 54, 54, 54, 63, r.randrange(94)))]))
    for at in (26, 32): m.write(live + at, bytes([r.randrange(35, 100)]))
    m.write(live + 64, struct.pack('<Q', sum(1 << bit for bit in (8, 29, 31) if r.random() < 0.5)))
    m.write(team + 41620, struct.pack('<I', r.choice((0, r.randrange(900), 100 * r.randrange(8))))), m.write(team + 41628, bytes([r.random() < 0.1]))
    m.write(action + COMMAND + 4, floats(u(-1, 1), r.choice((0.0, 0.0, u(0, 1), u(0, 0.3), 1.0))))
    m.write(action + COMMAND + 44, floats(*r.choice(((side * 52.5, r.choice((0.0, u(0, 2.6), u(0, 2.6), -1.0)), u(-3.9, 3.9)), tuple(v + w for v, w in zip(place, (u(-45, 45), u(0, 1), u(-45, 45))))))))
    out, way = r.choice((0.0, u(0, 1), u(0.45, 0.55), 1.0)), math.radians(r.choice((u(0, 360), 45.0 * r.randrange(8), r.choice((22.5, 66.5, 112.5, 157.5)) * r.choice((-1, 1)) + 180 + r.gauss(0, 0.3))))
    m.write(action + COMMAND + 316, floats(out * math.sin(way), 0.0, out * math.cos(way))), m.write(action + COMMAND + 330, bytes([r.choice((0, 0, 1, 2, 2))]))
    c.call('set_up_restart', action)
    for at, old in kept: m.write(at, old)


# Kinds of action with the aims that choose their kicks, and what fills the command.
STEPS = [((8, 42), (19, 97, 21, 18, 18, 27)), ((9, 31, 37, 41, 51, 64), (24, 24, 28, 22, 22, 27)), ((10, 10, 43), (93, 25, 25, 25)), ((32, 38, 50), (18, 19, 21)), ((33, 39), (25, 93)), ((25,), (22,)),
         ((27, 28), (4,)), ((40,), (4,)), ((54,), (25,)), ((63,), (18,)), ((65,), (64,)), ((66,), (65, 66)), ((68,), (79,))]
OUT_OF_HANDS = (65, 66, 68)     # a goalkeeper punts, throws, drops the ball


def made_up_hands(c: PortCheck, r: random.Random, p: int, action: int, q: int, place: tuple[float, ...]) -> None:
    """A goalkeeper who plays the ball out of his hands: his style, where to, and the mate who waits there."""
    m, u, registry = c.m, r.uniform, c.m.pointer(REGISTRY)
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    state, live, data = (m.pointer(registry + at + 40 * p) for at in (ACTION_STATE, ACTION_B, PLAYER_DATA))
    m.write(state + 66, bytes([r.randrange(11), r.randrange(4)])), m.write(state + 5, bytes([r.choice((6, 10, 14, 18))]))
    m.write(live + LIVE + 64, struct.pack('<Q', sum(1 << bit for bit in (18, 20, 35) if r.random() < 0.4)))
    m.write(action + 2744 + 40, struct.pack('<H', r.choice((3327, 4272, 4273, 4274, 4275, 855))))
    away, heading = u(3, 70), math.radians(struct.unpack('<f', m.read(data + 1364, 4))[0] + r.choice((r.gauss(0, 15), r.gauss(0, 40), u(-180, 180))))
    there = (place[0] + away * math.sin(heading), r.choice((0.0, u(0, 3))), place[2] + away * math.cos(heading))
    m.write(action + COMMAND + 8, floats(r.choice((0.0, 1.0, u(0, 1))))), m.write(action + COMMAND + 20, struct.pack('<i', r.choice((q, q, 255)))), m.write(action + COMMAND + 44, floats(*there))
    m.write(data + 1488, m.read(action + 9305, 1) + bytes(3))
    if r.random() < 0.7: m.write(m.pointer(registry + PLAYER_DATA + 40 * q) + 1372, floats(there[0] + r.gauss(0, 3), 0.0, there[2] + r.gauss(0, 3)))


def made_up_step(c: PortCheck, r: random.Random, p: int, action: int, q: int, record: int, to: tuple[float, ...], place: tuple[float, ...], side: int) -> None:
    """The whole step at the ball for any action that kicks it: first the choice, then the kick with its error."""
    m, u = c.m, r.uniform
    floats = lambda *v: struct.pack('<%df' % len(v), *v)
    registry, scene = m.pointer(REGISTRY), m.pointer(m.pointer(REGISTRY) + SCENE)
    info, live, path = m.pointer(registry + 624), m.pointer(registry + ACTION_B + 40 * p) + LIVE, m.pointer(registry + 64)
    kinds, aims = r.choice([s for s in STEPS if (set(s[0]) & set(c.methods) if c.methods else p % 11 == 0 or s[0][0] not in OUT_OF_HANDS)])
    kind, aim = r.choice(kinds), r.choice(aims)
    aimed = m.read(action + COMMAND + 44, 12)
    made_up_receiver(m, r, p, action, q, to, place)
    if aim in (19, 97, 21): made_up_cross(m, r, p, action, q, side, place)
    elif aim == 24: made_up_through(m, r, p, action, q, side, place)
    elif aim == 18: made_up_loft(m, r, p, action, q, side, place)
    if kind in (27, 28, 63): made_up_restart(c, 'goal_kick' if kind == 63 else 'throw_in', r, p, action, q, place)
    if kind in (10, 43, 33, 39, 54):
        m.write(action + COMMAND + 44, aimed)
        m.write(action + COMMAND + 20, struct.pack('<i', q if r.random() < 0.15 else 255)), m.write(action + COMMAND + 330, bytes([r.choice((0, 0, 1, 2, 3))]))
    if kind in (32, 33, 38, 39, 50) and r.random() < 0.4: m.write(action + COMMAND + 8, bytes(4))
    if r.random() < 0.2: m.write(action + COMMAND + 48, bytes(4))
    m.write(action + 2760, bytes((kind, kind))), m.write(action + 9305, bytes([aim])), m.write(action + TOUCH_NUMBER, bytes([r.choice((0, 0, 0, 1, 2))])), m.write(action + 14168, floats(u(0.6, 1.4)))
    if kind in OUT_OF_HANDS: made_up_hands(c, r, p, action, q, place)
    m.write(action + 2814, struct.pack('<h', r.choice((151, r.randrange(1, 151))))), m.write(live + 53, bytes([r.randrange(5)]))
    for q2 in range(22): m.write(m.pointer(registry + ACTION_B + 40 * q2) + LIVE + 49, bytes([r.randrange(150, 206)]))
    m.write(action + 11584, r.randbytes(4)), m.write(action + 11576, r.randbytes(4))
    if r.random() < 0.08: m.write(action + 10066, struct.pack('<h', r.choice(NOTED_PASSES)))
    m.write(info + 5948, struct.pack('<2i', *r.choice(((p, 255), (255, p), (q, p), (255, 255)))))
    if scene and r.random() < 0.15: m.write(scene + 156, b'\1'), m.write(scene + 160 + 58016, bytes([r.random() < 0.7])), m.write(scene + 160, struct.pack('<i', p) + m.read(scene + 160 + 4 * 14641, 4))
    number_of(m, EMPTY_RECORD, record)
    c.facts[action], c.motion = kick_facts(m, p), receiver_motion(m, action, p)
    c.next_touch = next_touch(m, action, c.facts[action])
    if 'set_up_restart' in c.calls_of: made_up_restart_aim(c, r, p, action, side, place)
    if 'choose_kick' in c.calls_of: c.call('choose_kick', action, record, path)
    if 'play_kick' in c.calls_of: c.call('play_kick', action, record)


def made_up_chip(c: PortCheck, r: random.Random, action: int, record: int) -> None:
    m, tuning = c.m, c.m.pointer(c.m.pointer(c.m.pointer(c.m.pointer(TUNING)) + 8 * 58) + 8)
    kept = m.read(tuning, 216)
    if r.random() < 0.3: m.write(tuning + 120, struct.pack('<f', r.choice((1.0, 1.5, 0.0, r.random()))))
    c.call('chip_shot', action, record)
    m.write(tuning, kept)


def made_up_lanes(c: PortCheck, r: random.Random, p: int, place: tuple[float, ...], passes: list[tuple[int, tuple[float, float, float]]]) -> None:
    m, u = c.m, r.uniform
    start, target, state = m.alloc(16), m.alloc(16), m.pointer(m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION) + 2744 + 0x3008)
    m.write(start, struct.pack('<3f', *place))
    number = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
    for q, to in passes:
        m.write(target, struct.pack('<3f', *to))
        for name in LANES & set(c.calls_of):
            if name == 'interception_risk':
                m.mu.reg_write(UC_X86_REG_XMM3, number(r.choice((math.dist(place, to), u(1, 45)))))
                c.call(name, m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION), q, target, 0, start, number(r.choice((0.0, 0.01, u(0, 0.5)))))
            elif name == 'lobs_over_opponent': c.call(name, state, p, target, r.randrange(2))
            else: c.call(name, state, p, q, target)


def made_up_open_kicks(c: PortCheck, ball: int, r: random.Random) -> None:
    """Kicks in open play, most of them shots: any movement, command and player, opponents in and out of the way."""
    m, u = c.m, r.uniform
    floats, near = (lambda *v: struct.pack('<%df' % len(v), *v)), (lambda place, size: [v + r.gauss(0, size) for v in place])
    registry = m.pointer(REGISTRY)
    info, path, record, first, second = m.pointer(registry + 624), m.pointer(registry + 64), m.alloc(KICK_RECORD + 32), m.alloc(16), m.alloc(16)
    headers = [t for t in range(1, 151) if m.read(KICK_TYPES + 16 * t + 12, 1)[0] <= 1] + 3 * HEADER_ZONE_TYPES
    shots, insteps = ([t for t in range(1, 151) if m.read(KICK_TYPES + 16 * t + 12, 1)[0] == technique] for technique in (4, 2))
    if 'decode_shot_constants' in c.calls_of:
        section, copy = m.alloc(len(SHOT_SECTION)), m.alloc(224)
        numbers = SHOT_SECTION[48:] if r.random() < 0.3 else floats(*(u(0, 200) for _ in range((len(SHOT_SECTION) - 48) // 4)))
        m.write(section, SHOT_SECTION[:48] + numbers)
        c.call('decode_shot_constants', copy, section)
    for name, shipped, head in (('decode_pass_constants', PASS_SECTION, 64), ('decode_lofted_pass_constants', LOFT_SECTION, 48)):
        if name not in c.calls_of: continue
        section, copy = m.alloc(len(shipped)), m.alloc(240)
        words = [shipped[i:i + 4] if i < head or shipped[i + 1:i + 4] == bytes(3) and shipped[i] % 16 == 0 or r.random() < 0.3 else floats(u(0, 200)) for i in range(0, len(shipped), 4)]
        m.write(section, b''.join(words)), m.write(copy, bytes(240))
        if name == 'decode_pass_constants': m.write(section + 12, bytes([r.randrange(2)]))
        c.call(name, copy, section)
    for _ in range(40 if 'kick_zone' in c.calls_of else 0):
        for register, angle in ((UC_X86_REG_XMM0, r.choice((u(-180, 180), r.choice((-157.5, -112.5, -30.5, -22.5, 22.5, 30, 112.5, 157.5)) + u(-1, 1)))), (UC_X86_REG_XMM2, r.choice((u(-180, 180), 0.0)))):
            m.mu.reg_write(register, int.from_bytes(floats(angle), 'little'))
        c.call('kick_zone', 0, r.choice(headers + HEADER_ZONE_TYPES * 5 + list(range(1, 151))))
    for _ in range(40 if 'offset_limit' in c.calls_of else 0):
        m.write(second, struct.pack('<4i', r.randrange(1, 151), r.randrange(8), r.randrange(2), r.randrange(18)))
        m.mu.reg_write(UC_X86_REG_XMM3, int.from_bytes(floats(r.choice((u(0, 30), u(20, 24)))), 'little'))
        c.call('offset_limit', first, path, second)
    for _ in range(10):
        p, side = r.choice((0, 11)) if c.methods and set(c.methods) <= set(OUT_OF_HANDS) else r.randrange(22), r.choice((-1, 1))
        calm = bool({'add_kick_error', 'kick_with_foot'} & set(c.calls_of)) and r.random() < 0.4    # a shot at the outer half of the goal, a slow ball, nobody near: the usual error
        action, live, data = m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION), m.pointer(registry + ACTION_B + 40 * p) + LIVE, m.pointer(registry + PLAYER_DATA + 40 * p)
        kept_table = (goal_kick_table(m) + 16, m.read(goal_kick_table(m) + 16, 4))
        others, team, situation = [q for q in range(22) if q // 11 != p // 11], m.pointer(registry + TEAM_DATA + 40 * (p // 11)) + 596, m.pointer(m.pointer(action + 2744 + 0x3008) + 24)
        kept = [(at, m.read(at, n)) for at, n in ((action, 15296), (live, 72), (data, 1700), (team, 1), (situation + 141000, 8300), (m.pointer(registry + CURSORS), 24 * 116))]
        kept += [(at, m.read(at, n)) for q in others for at, n in ((m.pointer(registry + ACTION_STATE + 40 * q), 64), (m.pointer(registry + PLAYER_DATA + 40 * q) + 1364, 4))]
        put = lambda at, *v: m.write(action + at, floats(*v))
        byte = lambda at, *v: m.write(action + at, bytes(x & 0xff for x in v))

        place = made_up_place(c, r, path)
        if r.random() < 0.7: place = (side * (52.5 - u(2, 35)), place[1], u(-20, 20))
        if (LANES | PASSES) & set(c.calls_of): place = (u(-50, 50), r.choice((0.109, 0.109, place[1], u(0.1, 1.3))), r.choice((u(-18, 18), r.choice((-1, 1)) * u(19.5, 33))))
        way, turn = [r.gauss(0, 0.02 if calm else r.choice((0.02, 0.1, 0.4))) for _ in range(3)], [r.gauss(0, 1) for _ in range(4)]
        for i in range(3):
            q = near(turn, r.choice((0.0, 0.1, 0.5)) * 0.3)
            m.write(path + 136 + 40 * i, floats(*(v + i * w for v, w in zip(place, way)), *(v / math.hypot(*q) for v in q), *(r.gauss(0, 0.05) for _ in range(3))))
        m.write(path + 10532, bytes([r.random() < 0.1]))

        family = r.choice(('header', 'header', 'late shot', 'type 105', 'ruled', 'ruled', 'any', 'any', 'none', 'shot', 'instep', 'type 31'))
        byte(KICK_KIND, r.choice((10, 10, 10, 8, 9)) if r.random() < 0.8 else r.choice((43, 43, 51, 63, 65, 5)))
        byte(2744 + 6586, r.randrange(2))
        for _ in range(r.choice((1, 30, 30))):              # mostly a movement that the game has an animation for
            kick = {'header': r.choice(headers), 'late shot': 65, 'type 105': 105, 'ruled': r.choice(RULED_TYPES), 'any': r.randrange(1, 151), 'shot': r.choice(shots), 'instep': r.choice(insteps), 'type 31': 31, 'none': r.choice((-1, -1, -1, 200))}[family]
            m.write(action + 10066, struct.pack('<h', kick))
            byte(10068, r.choice((0, 0, 1, 2, 3, 4, 6)), r.choice((9, 11) if family == 'late shot' else (9, 9, 11, 6, 15, r.randrange(18))), family == 'late shot' or r.randrange(2))
            m.call(ANIMATION_KNOWN, action)
            if m.reg('rax') & 0xff: break
        plain = family == 'late shot' or r.random() < 0.3
        byte(9308, r.randrange(13)), byte(9305, r.choice((19, 5, 5)) if family != 'instep' else r.choice((19, 5))), byte(10262, r.choice((0, 200))), byte(2820, r.choice((4, 0, 0, 1)))
        m.write(action + 2744 + 40, struct.pack('<H', r.choice((r.choice(RULED_CLIPS), r.choice(RISE_CLIPS), r.randrange(1, 4200)))))
        m.write(action + KICK_FLAGS, struct.pack('<I', r.choice((0, 0, 0, 0x200000)) | 0x11))
        here, facing, run = near((place[0], 0.0, place[2]), 0.5), u(0, 360), r.choice((0.0, u(0, 0.17)))
        heading = (facing + r.choice((0, r.gauss(0, 40), u(-180, 180)))) % 360
        put(8, *here), put(20, *near(here, r.choice((0.0, 0.05, 0.12)))), put(32, facing), put(3044, (facing + r.gauss(0, 30)) % 360)
        put(9340, heading, run * math.sin(math.radians(heading)), 0.0, run * math.cos(math.radians(heading)))
        put(10076, r.choice((0.0, u(-180, 180))), u(0, 1)), put(10088, r.choice((0.0, u(0, 0.4), 1.0)))

        made_up_record(c, r, record, place, r.randrange(9))
        wish = bytearray(m.read(record, KICK_RECORD + 16))
        made_up_record(c, r, record, place, r.randrange(9))
        if r.random() < 0.8: wish[32:44] = floats(side * 52.5, r.choice((u(0, 2.6), 0.4, u(0, 1))), r.choice((u(-3.66, 3.66), r.choice((-1, 1)) * u(1.8, 3.7), 0.0)))
        else: wish[32:44] = floats(r.choice((-1, 1)) * u(52, 58), 1.0, u(-5, 5))
        wish[16:20], wish[56:58] = struct.pack('<i', r.choice((0, 0, 0, 1, 2, 3))), bytes((r.random() < 0.2, r.randrange(5)))
        if calm: wish[32:44] = floats(side * 52.5, u(0, 2.4), r.choice((-1, 1)) * u(1.7, 3.6))
        stick = lambda: r.choice((0.0, u(-1, 1)))
        put(COMMAND, u(0, 360), stick(), r.choice((u(0, 1), u(0, 1), u(0, 0.4), u(0.8, 1), 1.0, 0.1, 0.91)))
        m.write(action + COMMAND + 12, bytes(wish)), put(COMMAND + 316, stick(), 0.0, stick()), byte(COMMAND + 328, 0, r.randrange(4), 0, 0, r.choice((0, 1)) if plain or family == 'header' else r.choice((0, 0, 0, 0x20, 0x20, 1, 0x21, 4)))
        m.write(action + SHOT_STYLE, struct.pack('<I', sum(bit for bit in (0x800, 0x1000, 0x4000, 0x8000, 0x20000) if not plain and r.random() < 0.15) | 5))
        m.write(action + GENERATOR, struct.pack('<I', r.getrandbits(31)))

        for at in (29, 32, 33, 40, 42): m.write(live + at, bytes([r.choice((r.randrange(35, 100), r.randrange(85, 100)))]))
        m.write(live + 38, bytes([r.randrange(4)])), m.write(live + 52, bytes([r.randrange(2)])), m.write(live + 14, bytes([r.choice((0, 3, 8))]))
        m.write(live + 64, struct.pack('<Q', r.choice((0, 0x80)) | r.choice((0, 0x8000)) | r.choice((0, 0x100)) | r.choice((0, 0x200000000))))
        m.write(team, struct.pack('<b', side))
        m.write(data + 1552, struct.pack('<I', r.choice(others + [p, 255]))), m.write(data + 1633, bytes([r.randrange(2)]))
        m.write(info + 4460, struct.pack('<i', r.choice((0, 1, 1, 1, 1, 1, 3)))), m.write(info + 4504, struct.pack('<i', r.randrange(50000)))
        m.write(info + 5460, struct.pack('<ii3f', r.choice((0, 3, 5)), p // 11, *place))
        rows = by_goal(m, situation, side)
        m.write(rows + slot(p, m.read(rows + 178 + p, 1)[0]), floats(u(1, 40) ** 2)), m.write(situation + (141540 if side == 1 else 141532), floats(u(1, 50) ** 2))
        far = sorted(u(0.5, 45) for _ in others) if r.random() < 0.7 else [u(0.5, 45) for _ in others]
        for i, other in enumerate(r.sample(others, 11)):
            m.write(rows + 8 * (i + (0 if p >= 11 else 11)), struct.pack('<i', other))
            for a, b in ((p, other), (other, p)): m.write(distance_squared(m, situation, a, b), floats(far[i] ** 2))
            share = u(0, 1.1)
            stand = [v + share * (w - v) + r.gauss(0, 2) for v, w in zip(place, struct.unpack('<3f', wish[32:44]))]
            m.write(m.pointer(registry + PLAYER_DATA + 40 * other) + 1372, floats(*stand)), m.write(m.pointer(registry + PLAYER_DATA + 40 * other) + 1396, floats(*(r.gauss(0, 0.05) for _ in range(3))))
        made_up_error_facts(m, r, p, action, live, data, situation, others)
        if calm:
            byte(KICK_KIND, 10), byte(9308, r.choice((11, 11, 11, 0, 9, 12, 13, 14))), byte(10068, r.randrange(3)), byte(COMMAND + 332, 0)
            speed = u(0, 0.15)
            put(9344, speed * math.sin(math.radians(heading)), 0.0, speed * math.cos(math.radians(heading)))
            for q in others:
                away = floats(u(12, 40) ** 2)
                for one, other in ((p, q), (q, p)): m.write(distance_squared(m, situation, one, other), away)
        if 'limit_spoiled_kick' in c.calls_of and not calm and r.random() < 0.15:    # a header back to the own goalkeeper
            m.call(0x140A62690, m.pointer(action + 2744 + 0x3008), p >= 11)
            m.write(action + COMMAND + 20, struct.pack('<I', m.reg('rax') & 0xffffffff)), byte(KICK_KIND, 9), byte(10070, 1)
            m.write(action + 10066, struct.pack('<h', r.choice(headers)))
        scene = m.pointer(registry + 944)
        if scene:
            kept += [(at, m.read(at, 8)) for at in (scene + 140, scene + 156, scene + 160 + 58016)]
            m.write(scene + 156, bytes([r.random() < 0.3])), m.write(scene + 140, struct.pack('<i', r.choice((23, 5))))
        passes = []
        if (LANES | PASSES) & set(c.calls_of):
            kept += [(at, m.read(at, n)) for at, n in pitch_places(m, p)]
            passes = made_up_pitch(c, r, p, side, place)
        facts, player_before = kick_facts(m, p), m.read(action, 15296)
        c.facts[action] = facts
        made_up_lanes(c, r, p, place, passes)
        for name in [n for n in c.calls_of if n not in LANES | {'blocked_share', 'decode_shot_constants', 'decode_pass_constants', 'decode_lofted_pass_constants', 'kick_zone', 'strike', 'offset_limit'}]:
            m.write(action, player_before)          # a stumble leaves another movement behind
            c.facts[action] = facts
            if name in ('kick_error_size', 'add_kick_error', 'limit_spoiled_kick', 'kick_with_foot'):
                sizes, velocity, spin, target = m.alloc(64), m.alloc(16), m.alloc(16), m.alloc(16)
                aim = struct.unpack('<3f', wish[32:44])
                angle, rise = math.atan2(aim[0] - place[0], aim[2] - place[2]) + (0.0 if calm else 1.0) * r.choice((0.0, r.gauss(0, 0.5), u(-3.1, 3.1))), math.radians(r.choice((u(0, 12), u(0, 45), u(-20, 5))))
                speed = r.choice((u(5, 60), u(40, 130))) / 216.0
                m.write(velocity, floats(speed * math.cos(rise) * math.sin(angle), speed * math.sin(rise), speed * math.cos(rise) * math.cos(angle)))
                m.write(sizes, bytes(36) + struct.pack('<iff', 3, 0.0, 1.0)), m.write(spin, floats(r.gauss(0, 3), r.gauss(0, 3), r.gauss(0, 1))), m.write(target, bytes(wish[32:44]))
                m.write(record + 56, bytes(r.choice(((0, 3), (0, 3), (0, 3), (1, 0), (1, 1), (1, 2)))))
                if name == 'kick_with_foot':
                    m.write(record + 32, bytes(wish[32:44]))
                    byte(TOUCH_NUMBER, r.choice((max(0, c.facts[action].touches - 1), max(0, c.facts[action].touches - 1), r.randrange(3))))
                    if r.random() < 0.3: byte(KICK_FLAGS, 0x91)
                    c.call(name, m.alloc(128), action, record, velocity, spin)  # of the first argument one number is passed on that nobody reads
                    continue
                c.call(name, action, *{'kick_error_size': (sizes, sizes + 12, sizes + 24, sizes + 36, velocity, sizes + 40, sizes + 44), 'add_kick_error': (record, velocity, spin, target),
                                       'limit_spoiled_kick': (velocity,)}[name])
                continue
            if name == 'chip_shot':
                made_up_chip(c, r, action, record)
                continue
            if name in PASSES:
                q, to = r.choice(passes)
                if name in STEP:
                    if name == c.calls_of[0]: made_up_step(c, r, p, action, q, record, to, place, side)
                    continue
                if name in RESTARTS:
                    made_up_restart(c, name, r, p, action, q, place)
                    c.call(name, action, *((record,) if name in ('throw_in', 'free_kick_at_height') else (action + COMMAND, record)))
                    continue
                away, number = r.choice((math.dist(place, to), u(1, 45))), lambda v: struct.unpack('<I', floats(v))[0]
                target, start, four = m.alloc(16), m.alloc(16), m.alloc(32)
                m.write(target, floats(*to)), m.write(start, floats(*place))
                if name == 'pass_rise':
                    m.mu.reg_write(UC_X86_REG_XMM2, number(away))
                    c.call(name, action, r.randrange(2), 0, four, four + 4, four + 8, four + 12)
                elif name == 'ground_pass':
                    made_up_receiver(m, r, p, action, q, to, place)
                    if r.random() < 0.05: byte(KICK_KIND, 25), m.write(info + 4460, struct.pack('<i', 3)), m.write(info + 5460, struct.pack('<i', r.choice((1, 1, 1, 3))))
                    c.facts[action], c.motion = kick_facts(m, p), receiver_motion(m, action, p)
                    c.call(name, action, record)
                elif name in ('lofted_pass', 'cross', 'through_pass', 'clearance', 'push'):
                    made_up_receiver(m, r, p, action, q, to, place)
                    byte(KICK_KIND, r.choice((9, 9, 9, 8, 25)) if name in ('through_pass', 'push') else r.choice((8, 8, 8, 9, 25)))
                    if name == 'push': put(8, *(v + r.gauss(0, 3) for v in to))
                    else: {'lofted_pass': made_up_loft, 'cross': made_up_cross, 'clearance': made_up_cross, 'through_pass': made_up_through}[name](m, r, p, action, q, side, place)
                    c.facts[action], receiver = kick_facts(m, p), struct.unpack('<I', m.read(action + COMMAND + 20, 4))[0]
                    m.call(OWN_GOALKEEPER, m.pointer(action + 2744 + 0x3008), receiver)
                    c.to_goalkeeper = m.reg('rax') & 0xff
                    c.call(name, action, record)
                else: c.call(name, action, r.choice((q, q, q, q, 255)), r.random() < 0.7, r.random() < 0.3, r.randrange(4), number(away), number(r.choice((away + r.gauss(0, 8), u(4, 40)))), target, start)
                continue
            most = r.choice((115.0, 105.0, 120.0, u(5, 25)))
            m.write(first, floats(5.0)), m.write(second, floats(most))
            c.call(name, action, *{'kick_spin': (first,), 'shoot': (record,), 'kick_ability': (1,)}.get(name, (first, second)))
        for at, old in kept + [kept_table]: m.write(at, old)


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
    if len(sys.argv) < 8 or sys.argv[1] not in ('watch', 'outside', 'made-up', 'frames', 'swap', 'fault'): sys.exit(__doc__)
    mode, library, exe, image, crt, names, frames = sys.argv[1:8]
    m = MatchFrames(exe, image, crt)
    c = PortCheck(library, m, [] if mode == 'frames' else list(ORIGINALS) if names == 'all' else names.split(','), mode)
    if not c.swap:
        if len(sys.argv) > 8: c.record_limit = int(sys.argv[9]) if len(sys.argv) > 9 else 100
        if mode == 'made-up':
            frame_end = bool(FRAME_END & set(c.calls_of))
            touches = frame_end or 'take_touches' in c.calls_of
            contacts = 'resolve_contacts' in c.calls_of
            first = c.at_first('take_touches' if touches else 'resolve_contacts' if contacts else 'advance_ball')
            count, seed, methods = (frames.split(':') + [''])[:3] if ':' in frames else (frames, '1', '')
            c.methods, r = [int(n) for n in methods.split(',') if n], random.Random(int(seed))
            make = made_up_frame_end if frame_end else made_up_touches if touches else made_up_open_kicks if set(c.calls_of) <= OPEN_KICKS else made_up_set_pieces if set(c.calls_of) <= {'launch_set_piece', 'set_piece_spin'} else made_up_set_piece_errors if 'add_set_piece_error' in c.calls_of else made_up_contacts if contacts else made_up_kicks if 'solve_kick' in c.calls_of else made_up_launches if 'launch_ball' in c.calls_of else made_up_flight
            for _ in range(int(count)): make(c, first, r)
        else:
            if mode == 'frames': BallFrames(c, frames.endswith(':steps'))
            watch_frames(c, int(frames.split(':')[0]))
        good = c.report()
        if c.record_limit:
            write_calls(sys.argv[8], c.recorded)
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
