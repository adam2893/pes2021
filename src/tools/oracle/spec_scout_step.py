#!/usr/bin/env python3
"""Spec: the scouts' daily search ScoutComponent_Step (0x140F1E410) under emulation vs production scout::scout_step (oracle_prod scoutstep),
on probe 66f's three captured steps with edited inputs.

The captures show only the search that fills a record (mode byte 0) and one find of a named player (mode byte 1, grade 6). The edits reach the
rest: mode byte 1 on every record, grades 7 and 8 and the refusal without a grade (the players' development phase cleared), the
preference filter 0x140F1CB00 both ways (the user club's preferred nations +0x64C, league classes +0x66C and league slots +0x678), kept
first-tier players, several results before the choice (record slots emptied), and every record kind and record mode.

Compared after the step: the generator, the three records, the tracked table's refs, the entries appended to the component's list, the date
EditData +0x1674D94 (transfer talks open again tomorrow) and the manager's message 0x0B, which the port posts exactly when it sets that date.
In mode byte 0 the grade word of a result is a stack leftover and is left out.

Substitutions: the club plan is the captured one of the same step; the tracked table is rebuilt from the log's lookups (all found players;
its order is not read); the component's list at +0xA68, past the captured part, starts empty.

--rare aims at what random edits seldom reach: grade 8 (mode byte 1, no development phases or skill bits, record mode 3: a player of four or more positions)
and the empty search of mode byte 0 that writes +0x1674D94 (every player in development phase 1, empty record slots, the message not yet sent).

usage: spec_scout_step.py <exe> <oracle_prod> <probe66f out dir> [--cases N] [--seed S] [--rare] [--step N]
"""
from __future__ import annotations

import collections
import os
import random
import re
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

STEP, RNG_GLOBAL, PLAN_GET, PLAN_COPY, VALUES_DESCENDING = 0x140F1E410, 0x1437066A8, 0x140EE1920, 0x140EE1040, 0x14152CB10
PLAYER_SIZE, PLAYER_COUNT, SKILLS = 0x17C, 0xD0BCE8, 0x24  # SKILLS: the two words of single skill bits
TEAMS, TEAM_SIZE, TEAM_COUNT = 0xADF4BC, 0x690, 0xD0BCEC
CLUB_NATIONS, CLUB_CLASSES, CLUB_LEAGUES, NOTHING_SET = 0x64C, 0x66C, 0x678, 0x14351AE28
RECORD, TRACKED, BLOCK = 0x1E4, 0x5AC, 0x92C
WAKE_DATE, UNTOUCHED = 0x1674D94, 0x0101012C
STORE = 0x1798AB0 + 0x80A98  # the manager's messages: id at +0, 0xFF free
RATINGS = 0xE8  # component: pointer to the user club's best rating per position (13), overall and mean (ScoutComponent_UpdateRatings 0x140F1D080)
NO_REF = struct.pack('<HHI', 0xFFFF, 0, 0)
FREE_ENTRY = NO_REF + struct.pack('<IIII', 0xD, 0, 0xFFFF, 0xFFFFFFFF) + bytes(4)


def u32(b: bytes, o: int) -> int: return struct.unpack_from('<I', b, o)[0]


def qsort_values(e: Emu):
    """qsort of 4-byte values in descending order; equal values cannot be told apart. Any other use stops the run."""
    base, n, size, cmp = e.reg('rcx'), e.reg('rdx'), e.reg('r8'), e.reg('r9')
    if cmp != VALUES_DESCENDING or size != 4: return False
    e.write(base, struct.pack('<%di' % n, *sorted(struct.unpack('<%di' % n, e.read(base, 4 * n)), reverse=True)))
    return None


def powf_square(e: Emu):
    """powf(x, 2) only; x * x is exact in double, so one rounding to float is the correct result."""
    from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1
    x, y = (struct.unpack('<f', struct.pack('<I', e.mu.reg_read(r) & 0xFFFFFFFF))[0] for r in (UC_X86_REG_XMM0, UC_X86_REG_XMM1))
    if y != 2.0: return False
    e.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', x * x))[0])
    return None


def parse_log(path: str) -> dict[int, dict]:
    steps: dict[int, dict] = collections.defaultdict(lambda: {'tracked': set()})
    for line in open(path, errors='replace').read().replace('\r', '').split('\n'):
        if m := re.match(r'PLAN n=(\d+) k=\d+ src=(\w+) A=(\w+)\.\.(\w+) B=(\w+)\.\.(\w+)', line): steps[int(m[1])].setdefault('plan', [int(x, 16) for x in m.groups()[1:]])
        elif m := re.match(r'B66F Step_entry n=(\d+) idx=(\d+) mode=(\d+) date=(\w+) comp=(\w+) recs=(\w+)', line):
            steps[int(m[1])].update(comp=int(m[5], 16), recs=int(m[6], 16))
        elif m := re.match(r'C8 n=(\d+) ref=(\w+) al=1', line): steps[int(m[1])]['tracked'].add(int(m[2], 16))
    return dict(steps)


class Driver:
    def __init__(self, path: str, exe: str):
        self.p = subprocess.Popen([path, 'scoutstep', exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(self, line: str) -> None: self.p.stdin.write(line + '\n')

    def step(self, line: str) -> dict:
        self.send(line); self.p.stdin.flush()
        out = collections.defaultdict(list)
        while (row := self.p.stdout.readline().split()) != ['end']:
            if not row: raise RuntimeError('the driver ended')
            out[row[0]].append(row[1:])
        return out


def main() -> None:
    exe, driver, folder = sys.argv[1:4]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    d = Driver(driver, exe)
    log = parse_log(os.path.join(folder, 'run66f.log'))
    seen, bad, total = collections.Counter(), 0, 0
    for n in sorted(log):
        if n != opt('--step', n): continue
        rnd = random.Random('%d %d' % (opt('--seed', 1), n))
        s = log[n]
        f = lambda kind: open(os.path.join(folder, '%s66f_%d.bin' % (kind, n)), 'rb').read()
        raw, plan, entries = f('edit'), f('plan'), f('vecA')
        table = b''.join(struct.pack('<Q', r) + FREE_ENTRY[8:] for r in sorted(s['tracked']))
        block0 = f('recs') + table + FREE_ENTRY * (32 - len(s['tracked']))
        assert len(block0) == BLOCK
        path = os.path.join(folder, 'edit66f_%d.bin' % n)
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        e.import_handlers['qsort'], e.import_handlers['powf'] = qsort_values, powf_square
        base = map_editdata(e, Capture('probe 66f step %d' % n, path, 0x7FF4DA380010, 'any address: the code reaches EditData through the owner'), raw)
        define_mode_manager(e); define_static_globals(e)
        comp0 = f('comp') + bytes(0x40)
        e.load('scout component', s['comp'], comp0)
        e.load('scout records', s['recs'], block0)
        src, a0, _, b0, _ = s['plan']
        e.load('club plan header', src, plan); e.load('club plan entries', a0, entries); e.load('club plan order', b0, f('vecB'))
        gen = e.synthetic('generator', 16)
        e.define(gen, bytes(16), 'generator words', 'set before every call')
        e.define(RNG_GLOBAL, struct.pack('<Q', gen), 'generator pointer', 'Random_Xorshift128_Next reads it')

        def plan_copy(em):  # ComAgent's plan of the user club: a tail jump into the copy
            from unicorn.x86_const import UC_X86_REG_RIP
            em.reg('rdx', src); em.mu.reg_write(UC_X86_REG_RIP, PLAN_COPY)
        e.on(PLAN_GET, plan_copy)
        arg = e.alloc(0x20)
        nothing = e.read(NOTHING_SET, 4)

        club = next(TEAMS + TEAM_SIZE * i for i in range(u32(raw, TEAM_COUNT)) if u32(raw, TEAMS + TEAM_SIZE * i) == u32(plan, 0))  # the user's
        players = u32(raw, PLAYER_COUNT)
        nations = collections.Counter(struct.unpack_from('<H', raw, i * PLAYER_SIZE + 0x144)[0] for i in range(players)).most_common(12)
        d.send('load ' + path); d.send('plan %s %s' % (plan.hex(), entries.hex()))
        table_at = struct.unpack_from('<Q', comp0, RATINGS)[0]
        e.define(table_at, bytes(60), 'the club\'s ratings', 'not captured: random values before every call')

        def put(at: int, data: bytes) -> None:
            e.write(base + at, data); d.send('patch %x %s' % (at, data.hex()))

        phases, taste = 'captured', 'captured'
        rare, cases = '--rare' in sys.argv, opt('--cases', 60)
        for case in range(cases):
            if case % 6 == 0 or rare and case == cases // 2:  # a new world: development phases and the club's preferences
                want = ('cleared' if case < cases // 2 else 'nobody') if rare else rnd.choice(('captured', 'cleared', 'half'))
                if want != phases or want == 'half':
                    phases = want
                    for i in range(players):
                        b = raw[i * PLAYER_SIZE + 0x150]
                        v = 1 if want == 'nobody' else b if want == 'captured' or want == 'half' and rnd.random() < 0.5 else 0
                        if e.read(base + i * PLAYER_SIZE + 0x150, 1)[0] != v: put(i * PLAYER_SIZE + 0x150, bytes([v]))
                        if rare and want == 'cleared': put(i * PLAYER_SIZE + SKILLS, bytes(8))
                taste = rnd.choice(('captured', 'anyone', 'nations', 'classes'))
                own = raw[club + CLUB_NATIONS:club + CLUB_LEAGUES + 12]
                edited = bytearray(own)
                if taste != 'captured':
                    edited[0:6] = struct.pack('<3h', -1, -1, -1)
                    edited[CLUB_CLASSES - CLUB_NATIONS:] = nothing * 3 + struct.pack('<3I', *[0xFFFFFFFF] * 3)
                if taste == 'nations': edited[0:6] = struct.pack('<3H', *[x for x, _ in rnd.sample(nations, 3)])
                if taste == 'classes': edited[CLUB_CLASSES - CLUB_NATIONS:CLUB_LEAGUES - CLUB_NATIONS] = struct.pack('<3I', *rnd.sample(range(0x40, 0x60), 3))
                put(club + CLUB_NATIONS, bytes(edited))
            block = bytearray(block0)
            record, mode = rnd.randrange(3), rnd.choice((0, 1, 1, 1))
            if rnd.random() < 0.7:
                for r in range(3):
                    for k in range(16): block[r * RECORD + 0x20 + k * 0x1C:r * RECORD + 0x20 + (k + 1) * 0x1C] = FREE_ENTRY
            if rnd.random() < 0.7: block[TRACKED:] = FREE_ENTRY * 32
            at = record * RECORD
            if mode or rnd.random() < 0.5: block[at:at + 8] = NO_REF
            if rnd.random() < 0.6:  # position, kind, limits, record mode
                kind = rnd.randrange(6)
                struct.pack_into('<4I', block, at + 0xC, 13 if rnd.random() < 0.6 or kind == 1 else rnd.randrange(13), kind, u32(block, at + 0x14) & 0xFF | rnd.randrange(8) << 8, rnd.randrange(6))
            if rare and phases == 'cleared':
                mode = 1; block[at:at + 8] = NO_REF; struct.pack_into('<I', block, at + 0x18, 3)
            elif rare:
                mode = 0
                for k in range(16): block[at + 0x20 + k * 0x1C:at + 0x20 + (k + 1) * 0x1C] = FREE_ENTRY
                struct.pack_into('<I', block, at + 0x14, u32(block, at + 0x14) & ~0x400)
            words = [rnd.randrange(1, 1 << 32) for _ in range(4)]
            ratings = [rnd.randrange(55, 90) for _ in range(15)]
            e.write(table_at, struct.pack('<15I', *ratings)); d.send('ratings ' + ' '.join(map(str, ratings)))
            d.send('block ' + bytes(block).hex())
            e.write(s['recs'], bytes(block)); e.write(s['comp'], comp0); e.write(gen, struct.pack('<4I', *words))
            e.write(arg, struct.pack('<4I', record, 0, mode, 0)); e.write(base + WAKE_DATE, struct.pack('<I', UNTOUCHED)); e.write(base + STORE, struct.pack('<I', 0xFF))
            c = e.call(STEP, s['comp'], arg, arg + 8, max_insns=600_000_000)
            what = 'step %d case %d record %d mode %d phases %s preference %s kind %d record mode %d' % (n, case, record, mode, phases, taste, u32(block, at + 0x10), u32(block, at + 0x18))
            q = d.step('step %d %d %s' % (record, mode, ' '.join(map(str, words))))
            total += 1
            if not c.ok:
                seen['stopped: %s' % c.stop] += 1
                print('stopped', what, c.stop, e.refused[-2:], q.get('I')); continue
            after = e.read(s['recs'], BLOCK)
            got = bytearray.fromhex(q['B'][0][0])
            recs = bytearray(after[:3 * RECORD])
            begin, end = struct.unpack('<2Q', e.read(s['comp'] + 0xA68, 16))
            found = [struct.unpack('<Q4IB', e.read(p, 0x19)) for p in range(begin, end, 0x1C)]
            port = [tuple(map(int, r)) for r in q['F']]
            if mode == 0:
                for buf in (got, recs):
                    for r in range(3):
                        for k in range(16): buf[r * RECORD + 0x20 + k * 0x1C + 0xC:r * RECORD + 0x20 + k * 0x1C + 0x10] = bytes(4)
                found, port = ([r[:2] + (0,) + r[3:] for r in v] for v in (found, port))
            checks = {'generator': list(struct.unpack('<4I', e.read(gen, 16))) == [int(x) for x in q['G'][0]], 'records': got == recs,
                      'tracked': [struct.unpack_from('<Q', after, TRACKED + k * 0x1C)[0] for k in range(32)] == [int(x) for x in q['T'][0]], 'list': found == port,
                      'wake date': u32(e.read(base + WAKE_DATE, 4), 0) == (UNTOUCHED if int(q['W'][0][0]) == 0xFFFFFFFF else int(q['W'][0][0]))}
            checks['message'] = u32(e.read(base + STORE, 4), 0) == (0xFF if int(q['W'][0][0]) == 0xFFFFFFFF else 0x0B)
            seen['wake date set'] += int(q['W'][0][0]) != 0xFFFFFFFF
            stats = [int(x) for x in q['S'][0]]
            seen['mode byte %d' % mode] += 1
            seen['kind %d' % u32(block, at + 0x10)] += 1; seen['record mode %d' % u32(block, at + 0x18)] += 1
            if mode:
                seen['preference: refused %s' % ('some' if stats[1] > stats[3] else 'none')] += 1
                seen['first-tier candidates'] += stats[2] > 0
                seen['several results before the choice'] += stats[3] > 1
                for g, v in zip((6, 7, 8), stats[4:7]): seen['results of grade %d' % g] += v
                for r in found: seen['found with grade %d' % r[2]] += 1
            seen['no result'] += not found
            for r in q['I']: seen['port reports: ' + ' '.join(r)[:90]] += 1
            if not all(checks.values()):
                bad += 1
                if bad <= 12: print('DIFFERS', what, [k for k, v in checks.items() if not v], 'game', found, 'port', port, stats, q.get('I'))
        print('step %d done: %d cases, %d different' % (n, total, bad), flush=True)
    d.send('quit')
    for k, v in sorted(seen.items()): print('  %5d  %s' % (v, k))
    print('cases %d, different %d' % (total, bad))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
