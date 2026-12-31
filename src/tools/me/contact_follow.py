#!/usr/bin/env python3
"""Two players of the real game who run into each other, followed in portable code: the port starts from a frame of the original, gets the same requests for both and
moves, pushes and trips them by itself; the other players are where they were recorded, and so is the ball, unless `ball=own`. With `press=own` whoever presses gets only the button (`fast`: and the one to sprint), and
where he goes and how is worked out here, too. With `recorded` one of the two does what he did in the recording. With `receiver=given` the user's kicks go to whom the original chose. Research tool (docs/me/slice-c.md).

usage: contact_follow.py record <exe> <image>[+<state>] <ucrtbase.img> <player> <other player> <output.gz> <case> [<case of the other player>]
       contact_follow.py board <exe> <image>[+<state>] <ucrtbase.img> <boards.json>
       contact_follow.py bones <exe> <image>[+<state>] <ucrtbase.img> <bones.json>
       contact_follow.py live <recording prefix> <player of the user> <other player> <first frame> <last frame> <output>
       contact_follow.py compare <match_port library> <recording.gz> [from=<frame>] [frames=<n>] [lines=<every n-th>] [ball=own] [press=own|fast] [recorded=1|2] [restart=<kind>:<first frame in play>] [told=<case>] [users=1|2] [kept=<boards.json>] [lead=<n>] [more]
A case is as in request_trace.py: <type, hex>:<degrees>:<strength>*<frames>,... for the player the first controller steers, or none:0:0*<frames>. With a case
of his own the other player gets a second controller. press:<degrees>:<strength> holds the button to press, press_fast the one to sprint with it; 50 to 58 are the kicks of match_frames.kick; <degrees> can be a player instead: at<number>, towards where he is. The part slide:0:0*1 starts a slide with
the game's own setter of actions and the aim its own rule gives, and ball:<x>:<y>:<z>:<speed x>:<y>:<z>*1 puts the ball somewhere with a speed (m, m/s): a made-up shot; place:<x>:<z>*1 puts the player there. watch:0:0*<frames> as the only case steers nobody.
live: the same recording made from a match of the running game (me_record.ps1 -Follow with both, docs/me/vm-lab.md), with these files beside it: <output>.others.gz (the other twenty), <output>.told.gz (what all 22 are up to; not in recordings before 2027), <output>.boards.json, <output>.bones.json. What each
was asked to do is not in it, only the commands of the user, so compare needs `heard`: the port makes everything of the first player's commands, the other one does what he did (recorded=2 is set).
lead: with `heard`, for so many frames before the first one (60) the port only looks on, so that it knows what the match remembers.
users: how many of the two had a controller, the first one or both (2); a user's player looks after the ball less by himself.
told=<case>, the case of the recording again: the first player's user tells the port the same, a goalkeeper's while he has the ball in his hands; aim and way are compared.
The original measures the distances from the ball and the goals only now and then (kept_distances.h). `board` notes what it keeps at the start of a state; compare takes that of the recording's first frame ($PES_PRIVATE/me/port-c/boards.json).
`bones` notes how long chest, head, shoulder and upper arm of all 22 are, which the recordings do not have: $PES_PRIVATE/me/port-c/bones.json is of the match they all come from ([bones=<bones.json>] for another).
About the slide: the rule whether he may begin (0x140788070) lies in relocated code that is not run here.
Reads $PES_PRIVATE/gameplay/constant for the tuning values and $PES_DATA for the animation data.
"""
from __future__ import annotations

import ctypes
import gzip
import hashlib
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'oracle')]

from outdated_board import kept_values  # noqa: E402

ENTRY = 116      # of the table of users
GENERATOR = 13008 + 16   # in the action object
NAMED = ('1', '2', '3', '4')   # commands to slide, to tackle, to tackle hard (probable) and to press
REGISTRY, PLAYERS, OBJECTS, STATES, ABILITIES, TEAMS = 0x1436F3DC8, 0x1436F3FC0, 40 * 0xBF, 6600, 40 * 0xF3, 40 * 0xA1
# Of the match before a frame, then of each of the two; the request is the one he got in that frame.
MATCH = {'facts': 24, 'ball': 704, 'path': 10608, 'pitch': 72, 'players': 22 * 56}
HIS = {'object': 15360, 'own': 1024, 'animation': 1024, 'abilities': 96, 'look': 76, 'trunk': 28, 'contact': 84, 'state': 104, 'legs': 640, 'request': 2400}
PRESS = 52
RECORD = sum(MATCH.values()) + 2 * sum(HIS.values())
PLAYER = open(os.path.join(os.environ['PES_PRIVATE'], 'gameplay/constant/constant_player.raw'), 'rb').read()
LIMITS, TACKLE, SLIDE, BLOCK, KEEPER = PLAYER[77104:77184], PLAYER[81120:81296], PLAYER[81088:81120], PLAYER[76864:76944], PLAYER[77664:77792]   # contact.o, tackle.o, sliding.o, block.o, gk.o
DUEL = open(os.path.join(os.environ['PES_PRIVATE'], 'gameplay/constant/constant_team.raw'), 'rb').read()[2384:2608]   # pairAnime.o
GOAL_KICK = PLAYER[77792:77824]   # goalKick.o
BONES = 9, 11, 13, 14   # chest, head, left shoulder, left upper arm
HEARD = b'heard by the user'.ljust(32, b' ')   # in place of a request: the command follows
OUT = struct.Struct('<3f6i35f2i2I3fI2i3f2i3f3i')   # as match_port's contact_follow writes it, for each of the two


def slide_begins(m, player: int, action: int) -> bytes:
    from move_check import into_a_frame
    m.checkpoint(), into_a_frame(m)   # the rule needs the surroundings of a running frame, which is then taken back
    unit, order = (m.synthetic(name, 4096) for name in ('unit', 'order'))
    for at in (unit, order): m.define(at, bytes(4096), 'made up', 'made up')
    m.write(unit + 4, struct.pack('<i', player)), m.write(unit + 56, struct.pack('<2Q', m.pointer(action + 2744 + 0x3008), action))
    done = m.call(0x140973570, unit, order)
    if not done.ok: sys.exit('no aim: ' + done.stop)
    keeps = struct.unpack('<i', m.read(order + 4 * 542, 4))[0] == 12
    aim = m.read(order + 4 * 556, 12) + struct.pack('<i', keeps)
    m.rewind()
    done = m.call(0x1406EEBB0, action, 11 + keeps, 94)
    if not done.ok: sys.exit('no start: ' + done.stop)
    return aim


def players_of(m, registry: int) -> bytes:
    return b''.join(m.read(m.pointer(registry + OBJECTS + 40 * i) + 1364, 48) + struct.pack('<2i', m.read(act + 1, 1)[0], *struct.unpack('<H', m.read(act + 24, 2)))
                    for i in range(22) for act in [m.pointer(registry + STATES + 40 * i)])


def record(exe: str, image: str, crt: str, one: str, two: str, output: str, *cases: str) -> None:
    from match_frames import MatchFrames, kick
    from player_follow import LOOK_KIND, LOOK_LAYER, ASKED, look_block
    m, both = MatchFrames(exe, image, crt), (int(one), int(two))
    actions = [m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) for p in both]
    known: dict = {}
    alone = cases[0][:5] == 'watch' and cases[-1][:5] != 'watch'   # the first controller steers the second player, and nobody the first
    requests: dict[int, bytes] = {}
    frames: list[list[bytes]] = []

    def state(p: int, a: int, registry: int) -> dict[str, bytes]:
        player, animated = m.pointer(PLAYERS + 8 * p), m.pointer(a + 2568)
        shape = m.pointer(m.pointer(m.pointer(m.pointer(player + 2040) + 8) + 16))
        look = look_block(m.read(player + ASKED, 60), m.read(player + LOOK_KIND, 1)[0], m.read(m.pointer(m.pointer(animated + 280) + LOOK_LAYER), 232))
        return {'object': m.read(a, HIS['object']), 'own': m.read(known[p], HIS['own']), 'animation': m.read(animated, 1020) + m.read(m.pointer(animated + 240) + 192, 4),
                'abilities': m.read(m.pointer(registry + ABILITIES + 40 * p) + 0x70, HIS['abilities']), 'look': look, 'trunk': m.read(shape + 60, 12) + m.read(shape + 84, 16),
                'contact': m.read(m.pointer(registry + OBJECTS + 40 * p) + 1552, HIS['contact']), 'state': m.read(m.pointer(registry + STATES + 40 * p), HIS['state']),
                'legs': b''.join(m.read(m.pointer(m.pointer(animated + 280) + leg), HIS['legs'] // 2) for leg in (240, 232))}   # HumanLegIk: left, right

    def begins(e) -> None:
        first = m.pointer(m.pointer(REGISTRY) + 384)
        if len(cases) > 1 and not alone and m.read(first + ENTRY, 1)[0]:     # a second user, made like the first, for the other team
            m.write(first + ENTRY, b'\0\1\1' + m.read(first + 3, 13) + b'\1' + m.read(first + 17, 15) + struct.pack('<I', both[1]) + m.read(first + 36, ENTRY - 36))
        for at, p in zip((first,), both[1:]) if alone else zip((first, first + ENTRY)[:len(cases) if cases[0][:5] != 'watch' else 0], both):
            if m.read(at + 32, 4) != struct.pack('<I', p): m.write(at + 32, struct.pack('<I', p))
        if known.get('done', True): return
        known['done'] = True
        registry = m.pointer(REGISTRY)
        shared = m.pointer(actions[0] + 2744 + 0x3008)
        others = players_of(m, registry)
        plans = [struct.unpack('<11i', m.read(m.pointer(registry + TEAMS + 40 * team) + 0xA2A0, 44)) for team in (0, 1)]
        covering = struct.pack('<2i', *(11 * team + plan.index(58) if 58 in plan else 255 for team, plan in enumerate(plans)))   # 0x140A62960
        match = {'facts': m.read(m.pointer(registry + 624) + 4504, 4) + m.read(m.pointer(shared + 224) + 1574552 + 16, 4) + m.read(m.pointer(shared + 224) + 1574552, 4) + m.read(m.pointer(shared + 24) + 155676, 4) + covering,
                 'ball': m.read(known['ball'], MATCH['ball']), 'path': m.read(m.pointer(registry + 64), MATCH['path']), 'pitch': m.read(m.pointer(registry + 10920), MATCH['pitch']), 'players': others}
        frames.append([match[k] for k in MATCH] + [state(p, a, registry) for p, a in zip(both, actions)])

    classes = {m.pointer(a + 3136 + 8 * k + 5416): p for p, a in zip(both, actions) for k in range(94)}
    def asked(e) -> None:
        if (p := classes.get(m.reg('rcx'))) is not None: requests.setdefault(p, m.read(m.pointer(m.reg('r8')), HIS['request']))
    for method in {m.pointer(m.pointer(c) + 32) for c in classes if c}: m.on(method, asked)
    slides: dict[int, bytes] = {}
    def slides_to(e) -> None:   # the request a sliding player gets says where to and whether with the ball
        if aim := slides.pop(m.reg('rdx'), None): m.write(m.reg('r8') + 60, aim[:12]), m.write(m.reg('r8') + 1880, aim[12:])
    m.on(0x140789A70, slides_to)
    m.on(0x1404294C0, begins)
    m.on(0x140871DA0, lambda e: known.update(ball=m.reg('rcx')))
    def put_at(a: int, x: float, z: float) -> None:   # his place, with the step of the last frame; the body has its own copy
        old = struct.unpack('<6f', m.read(a + 8, 24))
        m.write(a + 8, struct.pack('<6f', x, 0, z, x + old[3] - old[0], 0, z + old[5] - old[2]))
        m.write(m.pointer(m.pointer(a + 2568) + 0x188) + 0xD0, struct.pack('<3f', x, 0, z))

    shot: list[bytes] = []
    def shoots(e) -> None:   # where the touches of a frame are worked out, before the ball's new way is
        if not shot: return
        ball = m.pointer(m.reg('rcx') + 32)
        m.write(ball + 100, shot.pop()), m.write(ball + 660, bytes([m.read(ball + 660, 1)[0] | 1]))
    m.on(0x140425010, shoots)
    m.mu.ctl_flush_tb()
    m.frame()   # to learn where the ball is
    for p, a in zip(both, actions): known[p] = m.call(0x1406D9010, a + 3136, 4).rax
    m.rewind()
    with gzip.open(output, 'wb', 4) as out:
        for now in zip(*([part.split('*')[0] for part in case.split(',') for _ in range(int(part.split('*')[1]))] for case in cases)):
            for user, one in enumerate(now):
                if one[:6] == 'place:': put_at(actions[user], *map(float, one.split(':')[1:])); continue
                if one[:5] == 'ball:': shot.append(struct.pack('<6f', *map(float, one.split(':')[1:]))); continue
                kind, degrees, strength = one.split(':')
                seat = 0 if alone else user
                if degrees[:2] == 'at':
                    here, there = (struct.unpack('<3f', m.read(m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) + 8, 12)) for p in (both[user], int(degrees[2:])))
                    degrees = math.degrees(math.atan2(there[0] - here[0], there[2] - here[2])) % 360
                if kind == 'slide': slides[actions[user]] = slide_begins(m, both[user], actions[user]); continue
                if kind in ('press', 'press_fast'): m.messages[seat] = struct.pack('<4BI8x', 4, 0, 0, 0, round(float(degrees)) % 360 | int(strength) << 9 | (kind == 'press_fast') << 16); continue
                if kind in NAMED: m.messages[seat] = kick(int(kind), both[user], round(float(degrees)) % 360, 0)   # he answers only when it names him
                elif kind[:1] == '5': m.messages[seat] = kick(int(kind, 16), both[user], round(float(degrees)) % 360, int(strength) / 127)
                elif kind not in ('none', 'watch'): m.messages[seat] = struct.pack('<4BI8x', int(kind, 16), 0, 0, 0, round(float(degrees)) % 360 | int(strength) << 9)
            known['done'] = False
            requests.clear()
            if (end := m.frame()) != 'returned': sys.exit('the original stopped: ' + end)
            *match, first, second = frames.pop()
            for p, his, asks in zip(both, (first, second), (*now, '')):
                his['request'] = requests.get(p, bytes(HIS['request']))
                if asks[:5] == 'slide': his['request'] = his['request'][:4] + struct.pack('<i', his['object'][2761]) + his['request'][8:]   # nobody asked for it
            out.write(b''.join(match) + b''.join(his[k] for his in (first, second) for k in HIS))


def board(exe: str, image: str, crt: str, output: str) -> None:
    from match_frames import MatchFrames
    m, first = MatchFrames(exe, image, crt), {}
    def begins(_) -> None:
        registry = m.pointer(REGISTRY)
        first.setdefault('key', hashlib.sha1(players_of(m, registry)).hexdigest())
    def fills(_) -> None:
        about = m.reg('rcx')
        lists = m.pointer(about + 1288)
        registry = m.pointer(REGISTRY)
        abilities = [m.pointer(registry + ABILITIES + 40 * p) + 0x70 for p in range(22)]
        height = lambda p: 180 * struct.unpack('<f', m.read(m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) + 15128, 4))[0]
        builds = [x for p, at in enumerate(abilities) for x in (m.read(at + 40, 1)[0], m.read(at + 44, 1)[0], height(p))]
        teams = [m.pointer(registry + 40 * (161 + team)) for team in (0, 1)]
        levels = [0 if m.read(at + 41628, 1)[0] else struct.unpack('<i', m.read(at + 41620, 4))[0] for at in teams]   # of the computer, 0 for a person
        first.setdefault('kept', {'counter': m.read(about + 16, 1)[0], 'values': kept_values(m, lists), 'builds': builds, 'help': m.read(m.pointer(registry + 384) + 107, 1)[0], 'levels': levels})   # with passes, of the first user
    m.on(0x1404294C0, begins), m.on(0x140457070, fills)
    m.mu.ctl_flush_tb()
    if (end := m.frame()) != 'returned': sys.exit('the original stopped: ' + end)
    known = json.load(open(output)) if os.path.exists(output) else {}
    known[first['key']] = first['kept'] | {'state': os.path.basename(image)}
    json.dump(known, open(output, 'w'))


def drawn_between(before: int, after: int) -> int:   # match_random.cpp
    for n in range(1000):
        if before == after: return n
        before = (before * 0xD2DD4D1D + 0x4513) & 0x7FFFFFFF
    return -1


def told(case: str, start: int) -> bytes:
    out = []
    for part in case.split(',') if case else []:
        what, frames = part.split('*')
        kind, degrees, strength = what.split(':')
        kicks = kind[:1] == '5'
        out += [struct.pack('<5i', 0 if kind in ('none', 'watch') else int(kind, 16), round(float(degrees)) % 360, 0 if kicks else int(strength), int(strength) if kicks else 0, 0)] * int(frames)
    return b''.join(out[start:])


def bones(exe: str, image: str, crt: str, output: str) -> None:
    from match_frames import MatchFrames
    m = MatchFrames(exe, image, crt)
    poses = [m.pointer(m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) + 2568) for p in range(22)]
    rest = [m.pointer(m.pointer(pose + 392) + 240) for pose in poses]   # each bone's turn and place at rest, 32 bytes
    json.dump([[math.hypot(*struct.unpack('<3f', m.read(at + 32 * bone + 16, 12))) for bone in BONES] for at in rest], open(output, 'w'))


def bones_of(path: str | None, both: list) -> bytes:
    path = path or os.path.join(os.environ['PES_PRIVATE'], 'me/port-c/bones.json')
    known = json.load(open(path)) if os.path.exists(path) else None
    return b''.join(struct.pack('<4f', *known[p]) for p in both) if known else b''


def kept_at_first(path: str | None, frames: list, before: int) -> bytes:   # and what happened in the first frames, which the port only remembers
    path = path or os.path.join(os.environ['PES_PRIVATE'], 'me/port-c/boards.json')
    known = json.load(open(path)).get(hashlib.sha1(frames[0][0]['players']).hexdigest()) if frames and os.path.exists(path) else None
    if not known: return b''
    counted = known['counter'] if before else (known['counter'] - 1) % 5   # the port counts the first frame itself
    return struct.pack('<i180f66f3i', counted, *known['values'], *known.get('builds', (0, 0, 180) * 22), known.get('help', 0), *known.get('levels', (0, 0))) + b''.join(b''.join(f[0].values()) for f in frames[:before])


def live(prefix: str, one: str, two: str, first: str, last: str, output: str) -> None:
    import recording
    from player_follow import ASKED, look_block
    both, before, looked, near, count, board, start = (int(one), int(two)), None, None, b'', 0, None, 0
    with gzip.open(output + '.gz', 'wb', 4) as out, gzip.open(output + '.others.gz', 'wb', 1) as rest, gzip.open(output + '.told.gz', 'wb', 1) as told_file:
        for f in recording.frames(prefix):
            if f.number > int(last): break
            if 'follow.distances' not in f.layout: before = None; continue
            g, before = before, f if f.stable else None
            since, joined = looked, g is not None and g.number + 1 == f.number
            if not joined: looked = None                                       # when it last looked at the ball is not recorded
            if f['follow.distances'][7728:7904] != near:
                near, looked = f['follow.distances'][7728:7904], f.number if joined else None
                if board and board['counter'] is None:                         # by the next time: every fifth frame, more often for a fast ball that nobody has (kept_distances.cpp)
                    quicker = 0 if number(f['follow%d.owner' % both[0]], 0) <= 21 else int(math.hypot(*struct.unpack_from('<3f', f['follow.path'], 10568)) * 3.6) // 15
                    board['counter'] = 5 - quicker - (f.number - start)
            if f.number < int(first): continue
            if not g or g.number + 1 != f.number: sys.exit(f'frame {f.number - 1} is missing or was read while it changed')
            cursors, pad = f['follow.cursors'], f['pad']
            mine = [i for i in range(24) if number(cursors, ENTRY * i + 32, 'I') == both[0]]
            if not mine: print(f'frame {f.number}: the user has another player'); break
            heard = pad[4 + 180 * mine[0]:][:16]
            covering = struct.pack('<2i', *(11 * team + plan.index(58) if 58 in (plan := struct.unpack_from('<11i', g['follow.team%d' % team], 32)) else 255 for team in (0, 1)))
            shown = b''.join(g['follow.shown%d' % i] + struct.pack('<2i', g['follow.doing%d' % i][1], *struct.unpack_from('<H', g['follow.doing%d' % i], 24)) for i in range(22))
            match = {'facts': g['info.state'][64:68] + g['follow.touched'][16:20] + g['follow.touched'][:4] + g['follow%d.owner' % both[0]] + covering, 'ball': g['ball.object'], 'path': g['follow.path'], 'pitch': g['follow.pitch'], 'players': shown}
            assert all(len(match[k]) == n for k, n in MATCH.items())
            out.write(b''.join(match.values()))
            for p in (*both, *others(both)):
                g_ = lambda part: g['follow%d.%s' % (p, part)]
                his = {'object': g_('object'), 'own': g_('own'), 'animation': g_('animation') + g_('size'), 'abilities': g_('abilities'), 'look': look_block(g['player%d.body' % p][ASKED - recording.BODY:][:60], g_('lookkind')[0], g_('look')),
                       'trunk': g_('trunk')[:12] + g_('trunk')[24:40], 'contact': g_('contact'), 'state': g_('state'), 'legs': g_('left') + g_('right'), 'request': (HEARD + heard if p == both[0] else b'').ljust(HIS['request'], b'\0')}
                assert all(len(his[k]) == n for k, n in HIS.items())
                if p in both: out.write(b''.join(his.values()))
                else: rest.write(b''.join(x for name, x in his.items() if name != 'request'))
            if 'follow.data0' in g.layout: told_file.write(told_all(g))
            if not count:
                kept = g['follow.distances']
                listed = lambda at: [near_.get(p, 1e6) for near_ in [dict(struct.iter_unpack('<if', kept[at - 141532:][:176]))] for p in range(22)]
                floats = lambda at, n=22: list(struct.unpack_from(f'<{n}f', kept, at - 141532))
                values = listed(149260) + floats(149460) + [x for n, at in enumerate((141548, 142036)) for x in listed(at) + listed(at + 200) + floats(at + 400) + floats(141532 + 8 * n, 2)]
                builds = [x for p in range(22) for x in (g['follow%d.abilities' % p][40], g['follow%d.abilities' % p][44], 180 * number(g['follow%d.object' % p], 15128, 'f'))]
                levels = [0 if team[28] else number(team, 20) for team in (g['follow.team0'], g['follow.team1'])]
                key, start, board = hashlib.sha1(shown).hexdigest(), g.number, {'counter': None if since is None else g.number - since, 'values': values, 'builds': builds, 'help': g['follow.cursors'][107], 'levels': levels}
                json.dump([[math.hypot(*struct.unpack_from('<3f', g['follow%d.bones' % p], 32 * bone + 16)) for bone in BONES] for p in range(22)], open(output + '.bones.json', 'w'))
            count += 1
    if board: json.dump({key: board}, open(output + '.boards.json', 'w'))
    print(count, 'frames')


def told_all(g) -> bytes:   # what each of the 22 is up to: work, pace, where to, where he means to meet the ball; who had the ball and who touched it last, the newest first
    whole = lambda data, at, kind: struct.unpack_from('<' + kind, data, at)
    person = lambda team, his: 11 * team + his if team in (0, 1) and 0 <= his < 11 else 255
    out = b''
    for p in range(22):
        d = g['follow.data%d' % p]
        kmh = whole(d, 1020 + 16 * d[264], 'f')[0] if d[1012] else 0.0
        out += struct.pack('<2i3f', whole(d, 1488, 'i')[0], sum(kmh > v for v in (0.05, 8, 13.5, 22)), *whole(d, 24 + 12 * (d[4] - 1) if d[4] else 8, '3f')) + g['follow.acts%d' % p][100:112]
    log = g['follow.log']
    for first, many, size in ((6408, 5, 800), (0, 8, 800)):
        count, newest = whole(log, first + 6400, '2i')
        for n in range(many):
            at = first + size * ((newest - n) % 8)
            if n >= count: out += struct.pack('<3i', 255, 0, 0)
            elif first: out += struct.pack('<3i', person(*whole(log, at + 28, '2i')), *whole(log, at + 20, 'i'), *whole(log, at + 8, 'i'))
            else: out += struct.pack('<3i', person(*whole(log, at + 24, '2i')), *whole(log, at + 36, 'i'), *whole(log, at + 20, 'i'))
    return out


def others(both) -> list: return [p for p in range(22) if p not in both]


def the_others(path: str, both: list, bones: str, start: int, count: int) -> bytes:   # who neither plays nor is compared: all that is recorded of them
    size = 20 * sum(n for name, n in HIS.items() if name != 'request')
    if not os.path.exists(path[:-3] + '.others.gz'): return b''
    with gzip.open(path[:-3] + '.others.gz', 'rb') as f: f.seek(start * size); frames = f.read(count * size)
    assert len(frames) == count * size
    return bones_of(bones, others(both)) + frames


def orders_of_all(path: str, start: int, count: int) -> bytes:   # told_all() of these frames, nothing for a recording without
    size, name = 22 * 32 + 13 * 12, path[:-3] + '.told.gz'
    if not os.path.exists(name): return b''
    with gzip.open(name, 'rb') as f: f.seek(start * size); frames = f.read(count * size)
    assert len(frames) in (0, count * size)
    return frames


def heard_by(frames: list) -> bytes:   # the user's commands of a live recording, as match_port's contact_follow takes them
    out = []
    for f in frames:
        message = f[1]['request'][len(HEARD):]
        kind, word = message[0] & 0x7F, number(message, 4, 'I')
        if message[0] >= 0xF8: kind = 0
        kicks = kind >= 0x50
        out.append(struct.pack('<5i', kind, word & (0xFFFF if kicks else 0x1FF), *((word >> 16 & 0xFF, word >> 24, message[8]) if kicks else (word >> 9 & 0x7F, 0, message[6] if kind == 4 else word >> 25 & 1 if kind == 0x4A else 0))))   # with a press: the button to sprint; the second stick: just pushed
    return b''.join(out)


def number(data: bytes, at: int, kind: str = 'i'): return struct.unpack_from('<' + kind, data, at)[0]


def compare(library: str, path: str, *options: str) -> None:
    more, heard_live, options = 'more' in options, 'heard' in options, [x for x in options if '=' in x]
    from ball_follow import first_call
    from dribble_check import CONSTANTS, DRIBBLE
    from player_follow import FEINT, GAUGE, GESTURES, stands_to_ball
    from port_check import CROSS_SECTION, LOFT_SECTION, PASS_SECTION, PENALTY_SECTION, SHOT_SECTION, THROUGH_SECTION, THROW_SECTION
    from trap_check import TRAP
    choice = dict(x.split('=', 1) for x in options)
    if heard_live: choice = {'recorded': '2', 'users': '1', 'kept': path[:-3] + '.boards.json', 'bones': path[:-3] + '.bones.json'} | choice
    data = gzip.open(path, 'rb').read()
    frames = []
    for at in range(0, len(data) - RECORD + 1, RECORD):
        parts = []
        for sizes in (MATCH, HIS, HIS):
            parts.append(one := {})
            for name, size in sizes.items(): one[name], at = data[at:at + size], at + size
        frames.append(parts)
    start = int(choice.get('from', 10))
    lead = min(start, int(choice.get('lead', 60 if heard_live else 0)))   # frames before it in which the port only looks on
    run = frames[start - lead:start + int(choice.get('frames', len(frames))) + 1]
    place = lambda f, who: struct.unpack_from('<3f', f[who]['object'], 8)
    both = [next(p for p in range(22) if f[0]['players'][56 * p + 8:56 * p + 20] == struct.pack('<3f', *place(f, who))) for f in (run[0],) for who in (1, 2)]
    kind, played = map(int, choice.get('restart', '0:0').split(':'))   # not in the recordings
    sections = PASS_SECTION, LOFT_SECTION, CROSS_SECTION, THROUGH_SECTION, SHOT_SECTION, PENALTY_SECTION, THROW_SECTION
    ball_section = bytes(first_call(os.path.join(os.environ['PES_PRIVATE'], 'me/follow/squads.bin'))[0])
    blocks = [b''.join(b''.join(f[0].values()) for f in run[:-1]), *(b''.join(b''.join(f[who].values()) for f in run) for who in (1, 2)), struct.pack('<10i', *both, own := choice.get('ball') == 'own', ('', 'own', 'fast', 'save').index(choice.get('press', '')), int(choice.get('recorded', 0)), kind, played - start + lead, int(choice.get('users', 2)), lead, choice.get('receiver') == 'given'), bytes(2 * OUT.size * (len(run) - 1)),
              ball_section, CONSTANTS, DRIBBLE, b''.join(struct.pack('<I', len(x)) + x for x in sections), GAUGE, TRAP, FEINT, GESTURES, LIMITS, TACKLE, DUEL, SLIDE, BLOCK, KEEPER, GOAL_KICK, heard_by(run[:-1]) if heard_live else told(choice.get('told', ''), start), kept_at_first(choice.get('kept'), frames, start - lead), bones_of(choice.get('bones'), both), the_others(path, both, choice.get('bones'), start - lead, len(run)) if heard_live else b'', orders_of_all(path, start - lead, len(run)) if heard_live else b'']
    class Block(ctypes.Structure): _fields_ = [('data', ctypes.c_void_p), ('size', ctypes.c_size_t)]
    lib = ctypes.CDLL(os.path.abspath(library))
    lib.match_port_call.restype = ctypes.c_char_p
    memory = [ctypes.create_string_buffer(x, len(x)) for x in blocks]
    if wrong := lib.match_port_call(b'contact_follow', (Block * len(memory))(*(Block(ctypes.addressof(p), len(p)) for p in memory)), len(memory)): sys.exit(wrong.decode())
    print('players', *both, 'from', start)
    run = run[lead:]
    orders: list = []
    keeps_goal = both[0] in (0, 11)   # in the recordings
    heard: list = []   # with told=: frame, order of the original and the port, how far the targets are apart
    stands: dict[int, list] = {p: [] for p in both}
    draws = {p: [(number(run[0][who]['object'], GENERATOR, 'I'),) * 2] for p, who in zip(both, (1, 2))}   # his random numbers, the original's and the port's
    for n, f in enumerate(run[1:]):
        for k, who in enumerate((1, 2)):
            x, z, facing, action, step, clip, mirrored, pushed, other, depth, sx, sz, cx, cy, cz, seconds, speed, *hands, arm, arm_clip, through, takes, bx, by, bz, drawn = (row := OUT.unpack_from(memory[4], (2 * (n + lead) + k) * OUT.size))[:-13]
            asked = row[-13:-3]          # what he was to do and where the ball is played next
            his, record = f[who]['object'], f[who]['contact']
            stands[both[k]].append((stands_to_ball(his), [through, takes]))
            draws[both[k]].append((number(his, GENERATOR, 'I'), drawn))
            at, trunk, shift = place(f, who), struct.unpack_from('<3f', f[who]['trunk']), struct.unpack_from('<3f', record, 60)
            off = [100 * math.dist([a - b for a, b in zip(hands[3 * h:3 * h + 3], (x, 0, z))], [a - b for a, b in zip(struct.unpack_from('<3f', his, joint), (at[0], 0, at[2]))]) for h, joint in enumerate((2932, 2944, 2968, 2956, 2872, 2884, 2896, 2908, 2920))]   # beside the difference of the place
            theirs = (his[2761], number(his, 9308, 'b'), number(his, 2784, 'h'), his[9330])
            if choice.get('press') and asked[0] == PRESS and number(sent := run[n][who]['request'], 0, 'i') == PRESS:
                orders.append([both[k], n, *((number(sent, 32, 'f') - asked[2], number(sent, 40, 'f') - asked[4]), (number(sent, 4, 'i'), number(sent, 92, 'i'), number(sent, 88, 'i')), (asked[1], *asked[5:7]))])
            if choice.get('told') and k == 0 and (not keeps_goal or struct.unpack_from('<2i', run[n][0]['facts'], 8) == (8, both[0])):
                sent, sends = run[n][who]['request'], number(run[n][who]['request'], 4) in (65, 66, 68)
                theirs_asked = [number(sent, x) for x in (0, 4, 92)] + ([] if sends or not keeps_goal else [number(sent, 88)])
                heard.append((n, theirs_asked, [asked[0], asked[1], asked[5]] + ([] if sends or not keeps_goal else [asked[6]]), 100 * math.dist(struct.unpack_from('<3f', sent, 1560 if sends else 32)[::2], asked[2:5][::2])))
            if own and k == 0 and row[-3:] != struct.unpack_from('<3i', f[0]['facts'], 4): print(f'{n:4d} last touch (frame, kind) and owner: original', *struct.unpack_from('<3i', f[0]['facts'], 4), 'port', *row[-3:])
            if own and k == 0:
                balls = [struct.unpack_from('<3f', g[0]['ball'], 100) for g in (f, run[n])]
                print(f'{n:4d} ball off {100 * math.dist((bx, by, bz), balls[0]):6.1f} cm, original {balls[0][0]:.5f} {balls[0][1]:.5f} {balls[0][2]:.5f} at {54 * math.dist(*balls):.1f} m/s, port {bx:.5f} {by:.5f} {bz:.5f}')
            if n % int(choice.get('lines', 1)) == 0 or theirs[0] != action:
                print(f'{n:4d} p{both[k]:<2d} off {100 * math.dist((x, z), (at[0], at[2])):6.1f} cm {abs((facing - number(his, 32, "f") + 180) % 360 - 180):6.1f} deg trunk {100 * math.dist((cx, cy, cz), trunk):5.1f} | original {theirs[0]:2d}/{theirs[1]} {theirs[2]:4d}{"m" * theirs[3]:1s}'
                      f' contact {record[81]} {number(record, 0, "h") if record[81] else -1:3d} {number(record, 44, "f") if record[81] else 0:.3f} {100 * shift[0] * record[81]:5.1f} {100 * shift[2] * record[81]:5.1f} | port {action:2d}/{step} {clip:4d}{"m" * mirrored:1s} contact {pushed} {other if pushed else -1:3d} {depth * pushed:.3f} {100 * sx * pushed:5.1f} {100 * sz * pushed:5.1f} | arm {his[10215]:2d} {number(his, 10212, "h"):4d} port {arm:2d} {arm_clip:4d} feet off {off[7]:.1f} {off[8]:.1f} belly, chest, head {off[4]:.1f} {off[2]:.1f} {off[3]:.1f} hands off {off[0]:5.1f} {off[1]:5.1f}' + (f' | faces {number(his, 32, "f"):.2f} port {facing:.2f}, at {at[0]:.4f} {at[2]:.4f} port {x:.4f} {z:.4f}, clip {next((number(his, 860 + 20 * row, "f") for row in range(min(number(his, 1056), 10)) if number(his, 852 + 20 * row) == theirs[2]), 0):.4f} s at {number(his, 9320, "f"):.4f} port {seconds:.4f} at {speed:.4f}' if more else ''))

    if choice.get('told'):
        print(f'told: {sum(a == b for _, a, b, _ in heard)} of {len(heard)} orders with the same work, action, pace and style, the target or aim of these off by at most',
              f'{max([off for _, a, b, off in heard if a == b], default=0):.1f} cm;', *(f'{n}: {a} port {b}' for n, a, b, _ in heard if a != b))
        if 'more' in options or more: print(*(f'{n}: {off:.1f}' for n, a, b, off in heard if a == b and off > 1))
    if orders:
        print(f'pressing: {sum(x[3] == x[4] for x in orders)} of {len(orders)} orders with the same action, pace and style, target off by at most {100 * max(math.hypot(*x[2]) for x in orders):.1f} cm;',
              *(f'{n}: {100 * math.hypot(*off):.0f} cm {a} port {b}' for _, n, off, a, b in orders if a != b or math.hypot(*off) > 0.05))
    for p, rows in draws.items():
        taken = [[drawn_between(a, b) for a, b in zip(rows[n], rows[n + 1])] for n in range(len(rows) - 1)]
        print(f'p{p} random numbers: {sum(a == b for a, b in taken)} of {len(taken)} frames take as many;', *(f'{n}: {a} port {b}' for n, (a, b) in enumerate(taken) if a != b))
    for p, rows in stands.items():
        print(f'p{p} parts to the ball: {sum(a == b for a, b in rows)} of {len(rows)} frames alike;', *(f'{n}: {a[0]:x}/{a[1]:x} port {b[0]:x}/{b[1]:x}' for n, (a, b) in enumerate(rows) if a != b and (n == 0 or rows[n - 1] != (a, b))))


if __name__ == '__main__':
    if len(sys.argv) < 4: sys.exit(__doc__)
    {'record': record, 'board': board, 'bones': bones, 'live': live, 'compare': compare}[sys.argv[1]](*sys.argv[2:])
