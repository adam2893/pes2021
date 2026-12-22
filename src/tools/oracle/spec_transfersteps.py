#!/usr/bin/env python3
"""Oracle: MLSetup_TransferSteps_Run (0x140F68300) under emulation from probe 65b's full-memory minidump at its entry, every generator
call recorded (return site, bound, advance or not), then the generator state compared with the state probe 65b logged after
FUN_140F31E50 (run65b.log boundary 34) and the per-pass boundaries.

Memory: the exe's sections from the file; .data, .bss and .data1 overlaid from the dump; every other address from the dump on first
access (pesemu attach_minidump: an address the dump lacks stops the run). The game allocator is replaced by pesemu's bump allocator
(addresses only). Relocated (.impdata) code is never executed: a substitution, when one is needed, is listed in the output.

usage: spec_transfersteps.py <exe> <minidump> [--max N]
"""
from __future__ import annotations

import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from minidump import Minidump  # noqa: E402

BELOW, NEXT, FLOAT = 0x1415872F0, 0x141587690, 0x141587400
GEN_PTR = 0x1437066A8
SECTIONS = [(0x14339B000, 0x72A000, '.data (dump)'), (0x143C98000, 0x9000, '.bss (dump)'), (0x143CA1000, 0x73000, '.data1 (dump)')]
AFTER_31E50 = (0x9767AA4C, 0x52074700, 0x5A877F54, 0x8C19BA6E)
AT_ENTRY = (0x3F982801, 0xBE7DCA10, 0x891376E2, 0x12B10FF2)  # boundary 4 (after FUN_1412E2F50); no advance up to TransferSteps entry
PASSES = {0x140F6837C: 'LoanReturns_Run', 0x140F684C8: 'FUN_140F0A230', 0x140F6859A: 'FUN_140F1DEB0', 0x140F686D3: 'FUN_140F31E50'}


# The setup returns about 880 loans at some 8 million instructions each; 3 billion (the former limit) stopped inside them. About 30 minutes.
MAX_INSNS = 40_000_000_000

def main() -> None:
    exe, dump = sys.argv[1], sys.argv[2]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    md = Minidump(dump)
    e = Emu(exe, footprint=False)
    e.attach_minidump(md)
    for va, n, name in SECTIONS: e.load_from_minidump(va, n, name)
    # The section tails past the raw data (.rdata, .pdata, .xtext, .tls) are unknown to the file image but the dump holds them; loading them
    # leaves no unknown range, so no memory hooks (Unicorn's slow memory path, 13x slower here) are installed.
    for lo, hi, name in list(e.unknown.items):
        if md.covers(lo, hi - lo): e.load_from_minidump(lo, hi - lo, name.replace('uninitialised, not captured', 'dump'))
    print('unknown ranges left: %d' % len(e.unknown.items))
    e.replace_allocator()
    # The setup thread's TEB (probe 65b: the boundary lines' tid 0x4cc), from the dump: its TLS pointer (+0x58) and the rest; the stack
    # bounds (+8, +0x10) and self pointer (+0x30) stay the emulator's (__chkstk reads them).
    import pesemu
    th = next(t for t in md.threads if t.tid == opt('--tid', 0x4CC))
    teb = bytearray(md.read(th.teb, 2 * pesemu.PAGE))  # the TEB is 0x1838 bytes: two pages
    teb[8:0x18] = e.read(pesemu.TEB + 8, 0x10)
    teb[0x30:0x38] = struct.pack('<Q', pesemu.TEB)
    e._map(pesemu.TEB, 2 * pesemu.PAGE)
    e.mu.mem_write(pesemu.TEB, bytes(teb))
    e.unknown.remove_range(pesemu.TEB, pesemu.TEB + 2 * pesemu.PAGE)
    e.provenance['teb'] = 'thread %x TEB from the minidump (stack bounds and self pointer the emulator\'s)' % th.tid
    print('TEB of thread %x at %#x, TLS pointer %#x' % (th.tid, th.teb, struct.unpack_from('<Q', teb, 0x58)[0]))
    # Single-threaded emulation: every critical section is uncontended, so entering and leaving change nothing the run reads.
    def lock_noop(em): em.reg('rax', 1)
    for imp in ('EnterCriticalSection', 'LeaveCriticalSection', 'TryEnterCriticalSection'):
        e.import_handlers[imp] = lock_noop
    # Semaphores used as locks (read 2026-11-26: 0x14149B460 waits on obj+0x58 through 0x1423D90E0, calls 0x14149FC50, then releases
    # through 0x141B38A10 = ReleaseSemaphore(h, 1, NULL)). Modelled as uncontended binary locks: a wait on a semaphore not held succeeds
    # (WAIT_OBJECT_0) and holds it; ReleaseSemaphore(h, 1) frees it. A wait on a held semaphore, on any other handle type (an event a
    # worker would set) or with a release count other than 1 stops the run: those need another thread and are not modelled.
    held: set[int] = set()
    def wait(em):
        h = em.reg('rcx')
        hd = md.handles.get(h)
        if hd is None or hd.type_name != 'Semaphore' or h in held:
            em._halt('WaitForSingleObject(%#x): %s (not a free semaphore; another thread would be needed)'
                     % (h, 'held semaphore' if h in held else (hd.type_name if hd else 'handle not in the dump')))
            return
        held.add(h)
        em.reg('rax', 0)
    def release(em):
        h, n = em.reg('rcx'), em.reg('rdx') & 0xFFFFFFFF
        if h not in held or n != 1 or em.reg('r8'):
            em._halt('ReleaseSemaphore(%#x, %d) outside the lock model' % (h, n))
            return
        held.discard(h)
        em.reg('rax', 1)
    e.import_handlers['WaitForSingleObject'] = wait
    e.import_handlers['ReleaseSemaphore'] = release
    e.provenance['semaphores'] = 'semaphores used as locks modelled as uncontended binary locks (any other wait stops the run)'
    e.provenance['locks'] ='Enter/Leave/TryEnterCriticalSection modelled as uncontended (one emulated thread)'
    # Substitution 1: stub 0x1414D7080 (relocated body 0x144A59F40, class ordinary, 40 instructions, read 2026-11-26): (table, &ref, value)
    # over 40 entries of {ref (u16 index, u32 id), i32 value} at table + 0x14: the first entry holding the ref keeps the smaller value;
    # failing that, the first empty entry (SquadRef_Invalid) takes the ref and the value. Limit: the model is checked only through this run's
    # end state, not instruction by instruction.
    inv_idx = struct.unpack('<H', e.read(0x14351AE30, 2))[0]
    inv_id = struct.unpack('<I', e.read(0x14351AE34, 4))[0]
    def keep_min(em):
        tab, key, val = em.reg('rcx'), em.reg('rdx'), em.reg('r8') & 0xFFFFFFFF
        val_s = val - (1 << 32) if val >> 31 else val
        k_idx, k_id = struct.unpack_from('<HxxI', em.read(key, 8))
        for i in range(40):
            a = tab + 0x14 + 12 * i
            e_idx, e_id, e_val = struct.unpack('<HxxIi', em.read(a, 12))
            match = (e_id == 0) if k_id == 0 else (e_idx == k_idx and e_id == k_id)
            if match:
                if val_s < e_val: em.write(a + 8, struct.pack('<i', val_s))
                return
            empty = (e_id == 0) if inv_id == 0 else (e_idx == inv_idx and e_id == inv_id)
            if empty:
                em.write(a, em.read(key, 8))
                em.write(a + 8, struct.pack('<i', val_s))
                return
    e.replace(0x1414D7080, keep_min)
    # Substitution 2: stub 0x1414E1E70 (relocated body 0x144A980A0, ordinary, 33 instructions, read 2026-11-26): (table, &ref, value) over
    # 20 entries of {ref, i32 value} from the table's start: the first entry with an empty ref (SquadRef_Invalid) and value 0 takes the ref
    # and the value; no entry, no change. Same limit as substitution 1.
    def first_free(em):
        tab, key, val = em.reg('rcx'), em.reg('rdx'), em.reg('r8') & 0xFFFFFFFF
        for i in range(20):
            a = tab + 12 * i
            e_idx, e_id, e_val = struct.unpack('<HxxIi', em.read(a, 12))
            empty = (e_id == 0) if inv_id == 0 else (e_idx == inv_idx and e_id == inv_id)
            if empty and e_val == 0:
                em.write(a, em.read(key, 8))
                em.write(a + 8, struct.pack('<I', val))
                return
    e.replace(0x1414E1E70, first_free)
    e.provenance['substitution 0x1414E1E70'] = 'relocated body 0x144A980A0 modelled from its disassembly (insert at the first empty entry with value 0)'
    e.provenance['substitution 0x1414D7080'] = 'relocated body 0x144A59F40 modelled from its disassembly (keep the minimum per ref, insert at the first empty entry)'
    for imp in ('qsort',):  # deterministic CRT functions run as the dump's own code
        print('import %s -> %#x (dump)' % (imp, e.route_import_to_minidump(imp)))
    gen = struct.unpack('<Q', e.read(GEN_PTR, 8))[0]
    words = struct.unpack('<4I', e.read(gen, 16))
    print('generator at entry: %08x %08x %08x %08x %s' % (*words, 'equal to the logged state' if words == AT_ENTRY else 'DIFFERENT from the log'))

    calls: list[tuple[str, int, int]] = []
    def rec(kind):
        def f(em):
            ret = struct.unpack('<Q', em.read(em.reg('rsp'), 8))[0]
            bound = struct.unpack('<I', em.read(em.reg('rcx'), 4))[0] if kind == 'Below' else -1
            calls.append((kind, ret, bound))
        return f
    e.on(BELOW, rec('Below'))
    e.on(NEXT, rec('Next'))
    e.on(FLOAT, rec('Float'))
    # Random_ShuffleMsvc (0x140F62140, (first, last) of u32): each call's caller, array and contents at entry, for the host port check
    shuffles: list[tuple[int, int, int, int, bytes]] = []  # (return site, first, count, generator calls so far, contents)
    def shuf(em):
        first, last = em.reg('rcx'), em.reg('rdx')
        ret = struct.unpack('<Q', em.read(em.reg('rsp'), 8))[0]
        shuffles.append((ret, first, (last - first) // 4, len(calls), em.read(first, last - first) if last > first else b''))
    e.on(0x140F62140, shuf)
    # FUN_140F9AB20 (a layer's club list: build, shuffle, cursor +0x20 = 0): its layer word [rcx]; FUN_140F9C0A0 (a layer's batch): its arguments
    builds: list[tuple[int, int, int]] = []
    e.on(0x140F9AB20, lambda em: builds.append((struct.unpack('<i', em.read(em.reg('rcx'), 4))[0], em.reg('rcx'), len(calls))))
    batches: list[tuple[int, ...]] = []
    e.on(0x140F9C0A0, lambda em: batches.append((em.reg('rcx'), em.reg('rdx'), em.reg('r8'), em.reg('r9'), len(calls))))
    # EditData before FUN_140F31E50 (at FUN_140F1DEB0's return site) and at the end: what the pass leaves in EditData
    owner = struct.unpack('<Q', md.read(0x143705E10, 8))[0]
    edit = struct.unpack('<Q', md.read(owner + 0x48, 8))[0]
    EDIT_SIZE = 25653352
    snap: dict[str, bytes] = {}
    writers: collections.Counter = collections.Counter()  # (pc, region, field) of EditData writes during FUN_140F31E50
    def write_hook(uc, access, addr, size, value, ud):
        x = addr - edit
        region, f = ('player', x % 0x17C) if x < 0xADF4BC else (('team', (x - 0xADF4BC) % 0x690) if x < 0xADF4BC + 0x2EE * 0x690 else ('other', x))
        writers[(uc.reg_read(pesemu.UC_X86_REG_RIP), region, f)] += 1
    def before_31e50(em):
        snap.setdefault('before', em.read(edit, EDIT_SIZE))
        if '--writers' in sys.argv: em.mu.hook_add(pesemu.UC_HOOK_MEM_WRITE, write_hook, begin=edit, end=edit + EDIT_SIZE - 1)
    e.on(0x140F6859A, before_31e50)
    marks: list[tuple[str, int]] = []
    for site, name in PASSES.items():
        e.on(site, lambda em, name=name: marks.append((name, len(calls))))

    r = e.call(0x140F68300, max_insns=opt('--max', MAX_INSNS))
    print('MLSetup_TransferSteps_Run: %s, %d instructions' % (r.stop, r.instructions))
    print('  heap: top %#x of %#x, %d blocks live' % (e.heap_top - pesemu.HEAP, pesemu.HEAP_SIZE, len(e._sizes)))
    if not r.ok:  # where it stopped: rip and the .text return addresses on the stack (innermost first)
        rsp = e.reg('rsp')
        top = pesemu.STACK + pesemu.STACK_SIZE - 0x10000
        stack = struct.unpack('<%dQ' % ((top - rsp) // 8), e.read(rsp, top - rsp))
        print('  rip %#x, rsp %#x, text addresses on the stack (innermost first): %s' % (e.reg('rip'), rsp,
              ' '.join('%#x' % q for q in stack if 0x140001000 <= q < 0x142530000)))
    words = struct.unpack('<4I', e.read(gen, 16))
    print('generator at the end: %08x %08x %08x %08x %s' % (*words, 'EQUAL to probe 65b after FUN_140F31E50' if words == AFTER_31E50 else 'different'))
    adv = sum(1 for k, _, b in calls if not (k == 'Below' and b == 0))
    print('generator calls %d, advances %d (Below(0) calls %d)' % (len(calls), adv, sum(1 for k, _, b in calls if k == 'Below' and b == 0)))
    prev = 0
    for name, n in marks:
        print('  after %-16s calls so far %d (+%d)' % (name, n, n - prev))
        prev = n
    by_site = collections.Counter((k, ret) for k, ret, _ in calls)
    for (k, ret), n in sorted(by_site.items(), key=lambda x: -x[1]):
        bounds = collections.Counter(b for kk, rr, b in calls if kk == k and rr == ret)
        print('  %-5s return %#x: %d calls, bounds %s' % (k, ret, n, dict(bounds.most_common(6))))
    for layer, obj, before in builds: print('  layer list build: layer %d, object %#x, generator calls before %d' % (layer, obj, before))
    for b in batches: print('  FUN_140F9C0A0(%#x, %#x, %#x, %#x), generator calls before %d' % b)
    if 'before' in snap:
        a, b = snap['before'], e.read(edit, EDIT_SIZE)
        if '--save-edit' in sys.argv:  # EditData at FUN_140F31E50's entry and at TransferSteps' end (emulated), for the host's tests
            out = sys.argv[sys.argv.index('--save-edit') + 1]
            open(out + '_31e50_in.bin', 'wb').write(a)
            open(out + '_ts_out.bin', 'wb').write(b)
        diffs: list[list[int]] = []  # [start, end) runs of changed bytes, runs closer than 8 bytes merged
        for blk in range(0, EDIT_SIZE, 0x1000):
            if a[blk:blk + 0x1000] == b[blk:blk + 0x1000]: continue
            for m in range(blk, min(blk + 0x1000, EDIT_SIZE)):
                if a[m] == b[m]: continue
                if diffs and m - diffs[-1][1] < 8: diffs[-1][1] = m + 1
                else: diffs.append([m, m + 1])
        print('EditData bytes changed by FUN_140F31E50: %d ranges, %d bytes' % (len(diffs), sum(j - i for i, j in diffs)))
        with open('private-reference/oracle/scratch/ts65b_31e50_editdiff.txt', 'w') as f:
            for i, j in diffs: f.write('%#x %#x %s %s\n' % (i, j - i, a[i:j].hex(), b[i:j].hex()))
        for i, j in diffs[:30]: print('  +%#x len %d' % (i, j - i))
    for (pc, region, f), n in sorted(writers.items(), key=lambda x: -x[1])[:40]:
        print('  write at pc %#x: %s +%#x, %d times' % (pc, region, f, n))
    print('Random_ShuffleMsvc calls: %d' % len(shuffles))
    with open('private-reference/oracle/scratch/ts65b_shuffles.txt', 'w') as f:
        for ret, first, n, before, data in shuffles:
            after = e.read(first, 4 * n) if n else b''
            f.write('%#x %#x %d %d %s %s\n' % (ret, first, n, before, data.hex(), after.hex()))
            print('  from %#x: %d elements at %#x, generator calls before %d' % (ret, n, first, before))
    if '--daystep' in sys.argv and r.ok:
        # Diagnostic continuation (2026-11-26): ML_DayStep_Outer's MLMode_DailyComponentsStep (0x140F67630, called at 0x141300A2D before
        # the EventDriver call that reaches BuildSeason), on the memory MLSetup_TransferSteps_Run leaves. Its component comes through a weak
        # handle: FUN_140F16A50(&h) (global 0x1436FCDA8), FUN_140EDF7C0 (alive: [h]+0x10 == 0 and [h]+8 != 0), FUN_140EDF9C0 ([h]+8).
        # Limit: ML_DayStep_Outer's earlier steps on the creation day (team clears, the calendar fill, ...) are not run first.
        S0 = (0x2FCD83AD, 0x6E4686F0, 0x7A77A25F, 0xBD26F325)  # run65b.log, BuildSeason entry (thread 0x21C0)
        n0 = len(calls)
        h = e.alloc(16)
        r1 = e.call(0x140F16A50, h)
        hobj = struct.unpack('<Q', e.read(h, 8))[0]
        comp = struct.unpack('<Q', e.read(hobj + 8, 8))[0] if hobj else 0
        alive = bool(hobj) and e.read(hobj + 0x10, 1) == b'\0' and comp != 0
        print('daystep: handle %s, object %#x, component %#x, alive %s' % (r1.stop, hobj, comp, alive))
        if alive:
            r2 = e.call(0x140F67630, comp, max_insns=opt('--max', MAX_INSNS))
            words = struct.unpack('<4I', e.read(gen, 16))
            print('MLMode_DailyComponentsStep: %s; generator %08x %08x %08x %08x %s; calls %d' % (
                r2.stop, *words, 'EQUAL to S0' if words == S0 else 'different from S0', len(calls) - n0))
            for (k, ret), n in collections.Counter((k, ret) for k, ret, _ in calls[n0:]).most_common():
                print('  %-5s return %#x: %d calls, bounds %s' % (k, ret, n, sorted({b for kk, rr, b in calls[n0:] if kk == k and rr == ret})[:8]))
            if not r2.ok:
                rsp = e.reg('rsp')
                top = pesemu.STACK + pesemu.STACK_SIZE - 0x10000
                st = struct.unpack('<%dQ' % ((top - rsp) // 8), e.read(rsp, top - rsp))
                print('  rip %#x, stack text addresses: %s' % (e.reg('rip'), ' '.join('%#x' % q for q in st if 0x140001000 <= q < 0x142530000)))
    open('private-reference/oracle/scratch/ts65b_calls.txt', 'w').write(''.join('%s %#x %d\n' % c for c in calls))


if __name__ == '__main__':
    main()
