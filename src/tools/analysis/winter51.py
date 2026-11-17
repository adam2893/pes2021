#!/usr/bin/env python3
# usage: winter51.py <run51.log> <probe51 dir/>
# Probe 51 (season 2 lineage, 29 August 2022 to 24 February 2023): the transfer messages and roster moves of the winter window, by ML day and kind, and the
# free records left in state 4 by the dumps. Aggregates only (counts); nothing printed names a player or a club.
#   run51.log: MSG <id> date=<dword> (TransferManager_HandleMessage), REM / ADD date=<dword> rec <ptr> (MLTransfer_Player_RemoveFromTeam / AddToTeam) followed by
#   `dq rec L8` (4 lines): the move record, +4 player record index, +8 player id, +0xC destination team handle, +0x10 source team handle, +0x18 date.
#   date dword = day << 24 | month << 16 | year.   edit51_N.bin: EditData dumps (player records 0x17C bytes at 0, ML date at +0x1642A24).
# Kinds (an ADD's): loan_return (message 0x10C000D); deal messages 0x10C0007 / 8 / 9 by the dump after the move: loan (a loan end is set and the parent is the seller), perm,
# free (no source club), regen (no source club and the record's age fell to 16 between the dumps around the move). REMs without an ADD: 0x10C0010 leave
# (Retirement_PostPlayerLeaves) and 0x10C000F contract expired (TransferManager_OnContractExpired).
import collections, glob, re, struct, sys

LOG, DIR = sys.argv[1], sys.argv[2]
NONE = 0x3FFF
u32 = lambda E, o: struct.unpack_from('<I', E, o)[0]
u16 = lambda E, o: struct.unpack_from('<H', E, o)[0]


def key(dword):  # (year, month, day)
    return (dword & 0xFFFF, dword >> 16 & 0xFF, dword >> 24)


def show(k):
    return '%02d-%02d-%04d' % (k[2], k[1], k[0])


# ---- the log
events, cur = [], None            # (msg id, date key, kind of record: 'ADD' | 'REM', record qwords)
L = open(LOG, errors='replace').read().splitlines()
i = 0
while i < len(L):
    l = L[i]
    if l.startswith('MSG '):
        p = l.split()
        cur = (int(p[1], 16), key(int(p[2].split('=')[1], 16)))
    elif (l.startswith('ADD ') or l.startswith('REM ')) and cur and i + 4 < len(L):
        q = []
        for x in L[i + 1:i + 5]:
            q += [int(v.replace('`', ''), 16) for v in x.split()[1:3]]
        if len(q) == 8:
            events.append((cur[0], key(int(l.split()[1].split('=')[1], 16)), l[:3], q))
    i += 1
if not events:
    sys.exit('no events')


def rec(q):  # idx, id, dest, src
    return q[0] >> 32, q[1] & 0xFFFFFFFF, q[1] >> 32, q[2] & 0xFFFFFFFF


# ---- the dumps
dumps = []
for f in sorted(glob.glob(DIR + 'edit51_*.bin'), key=lambda s: int(re.search(r'_(\d+)\.bin', s).group(1))):
    with open(f, 'rb') as h:
        h.seek(0x1642A24)
        d = struct.unpack('<I', h.read(4))[0]
    dumps.append((key(d), f))
cache = {}


def dump(n):
    if n not in cache:
        cache.clear()
        cache[n] = open(dumps[n][1], 'rb').read()
    return cache[n]


def roster_of(E):  # player index -> team index (the first club team that holds him)
    out = {}
    for t in range(0x2EF):
        o = 0xADF4BC + t * 0x690
        for k in range(E[o + 0x426] & 0x7F):
            idx = struct.unpack_from('<Q', E, o + 0x14C + 8 * k)[0] & 0xFFFF
            out.setdefault(idx, t)
    return out


def player(E, r):
    p = r * 0x17C
    return dict(age=u32(E, p + 28) & 0x3F, state=u32(E, p + 0x13C) & 0xF, flag=u32(E, p + 0x13C) >> 26 & 1, loan_year=u16(E, p + 0x16C), loan_month=E[p + 0x16E],
                owner=u32(E, p + 0x160))


def after(d):   # the first dump dated after the move day, and the last one on or before it
    post = next((n for n, (k, _) in enumerate(dumps) if k > d), None)
    pre = max((n for n, (k, _) in enumerate(dumps) if k <= d), default=None)
    return pre, post


# ---- per day: messages
by_day = collections.defaultdict(collections.Counter)
for mid, d, kind, q in events:
    by_day[d]['%s_%x' % (kind, mid)] += 1
adds = [(mid, d, q) for mid, d, kind, q in events if kind == 'ADD']

# ---- kinds of the ADDs
kinds = collections.defaultdict(collections.Counter)
agree = collections.Counter()
for mid, d, q in adds:
    idx, pid, dest, src = rec(q)
    if mid == 0x10C000D:
        kinds[d]['loan_return'] += 1
        continue
    pre, post = after(d)
    if post is None:
        kinds[d]['unclassified'] += 1
        continue
    E, F = dump(post), None
    p1 = player(E, idx)
    at = roster_of(E).get(idx, -1)
    agree[at == (dest & 0x3FFF)] += 1
    if src & 0x3FFF == NONE:
        p0 = player(dump(pre), idx) if pre is not None else None
        kinds[d]['regen' if p0 and p0['age'] > 16 and p1['age'] == 16 else 'free'] += 1
    else:
        loan = p1['loan_year'] != 0xFFFF and (p1['loan_year'], p1['loan_month']) > (d[0], d[1]) and (p1['owner'] & 0x3FFF) == (src & 0x3FFF)
        kinds[d]['loan' if loan else 'perm'] += 1
print('dumps:', ', '.join('%d=%s' % (n + 1, show(k)) for n, (k, _) in enumerate(dumps)))
print('adds %d, rems %d; a signed record is at the destination club in the next dump: %d of %d' % (sum(1 for e in events if e[2] == 'ADD'), sum(1 for e in events if e[2] == 'REM'),
                                                                                                    agree[True], agree[True] + agree[False]))
print('\nday          messages (ADD_ / REM_ by id)                                   kinds of the adds')
for d in sorted(by_day):
    if d < (2022, 12, 15) and not (d[0] == 2022 and d[1] == 8 and d[2] >= 29):
        if not (d[0] == 2022 and d[1] in (8, 9) and d[2] >= 29 or d == (2022, 9, 1)):
            continue
    m = ' '.join('%s=%d' % (k, v) for k, v in sorted(by_day[d].items()))
    print('%s  %-62s %s' % (show(d), m, ' '.join('%s=%d' % (k, v) for k, v in sorted(kinds[d].items()))))
tot = collections.Counter()
for d, c in kinds.items():
    if (2023, 1, 1) <= d <= (2023, 1, 31):
        tot.update(c)
print('\n1 to 31 January 2023, adds by kind:', dict(tot), '| total', sum(tot.values()))
tot = collections.Counter()
for d, c in kinds.items():
    if (2022, 12, 31) == d:
        tot.update(c)
print('31 December 2022 adds by kind:', dict(tot))

# C++ arrays for transfer_model.cpp: January 2 to 31 (1 January is the step itself)
days = [(2023, 1, k) for k in range(2, 32)]
for name, kind in (('kWinterPermPerDay', 'perm'), ('kWinterLoanPerDay', 'loan'), ('kWinterFreePerDay', 'free')):
    print('constexpr int %s[30] = {%s};' % (name, ','.join(str(kinds[d][kind]) for d in days)))

# ---- the 31 December leavers (0x10C0010: retirement of the winter-flagged club players): where the record is after the 1 January dump
E1, E2 = dump(0), dump(1)
r1, r2 = roster_of(E1), roster_of(E2)
fate = collections.Counter()
for mid, d, kind, q in events:
    if mid != 0x10C0010 or kind != 'REM':
        continue
    idx = rec(q)[0]
    p2 = player(E2, idx)
    fate[('reset to 16' if p2['age'] == 16 else 'not reset', 'at a club' if idx in r2 else 'free', 'the same club' if r1.get(idx) == r2.get(idx) else 'another club or none')] += 1
print('\n31 December leavers (retired and reset by 1 January):', sum(fate.values()))
for k, v in fate.most_common():
    print('   %-12s %-9s %-22s %d' % (k + (v,)))

# ---- the state-4 free records and the resets, between consecutive dumps
print('\ndump pairs: free records in state 4 (no club), flagged club players, records reset to age 16 (by where they are after)')
prev = None
for n in range(len(dumps)):
    E = dump(n)
    held = roster_of(E)
    s4 = flag = 0
    ages = {}
    for r in range(30000):
        p = r * 0x17C
        age = u32(E, p + 28) & 0x3F
        if age < 14 or age > 60:
            continue
        st = u32(E, p + 0x13C)
        ages[r] = age
        s4 += (st & 0xF) == 4 and r not in held
        flag += (st >> 26 & 1) == 1 and r in held
    reset = reset_club = 0
    if prev:
        for r, a in ages.items():
            if r in prev and a == 16 and prev[r] > 16:
                reset += 1
                reset_club += r in held
    print('dump %2d %s: free state 4 %4d, flagged club players %4d, resets since the previous dump %4d (at a club %4d)' % (n + 1, show(dumps[n][0]), s4, flag, reset, reset_club))
    prev = ages
