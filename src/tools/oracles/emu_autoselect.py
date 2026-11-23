#!/usr/bin/env python3
"""Emulation oracle, proof of concept: run the game's own Team_AutoSelectLineup (0x1414FF0E0) under Unicorn on a captured EditData state
and compare the slot map it writes with the creation dump and with our port.

usage: emu_autoselect.py <exe> <edit dump> <edit base hex> <team id> [--data dump] [--rdata dump] [--reset] [--max N]
  --data / --rdata  runtime images of .data (0x1434F0000, 0x20000) and .rdata (0x1427E0000, 0x1B0000) captured with the dump (probe 52)
  --reset           start from the load-order slot map (0..n-1, then 0xFF), the state the setup pass starts from (probe 54: 669 of 669)

Private analysis tool: it reads the exe and private dumps, embeds nothing, writes nothing outside memory. What it models and what not:
  - mapped: exe sections from the file (raw bytes; uninitialised tails zero), the runtime .data/.rdata images over them when given,
    EditData at its captured base, a stack, a minimal EditData owner object (only +0x48 = EditData base; every other owner read is
    logged), a guard page for the return address;
  - the call is Competition_MLSetup's (MLSetup_RebuildLineupsByKind 0x1413338C0): a 0x9D0-byte lineup context zeroed as the caller
    does, Lineup_Context_Init (0x141504050) run under emulation, then context +4 = 3 (mode) and byte +8 = 7, rdx = the team's formation
    record, r9 = 0xFFFF;
  - not modelled, logged: every read of .bss outside the owner pointer, every read or write outside the mapped regions (stops the run),
    every call through the import table (stops the run: the import table is filled at run time and its targets are not known here).
No value is invented for an unmodelled dependency: the run stops and reports it.
"""
import struct, sys
from unicorn import Uc, UcError, UC_ARCH_X86, UC_MODE_64, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_UNMAPPED, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_RSP, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_RIP,
                               UC_X86_REG_RAX, UC_X86_REG_GS_BASE)

args = [a for a in sys.argv[1:] if not a.startswith('--')]
opt = lambda k: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else None
exe = args[0]
SNAP = opt('--snapshot')  # probe 56 directory (snap56.ps1): every captured range is mapped at its address, no synthetic owner/manager
X = open(exe, 'rb').read()
ranges = []  # (name, va, size, file)
if SNAP:
    team_id = int(args[1])
    for line in open(SNAP + '/manifest.txt', encoding='utf-8', errors='replace'):
        c = line.rstrip('\r\n').split('\t')
        if len(c) >= 5 and c[3].endswith('.bin'):
            ranges.append((c[0], int(c[1], 16), int(c[2], 16), SNAP + '/' + c[3]))
    ed = next(r for r in ranges if r[0] == 'editdata')
    ebase, E = ed[1], bytearray(open(ed[3], 'rb').read())
    if opt('--edit'):  # another capture's EditData (e.g. probe 63 at a Team_AutoSelectLineup entry) at its own base; the snapshot's is not mapped
        i = sys.argv.index('--edit')
        ranges = [r for r in ranges if r[0] != 'editdata']
        ebase, E = int(sys.argv[i + 2], 16), bytearray(open(sys.argv[i + 1], 'rb').read())
else:
    dump, ebase, team_id = args[1], int(args[2], 16), int(args[3])
    E = bytearray(open(dump, 'rb').read())
pe = struct.unpack_from('<I', X, 0x3C)[0]
ns, oh = struct.unpack_from('<H', X, pe + 6)[0], struct.unpack_from('<H', X, pe + 20)[0]
IB = struct.unpack_from('<Q', X, pe + 24 + 24)[0]
secs = [struct.unpack_from('<8sIIIIIIHHI', X, pe + 24 + oh + 40 * i) for i in range(ns)]
PAGE = 0x1000
al = lambda x: (x + PAGE - 1) & ~(PAGE - 1)
mu = Uc(UC_ARCH_X86, UC_MODE_64)
bss = []
mu.mem_map(IB, PAGE)  # PE header page: the CRT's jump tables are RVAs added to the image base
mu.mem_write(IB, X[:PAGE])
for s in secs:
    va, vs, rs, rp = IB + s[2], s[1], s[3], s[4]
    size = al(max(vs, rs))
    mu.mem_map(va, size)
    mu.mem_write(va, X[rp:rp + min(rs, size)])
    if vs > rs: bss.append((va + rs, va + vs, s[0].rstrip(b'\0').decode()))
mapped = set()
for s_ in secs:
    for pg in range((IB + s_[2]) // PAGE, (IB + s_[2] + al(max(s_[1], s_[3]))) // PAGE): mapped.add(pg)
mapped.add(IB // PAGE)


def ensure(lo, hi):  # map the missing pages of [lo, hi)
    pg = lo // PAGE
    while pg * PAGE < hi:
        if pg in mapped:
            pg += 1
            continue
        start = pg
        while pg * PAGE < hi and pg not in mapped:
            mapped.add(pg)
            pg += 1
        mu.mem_map(start * PAGE, (pg - start) * PAGE)


for name, va, size, f in ranges:
    if name == 'editdata': continue
    ensure(va, va + size)
    mu.mem_write(va, open(f, 'rb').read()[:size])
if SNAP and opt('--edit'):  # the owner's EditData pointer follows the substituted EditData
    owner = next(r for r in ranges if r[0] == 'owner')
    mu.mem_write(owner[1] + 0x48, struct.pack('<Q', ebase))
for k, base in (('--data', 0x1434F0000), ('--rdata', 0x1427E0000)):
    if opt(k): mu.mem_write(base, open(opt(k), 'rb').read())
# EditData
ensure(ebase, ebase + len(E))
TEAMS, TSZ, FORM, FSZ = 0xADF4BC, 0x690, 0xC4CA0C, 600
u32 = lambda o: struct.unpack_from('<I', E, o)[0]
nteams = u32(0xD0BCEC)
if opt('--rec'):  # select by formation record index (team +0x28C low 16 bits) instead of team id
    ti = next(i for i in range(nteams) if u32(TEAMS + i * TSZ + 0x28C) & 0xFFFF == int(opt('--rec'), 0))
    team_id = u32(TEAMS + ti * TSZ) >> 14
else:
    ti = next(i for i in range(nteams) if u32(TEAMS + i * TSZ) >> 14 == team_id)
t_off = TEAMS + ti * TSZ
f_off = FORM + (u32(t_off + 0x28C) & 0xFFFF) * FSZ
form_before = bytes(E[f_off:f_off + FSZ])
n = u32(t_off + 0x424) >> 16 & 0x7F
dump_slots = bytes(E[f_off + 0x220:f_off + 0x248])
for sw in (opt('--swap') or '').split(';'):  # experiment: swap two slot bytes of the input map ("a,b"), to test what the call keeps
    if sw:
        a_, b_ = (int(x) for x in sw.split(','))
        E[f_off + 0x220 + a_], E[f_off + 0x220 + b_] = E[f_off + 0x220 + b_], E[f_off + 0x220 + a_]
if '--reset' in sys.argv:
    for k in range(40): E[f_off + 0x220 + k] = k if k < n else 0xFF
mu.mem_write(ebase, bytes(E))
# owner object and its global pointer
OWNER = 0x6F0010000000
if not SNAP:
    mu.mem_map(OWNER, PAGE)
    mu.mem_write(OWNER + 0x48, struct.pack('<Q', ebase))
    mu.mem_write(0x143705E10, struct.pack('<Q', OWNER))
# game-mode manager (GameMode_GetCurrentManager 0x14149A470 returns the pointer at 0x143704E38): only +0xF0, the mode id, is given:
# 0x13 (UEFA_ML, kind 9), the value probe 8 read at run time (FINDINGS 2026-11-04 "Mode kind", confirmed). Other reads are logged.
MGR = 0x6F0011000000
if not SNAP:
    mu.mem_map(MGR, PAGE)
    mu.mem_write(MGR + 0xF0, struct.pack('<I', 0x13))
    mu.mem_write(0x143704E38, struct.pack('<Q', MGR))
# stack, context, return guard
STK = 0x6F0020000000
mu.mem_map(STK, 0x200000)
RET = 0x6F0030000000
mu.mem_map(RET, PAGE)
mu.mem_write(RET, b'\xf4')  # hlt
# Thread block for the stack probe (__chkstk reads gs:[0x10], the stack limit): StackBase +8, StackLimit +0x10, the emulated stack.
TEB = 0x6F0050000000
mu.mem_map(TEB, PAGE)
mu.mem_write(TEB + 8, struct.pack('<QQ', STK + 0x200000, STK))
mu.mem_write(TEB + 0x30, struct.pack('<Q', TEB))  # NT_TIB.Self
mu.reg_write(UC_X86_REG_GS_BASE, TEB)
TEB_LO, TEB_HI = TEB, TEB + PAGE
log = {'bss': {}, 'owner': set(), 'unmapped': [], 'import': [], 'writes_outside': set(), 'crt': {}}
# Import slots: the file holds name RVAs (hint/name entries); the loader fills them at run time. Each slot gets a stub address; calls of
# the C runtime functions below, whose behaviour the C standard fixes, are carried out on the registers; any other import stops the run.
STUB = 0x6F0040000000
mu.mem_map(STUB, 0x10000)
mu.mem_write(STUB, b'\xc3' * 0x10000)  # ret
iat_lo, iat_hi = 0x14252F000, 0x142531000
slot_name = {}


def file_off(va):
    r = va - IB
    for s in secs:
        if s[2] <= r < s[2] + max(s[1], s[3]) and r - s[2] < s[3]:
            return s[4] + r - s[2]
    return None


for k, a in enumerate(range(iat_lo, iat_hi, 8)):
    v = struct.unpack_from('<Q', X, file_off(a))[0]
    if v == 0 or v >> 63 or v >= IB:
        continue
    o = file_off(IB + v)
    if o is None:
        continue
    slot_name[STUB + 2 * k] = X[o + 2:o + 64].split(b'\0')[0].decode(errors='replace')
    mu.mem_write(a, struct.pack('<Q', STUB + 2 * k))
CRT = {'memset', 'memcpy', 'memmove', 'memcmp'}
team_lo, team_hi = ebase + t_off, ebase + t_off + TSZ
form_lo, form_hi = ebase + f_off, ebase + f_off + FSZ
def on_read(uc, acc, addr, size, val, ud):
    for lo, hi, nm in bss:
        if lo <= addr < hi and not (0x143705E10 <= addr < 0x143705E18) and not (0x143704E38 <= addr < 0x143704E40):
            log['bss'][addr] = log['bss'].get(addr, 0) + 1
    if OWNER <= addr < OWNER + PAGE and addr != OWNER + 0x48:
        log['owner'].add(addr - OWNER)
    if MGR <= addr < MGR + PAGE and addr != MGR + 0xF0:
        log.setdefault('mgr', set()).add(addr - MGR)
    if TEB_LO <= addr < TEB_HI and not (TEB_LO + 8 <= addr < TEB_LO + 0x18):
        log.setdefault('teb', set()).add(addr - TEB_LO)
    if '--trace-ctx' in sys.argv and CTX + 4 <= addr < CTX + 9:  # who reads the context's mode (+4) and cap (+8)
        k = (hex(uc.reg_read(UC_X86_REG_RIP)), addr - CTX)
        log.setdefault('ctx_reads', {})[k] = log.setdefault('ctx_reads', {}).get(k, 0) + 1


def on_write(uc, acc, addr, size, val, ud):
    if '--trace-slots' in sys.argv and form_lo + 0x220 <= addr < form_lo + 0x258:
        log.setdefault('slot_writes', []).append((hex(uc.reg_read(UC_X86_REG_RIP)), hex(addr - form_lo), size, val & ((1 << (8 * size)) - 1)))
    if ebase <= addr < ebase + len(E) and not (team_lo <= addr < team_hi or form_lo <= addr < form_hi):
        log['writes_outside'].add(addr - ebase)


def on_unmapped(uc, acc, addr, size, val, ud):
    log['unmapped'].append((hex(uc.reg_read(UC_X86_REG_RIP)), hex(addr), acc))
    return False


def on_stub(uc, addr, size, ud):
    nm = slot_name.get(addr, '?')
    rcx, rdx, r8 = (uc.reg_read(r) for r in (UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8))
    if nm == 'qsort' and uc.reg_read(UC_X86_REG_R9) == 0x141505C30 and r8 == 12:
        # qsort with Lineup_BenchEntryLess (0x141505C30), read from its disassembly: entries {player, registered position, value};
        # player 0xFF last, then registered position ascending, then player ascending. A total order on distinct players, so the
        # result does not depend on qsort's algorithm. Any other comparator stops the run below.
        es = [bytes(uc.mem_read(rcx + 12 * i, 12)) for i in range(rdx)]
        key = lambda b: (1, 0, 0) if struct.unpack_from('<I', b, 0)[0] == 0xFF else (0, struct.unpack_from('<I', b, 4)[0], struct.unpack_from('<I', b, 0)[0])
        uc.mem_write(rcx, b''.join(sorted(es, key=key)))
        log['crt']['qsort(BenchEntryLess)'] = log['crt'].get('qsort(BenchEntryLess)', 0) + 1
        return
    if nm not in CRT:
        ret = struct.unpack('<Q', bytes(uc.mem_read(uc.reg_read(UC_X86_REG_RSP), 8)))[0]
        log['import'].append((nm, 'called from %#x' % ret))
        uc.emu_stop()
        return
    log['crt'][nm] = log['crt'].get(nm, 0) + 1
    if nm == 'memset':
        uc.mem_write(rcx, bytes([rdx & 0xFF]) * r8)
        uc.reg_write(UC_X86_REG_RAX, rcx)
    elif nm in ('memcpy', 'memmove'):
        uc.mem_write(rcx, bytes(uc.mem_read(rdx, r8)))
        uc.reg_write(UC_X86_REG_RAX, rcx)
    else:  # memcmp
        a, b = bytes(uc.mem_read(rcx, r8)), bytes(uc.mem_read(rdx, r8))
        uc.reg_write(UC_X86_REG_RAX, 0 if a == b else (0xFFFFFFFF if a < b else 1))


# The game's allocator (heap objects behind a TLS-guarded one-time init) is replaced by a deterministic aligned bump allocator; frees
# are ignored. Allocation does not feed the algorithm (only addresses change), so this is a stated substitution, not a value.
HEAP = 0x6F0060000000
mu.mem_map(HEAP, 0x4000000)
heap_top = [HEAP]
ALLOC = {0x1403FB240: ('alloc', UC_X86_REG_RCX, UC_X86_REG_RDX),  # wrapper: (size, align)
         0x1403FB410: ('alloc', UC_X86_REG_RDX, UC_X86_REG_R8),   # core: (&kind, size, align)
         0x1403FB5B0: ('free', None, None), 0x1403FB2E0: ('free', None, None)}


def on_alloc(uc, addr, size, ud):
    kind, rs, ra = ALLOC[addr]
    log.setdefault('alloc', {}).setdefault(kind, 0)
    log['alloc'][kind] += 1
    if kind == 'alloc':
        n_, a_ = uc.reg_read(rs), max(16, uc.reg_read(ra) or 16)
        p = (heap_top[0] + a_ - 1) // a_ * a_
        heap_top[0] = p + max(n_, 1)
        uc.mem_write(p, b'\0' * max(n_, 1))
        uc.reg_write(UC_X86_REG_RAX, p)
    sp = uc.reg_read(UC_X86_REG_RSP)
    uc.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0])
    uc.reg_write(UC_X86_REG_RSP, sp + 8)


WATCH = int(opt('--watch'), 16) if opt('--watch') else None  # log writes to [WATCH, WATCH + 0xA0) by code address
from unicorn.x86_const import UC_X86_REG_RBP


def on_copy(uc, addr, size, ud):  # the slot copy loop of Team_AutoSelectLineup: where its source array is
    log['copy_src'] = hex(uc.reg_read(UC_X86_REG_RBP) + 0x1C)


mu.hook_add(UC_HOOK_CODE, on_copy, begin=0x1414FF25E, end=0x1414FF25E)


def on_assignb(uc, addr, size, ud):  # Lineup_AssignB entry: its arguments (for the port)
    from unicorn.x86_const import UC_X86_REG_RSP as SP
    sp = uc.reg_read(SP)
    a5, a6, a7 = struct.unpack('<QQQ', bytes(uc.mem_read(sp + 0x28, 24)))
    r9 = uc.reg_read(UC_X86_REG_R9)
    ctx = bytes(uc.mem_read(r9, 16))
    ros = bytes(uc.mem_read(a5, 4))
    res = bytes(uc.mem_read(uc.reg_read(UC_X86_REG_RDX) + 0x1C, 11))
    log['assignb'] = {'p6': a6 & 0xFF, 'p7': a7 & 0xFF, 'ctx': ctx.hex(), 'roster_hdr': ros.hex(), 'pos_at_p2+0x1c': list(res)}


mu.hook_add(UC_HOOK_CODE, on_assignb, begin=0x141500EF0, end=0x141500EF0)


def on_picknth(uc, addr, size, ud):  # Lineup_PickNthCandidate (0x141503CC0): (skip*, used struct, list); result derived from the inputs
    if '--trace-picks' not in sys.argv: return
    lst = uc.reg_read(UC_X86_REG_R8)
    b, e_ = struct.unpack('<QQ', bytes(uc.mem_read(lst, 16)))
    ids = [struct.unpack('<I', bytes(uc.mem_read(b + 0x60 * k, 4)))[0] for k in range((e_ - b) // 0x60)]
    skip = bytes(uc.mem_read(uc.reg_read(UC_X86_REG_RCX), 1))[0]
    used = bytes(uc.mem_read(uc.reg_read(UC_X86_REG_RDX) + 0x34, 40))
    res = 0xFF
    if ids:
        if len(ids) <= skip: res = ids[0]
        else:
            k = skip
            while k < len(ids) and ids[k] < 40 and used[ids[k]]: k += 1
            res = ids[k] if k < len(ids) else 0xFF
    log.setdefault('picks', []).append((ids[0] if ids else None, skip, res))


mu.hook_add(UC_HOOK_CODE, on_picknth, begin=0x141503CC0, end=0x141503CC0)


def on_watch(uc, acc, addr, size, val, ud):
    if WATCH is not None and WATCH <= addr < WATCH + 0xA0:
        log.setdefault('watch', []).append((hex(uc.reg_read(UC_X86_REG_RIP)), (addr - WATCH) // 4, val & ((1 << (8 * size)) - 1)))


mu.hook_add(UC_HOOK_MEM_WRITE, on_watch)
for a in ALLOC:
    mu.hook_add(UC_HOOK_CODE, on_alloc, begin=a, end=a)
BLANK = int(opt('--blank') or '0', 16)  # .bss 0x1437F47F8 (blank roster-slot fields), not captured: run with 0 and with ffffffff
if not SNAP or opt('--blank'):
    mu.mem_write(0x1437F47F8, struct.pack('<I', BLANK))
mu.hook_add(UC_HOOK_MEM_READ, on_read)
mu.hook_add(UC_HOOK_MEM_WRITE, on_write)
mu.hook_add(UC_HOOK_MEM_UNMAPPED, on_unmapped)
mu.hook_add(UC_HOOK_CODE, on_stub, begin=STUB, end=STUB + 0xFFFF)


def call(fn, rcx=0, rdx=0, r8=0, r9=0, max_ins=None):
    sp = STK + 0x1F0000
    mu.mem_write(sp, struct.pack('<Q', RET))
    for r, v in ((UC_X86_REG_RSP, sp), (UC_X86_REG_RCX, rcx), (UC_X86_REG_RDX, rdx), (UC_X86_REG_R8, r8), (UC_X86_REG_R9, r9)):
        mu.reg_write(r, v)
    try:
        mu.emu_start(fn, RET, count=max_ins or 0)
        return None
    except UcError as e:
        return str(e)


CTX = STK + 0x100000
mu.mem_write(CTX, b'\0' * 0x9D0)
err = call(0x141504050, rcx=CTX, max_ins=10_000_000)  # Lineup_Context_Init
mu.mem_write(CTX + 4, struct.pack('<I', int(opt('--mode') or '3', 0)))  # 1: Team_Squad_RemovePlayer (flag 1) sets mode 1 after Lineup_Context_Init
mu.mem_write(CTX + 8, bytes([int(opt('--cap') or '7', 0)]))  # 7: MLSetup_RebuildLineupsByKind; 0x17: Team_Squad_AddPlayer (Lineup_Context_Init)
if err is None and not log['import']:
    err = call(0x1414FF0E0, rcx=team_lo, rdx=form_lo, r8=CTX, r9=0xFFFF, max_ins=int(opt('--max') or 200_000_000))
stopped = mu.reg_read(UC_X86_REG_RIP)
got = bytes(mu.mem_read(form_lo + 0x220, 40))
print('team', team_id, 'players', n, 'reset' if '--reset' in sys.argv else 'as dumped')
print('ended at', hex(stopped), 'error', err)
print('emulated slots', list(got))
print('dump slots    ', list(dump_slots))
print('XI equal', got[:11] == dump_slots[:11], ' all 40 equal', got == dump_slots)
if opt('--post'):  # the captured record after the call (a dump at its return): every one of the 600 bytes
    P_ = open(opt('--post'), 'rb').read()[f_off:f_off + FSZ]
    G_ = bytes(mu.mem_read(form_lo, FSZ))
    print('record vs post: changed by emulation', [hex(i) for i in range(FSZ) if G_[i] != form_before[i]][:60])
    print('record vs post: differing bytes', [hex(i) for i in range(FSZ) if G_[i] != P_[i]], ' all 600 equal', G_ == P_)
if '--trace-slots' in sys.argv:
    from collections import Counter
    w = log.get('slot_writes', [])
    print('slot writes', len(w), 'by site', Counter(x[0] for x in w).most_common())
    for x in w[-60:]: print('  ', x)
if '--trace-picks' in sys.argv:
    for i, x in enumerate(log.get('picks', [])): print('  pick', i, 'list head', x[0], 'skip', x[1], '->', x[2])
if '--trace-ctx' in sys.argv:
    print('context reads (rip, offset): count', sorted(log.get('ctx_reads', {}).items()))
print('Lineup_AssignB entry', log.get('assignb'))
print('slot result array', log.get('copy_src'))
if WATCH is not None:
    from collections import Counter
    w = log.get('watch', [])
    print('watched writes', len(w), Counter(x[0] for x in w).most_common())
    for x in w[:120]: print('  ', x)
print('bss reads', {hex(k): v for k, v in sorted(log['bss'].items())})
print('owner reads (offsets)', sorted(hex(x) for x in log['owner']))
print('unmapped', log['unmapped'][:5])
print('import calls (stopped)', log['import'][:5])
print('C runtime calls carried out', log['crt'])
print('allocator hooks', log.get('alloc'))
print('mode manager reads besides +0xF0', sorted(hex(x) for x in log.get('mgr', ())))
print('thread block reads besides the stack fields', sorted(hex(x) for x in log.get('teb', ())))
print('EditData writes outside the team and formation records', len(log['writes_outside']), sorted(hex(x) for x in log['writes_outside'])[:10])
