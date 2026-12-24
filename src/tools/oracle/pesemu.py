"""pesemu: run single functions of the pinned PES2021.exe under Unicorn on captured state (research oracle; never linked by src/).

Generalised from src/tools/oracles/emu_autoselect.py. The rules it enforces:
  - Memory comes from three sources only: the exe file image (code, .rdata, the file-initial .data), captures (dumps and snapshots, mapped
    at their own addresses) and values defined explicitly with the evidence behind them (`define`, kept in `provenance`).
  - A read of memory nobody established (an uncaptured .bss byte, an undefined byte of a synthetic object, an unmapped address) stops the
    run and is reported. No default is invented.
  - Imports are stubs: the C runtime functions whose behaviour the C standard fixes are carried out (memset, memcpy, memmove, memcmp);
    any other import stops the run unless the spec supplies a handler with its own justification.
  - Floating point: Unicorn starts with MXCSR 0x1F80 (all exceptions masked, round to nearest), which is the Windows x64 ABI's specified
    default. It is not a captured value; `fp_note` says so in every result.
  - Relocated (.impdata) code: the section is mapped without execute permission, so a fetch from it faults before anything there is
    translated. Only the ordinary relocated bodies of db/relocated_ordinary.tsv (src/tools/classify_relocated.py: bodies the protector
    moved byte for byte, bounded by recursive descent) get execute permission, and only when the exe's SHA-256 equals PINNED_SHA256 and
    the allowlist's own header, and each body's bytes match its sha256. Every block executed in .impdata must start on an instruction
    start of one allowlisted body and lie wholly inside its decoded instructions; a body's bytes are re-hashed in memory the first time
    it is entered in each call, and a write into an allowlisted body stops the run. Anything else stops the run with the reason (user
    decision 2026-11-28; protector material is never executed, CLAUDE.md hard rule). A fetch from an executable page that is not an
    allowlisted instruction start is refused in the block hook before the block runs.

Output of a call: a Result with the stop reason and a footprint (bytes read and written per named region, functions entered, imports,
provenance of every defined value that was read, relocated bodies entered). Nothing is written to disk by this module.
"""
from __future__ import annotations

import bisect
import hashlib
import os
import math
import struct
import time
from dataclasses import dataclass, field

from unicorn import (Uc, UcError, UC_ARCH_X86, UC_MODE_64, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_UNMAPPED, UC_HOOK_CODE,
                     UC_HOOK_BLOCK, UC_HOOK_MEM_FETCH_PROT, UC_PROT_READ, UC_PROT_WRITE, UC_PROT_ALL)
from unicorn.x86_const import (UC_X86_REG_RSP, UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_RIP,
                               UC_X86_REG_RAX, UC_X86_REG_GS_BASE, UC_X86_REG_XMM0, UC_X86_REG_XMM1)

PAGE = 0x1000
IMAGE_BASE = 0x140000000
ARG_REGS = (UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_R8, UC_X86_REG_R9)
# Synthetic areas (outside any address the game used in the captures)
STACK, STACK_SIZE = 0x6F0020000000, 0x200000
RET_GUARD = 0x6F0030000000
STUBS = 0x6F0040000000
TEB = 0x6F0050000000
HEAP, HEAP_SIZE = 0x6F0060000000, 0x8000000
SYNTH = 0x6F0100000000  # synthetic objects, one page-aligned block each
PINNED_SHA256 = '58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9'  # FINDINGS.md, pinned exe
ALLOWLIST = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'db', 'relocated_ordinary.tsv')
_SHA_CACHE: dict[tuple, str] = {}


def _file_sha256(path: str, data: bytes) -> str:
    st = os.stat(path)
    k = (os.path.realpath(path), st.st_size, st.st_mtime_ns)
    if k not in _SHA_CACHE: _SHA_CACHE[k] = hashlib.sha256(data).hexdigest()
    return _SHA_CACHE[k]


def _al(x: int) -> int:
    return (x + PAGE - 1) & ~(PAGE - 1)


class Intervals:
    """Disjoint half-open intervals with a name, searchable by address."""

    def __init__(self) -> None:
        self.lo: list[int] = []
        self.items: list[tuple[int, int, str]] = []

    def add(self, lo: int, hi: int, name: str) -> None:
        i = bisect.bisect_left(self.lo, lo)
        self.lo.insert(i, lo)
        self.items.insert(i, (lo, hi, name))

    def find(self, a: int) -> tuple[int, int, str] | None:
        i = bisect.bisect_right(self.lo, a) - 1
        if i >= 0 and self.items[i][0] <= a < self.items[i][1]:
            return self.items[i]
        return None

    def remove_range(self, lo: int, hi: int) -> None:
        """Cut [lo, hi) out of every interval (used when a capture covers part of an unknown range)."""
        out = []
        for a, b, n in self.items:
            if b <= lo or a >= hi:
                out.append((a, b, n))
                continue
            if a < lo: out.append((a, lo, n))
            if b > hi: out.append((hi, b, n))
        self.items = sorted(out)
        self.lo = [x[0] for x in self.items]


@dataclass
class Footprint:
    reads: dict[str, set[int]] = field(default_factory=dict)    # region -> offsets read
    writes: dict[str, set[int]] = field(default_factory=dict)   # region -> offsets written
    functions: set[int] = field(default_factory=set)            # .pdata starts entered
    imports: dict[str, int] = field(default_factory=dict)       # import name -> calls carried out
    defined_reads: set[str] = field(default_factory=set)        # provenance keys of defined values that were read
    file_data_reads: set[int] = field(default_factory=set)      # .data bytes read from the file image (no runtime capture over them)
    relocated: set[int] = field(default_factory=set)            # allowlisted .impdata bodies entered (body entry addresses)


@dataclass
class Result:
    ok: bool
    stop: str               # 'returned' or the reason the run stopped
    rax: int
    xmm0: int
    instructions: int
    footprint: Footprint
    fp_note: str = 'MXCSR 0x1F80 (Windows x64 ABI default, not captured)'


class Emu:
    def __init__(self, exe_path: str, footprint: bool = True, allowlist: str | None = ALLOWLIST) -> None:
        """footprint=False: no per-access recording (much faster); the stop rules still hold, through hooks limited to the unknown
        ranges (re-installed at each call) and to .impdata. allowlist=None: no relocated body is executable."""
        self.track = footprint
        self._range_hooks: list = []
        self.X = open(exe_path, 'rb').read()
        X = self.X
        pe = struct.unpack_from('<I', X, 0x3C)[0]
        ns, oh = struct.unpack_from('<HH', X, pe + 6)[0], struct.unpack_from('<H', X, pe + 20)[0]
        assert struct.unpack_from('<Q', X, pe + 24 + 24)[0] == IMAGE_BASE
        self.secs = [struct.unpack_from('<8sIIIIIIHHI', X, pe + 24 + oh + 40 * i) for i in range(ns)]
        self.mu = Uc(UC_ARCH_X86, UC_MODE_64)
        self.mapped: set[int] = set()
        self.regions = Intervals()   # named regions for the footprint
        self.unknown = Intervals()   # bytes nobody established: reading one stops the run
        self.file_data = Intervals()  # .data from the file image (initial values, flagged when read)
        self.relocated = Intervals()  # .impdata: not executable except the allowlisted bodies
        self.provenance: dict[str, str] = {}
        self.defined = Intervals()   # defined values (provenance key per interval)
        self.bodies = Intervals()     # allowlisted relocated bodies [lo, hi), name = body entry
        self._body: dict[int, tuple] = {}  # entry -> (lo, hi, sha256, {instruction start: length})
        self._exec_pages: set[int] = set()
        self.relocated_note = self._open_bodies(exe_path, allowlist)
        self._map(IMAGE_BASE, PAGE)
        self.mu.mem_write(IMAGE_BASE, X[:PAGE])  # PE header: CRT jump tables are RVAs from the image base
        for s in self.secs:
            name = s[0].rstrip(b'\0').decode()
            va, vs, rs, rp = IMAGE_BASE + s[2], s[1], s[3], s[4]
            if name == '.impdata':  # never executable, except the pages of allowlisted bodies (mapped as separate regions: no splits)
                p0, p1 = va // PAGE, (va + _al(max(vs, rs))) // PAGE
                k = p0
                while k < p1:
                    x = k in self._exec_pages
                    e = k
                    while e < p1 and (e in self._exec_pages) == x: e += 1
                    self.mu.mem_map(k * PAGE, (e - k) * PAGE, UC_PROT_ALL if x else UC_PROT_READ | UC_PROT_WRITE)
                    k = e
                self.mapped.update(range(p0, p1))
            else:
                self._map(va, _al(max(vs, rs)))
            self.mu.mem_write(va, X[rp:rp + min(rs, vs or rs)])
            self.regions.add(va, va + max(vs, rs), name)
            if vs > rs: self.unknown.add(va + rs, va + vs, name + ' (uninitialised, not captured)')
            if name == '.data': self.file_data.add(va, va + min(rs, vs), '.data file image')
            if name == '.impdata': self.relocated.add(va, va + max(vs, rs), '.impdata')
        self.functions = self._pdata()
        self._fstarts = [f[0] for f in self.functions]
        # stack, return guard, thread block (StackBase +8, StackLimit +0x10, Self +0x30: __chkstk reads gs:[0x10])
        self._map(STACK, STACK_SIZE)
        self._map(RET_GUARD, PAGE)
        self.mu.mem_write(RET_GUARD, b'\xf4')
        self._map(TEB, PAGE)
        self.mu.mem_write(TEB + 8, struct.pack('<QQ', STACK + STACK_SIZE, STACK))
        self.mu.mem_write(TEB + 0x30, struct.pack('<Q', TEB))
        self.mu.reg_write(UC_X86_REG_GS_BASE, TEB)
        self.unknown.add(TEB, TEB + 8, 'thread block')
        self.unknown.add(TEB + 0x18, TEB + 0x30, 'thread block')
        self.unknown.add(TEB + 0x38, TEB + PAGE, 'thread block')
        self.regions.add(STACK, STACK + STACK_SIZE, 'stack')
        self._map(HEAP, HEAP_SIZE)
        self.regions.add(HEAP, HEAP + HEAP_SIZE, 'heap')
        self.heap_top = HEAP
        self._sizes: dict[int, int] = {}
        self._free: dict[int, list[int]] = {}
        self._synth_top = SYNTH
        self.import_handlers: dict[str, callable] = {'memset': _memset, 'memcpy': _memcpy, 'memmove': _memcpy, 'memcmp': _memcmp,
                                                      'powf': _powf_standard_cases, 'ceilf': _ceilf}
        self.replaced: dict[int, callable] = {}
        self.refused: list[tuple] = []  # import calls a handler refused (argument values outside what it models)
        self._wire_imports()
        self.fp = Footprint()
        self._stop: str | None = None
        self._count = 0
        mu = self.mu
        mu.hook_add(UC_HOOK_MEM_UNMAPPED, self._on_unmapped)
        mu.hook_add(UC_HOOK_CODE, self._on_stub, begin=STUBS, end=STUBS + 0xFFFF)
        self._verified: set[int] = set()   # bodies whose bytes were re-hashed in this call
        self._ok_blocks: set[tuple[int, int]] = set()
        for lo, hi, _ in self.relocated.items:
            mu.hook_add(UC_HOOK_MEM_FETCH_PROT, self._on_fetch_prot, begin=lo, end=hi - 1)
            mu.hook_add(UC_HOOK_MEM_WRITE, self._on_code_write, begin=lo, end=hi - 1)
        if self.track:
            mu.hook_add(UC_HOOK_MEM_READ, self._on_read)
            mu.hook_add(UC_HOOK_MEM_WRITE, self._on_write)
            mu.hook_add(UC_HOOK_BLOCK, self._on_block)
        else:
            for lo, hi, _ in self.relocated.items: mu.hook_add(UC_HOOK_BLOCK, self._on_block, begin=lo, end=hi - 1)

    def _open_bodies(self, exe_path: str, allowlist: str | None) -> str:
        """Read the allowlist and check identities (before .impdata is mapped); fills bodies and the pages to map executable.
        Returns a note (why nothing was opened, or how many bodies were)."""
        if not allowlist or not os.path.exists(allowlist): return 'no relocated allowlist: .impdata not executable'
        sha = _file_sha256(exe_path, self.X)
        lines = open(allowlist, encoding='utf-8').read().splitlines()
        if sha != PINNED_SHA256 or not lines or ('exe sha256 %s' % sha) not in lines[0]:
            return 'exe sha256 %s does not match the pinned exe and the allowlist header: .impdata not executable' % sha
        rows = []
        for line in lines:
            if not line or line.startswith('#'): continue
            c = line.split('\t')
            body, stub, lo, hi = (int(x, 16) for x in c[:4])
            lens = [int(ch, 16) for ch in c[6]]
            starts, a = {}, lo
            for n in lens:
                starts[a] = n
                a += n
            o = self._file_off(lo)
            if a != hi or len(lens) != int(c[4]) or o is None or hashlib.sha256(self.X[o:o + hi - lo]).hexdigest() != c[5]:
                return 'allowlist body %#x does not match the exe bytes: .impdata not executable' % body
            rows.append((body, lo, hi, c[5], starts))
        for body, lo, hi, h, starts in rows:
            self.bodies.add(lo, hi, body)
            self._body[body] = (lo, hi, h, starts)
            self._exec_pages.update(range(lo // PAGE, _al(hi) // PAGE))
        return '%d allowlisted relocated bodies executable' % len(rows)

    def _relocated_block_ok(self, addr: int, size: int) -> str | None:
        """None when [addr, addr + size) is a run of decoded instructions of one allowlisted body starting at an instruction start."""
        b = self.bodies.find(addr)
        if b is None: return 'relocated code at %#x refused: not inside an allowlisted ordinary body' % addr
        body = b[2]
        lo, hi, h, starts = self._body[body]
        if body not in self._verified:
            if hashlib.sha256(bytes(self.mu.mem_read(lo, hi - lo))).hexdigest() != h:
                return 'relocated body %#x refused: its bytes in memory differ from the allowlist sha256' % body
            self._verified.add(body)
        self.fp.relocated.add(body)
        if (addr, size) in self._ok_blocks: return None
        a, end = addr, addr + max(size, 1)
        while a < end:
            n = starts.get(a)
            if n is None:
                return 'relocated code at %#x refused: %#x is not an instruction start of body %#x' % (addr, a, body)
            a += n
        if a != end and size: return 'relocated block %#x+%#x refused: does not end on an instruction of body %#x' % (addr, size, body)
        self._ok_blocks.add((addr, size))
        return None

    def _on_fetch_prot(self, uc, acc, addr, size, val, ud) -> bool:
        self._halt('relocated code at %#x refused: .impdata page not executable (no allowlisted body there)' % addr)
        return False

    def _on_code_write(self, uc, acc, addr, size, val, ud) -> None:
        for a in (addr, addr + size - 1):
            b = self.bodies.find(a)
            if b:
                self._verified.discard(b[2])
                self._halt('write into allowlisted relocated body %#x at %#x (rip %#x)' % (b[2], a, uc.reg_read(UC_X86_REG_RIP)))
                return

    def _install_range_hooks(self) -> None:
        """Fast mode: read and write hooks over the current unknown ranges only."""
        for h in self._range_hooks: self.mu.hook_del(h)
        self._range_hooks = []
        for lo, hi, _ in self.unknown.items:
            self._range_hooks.append(self.mu.hook_add(UC_HOOK_MEM_READ, self._on_read, begin=lo, end=hi - 1))
            self._range_hooks.append(self.mu.hook_add(UC_HOOK_MEM_WRITE, self._on_write, begin=lo, end=hi - 1))

    # ---- memory sources -------------------------------------------------------------------------------------------------------------
    def _map(self, lo: int, size: int) -> list[int]:
        """Maps the pages under [lo, lo + size); returns the pages that were not mapped before."""
        new = []
        pg, end = lo // PAGE, (lo + size + PAGE - 1) // PAGE
        while pg < end:
            if pg in self.mapped:
                pg += 1
                continue
            s = pg
            while pg < end and pg not in self.mapped:
                self.mapped.add(pg)
                new.append(pg)
                pg += 1
            self.mu.mem_map(s * PAGE, (pg - s) * PAGE)
        return new

    def _mark_slack(self, new_pages: list[int], lo: int, hi: int, name: str) -> None:
        """Fail closed on page slack: bytes of newly mapped pages outside [lo, hi) hold nothing the capture established (2026-11-29:
        probe 66's record dump ended mid-page and the tracked-player table after it read as zero without a stop)."""
        for pg in new_pages:
            a, b = pg * PAGE, (pg + 1) * PAGE
            if a < lo: self.unknown.add(a, min(b, lo), name + ' (page slack, not captured)')
            if b > hi: self.unknown.add(max(a, hi), b, name + ' (page slack, not captured)')

    def load(self, name: str, va: int, data: bytes) -> None:
        """A capture: bytes the game held at va at one moment. Overrides the file image and clears unknown bytes under it."""
        new = self._map(va, len(data))
        self.mu.mem_write(va, data)
        self._mark_slack(new, va, va + len(data), name)
        self.unknown.remove_range(va, va + len(data))
        self.file_data.remove_range(va, va + len(data))
        if not self.regions.find(va): self.regions.add(va, va + len(data), name)
        for slot, stub in self.iat:  # a runtime capture holds the loader's import targets (DLL addresses): keep the stubs
            if va <= slot < va + len(data): self.mu.mem_write(slot, struct.pack('<Q', stub))

    def define(self, va: int, data: bytes, key: str, evidence: str) -> None:
        """A value established by evidence other than a capture (a read of the code that writes it, an ABI rule). Reads are tracked."""
        new = self._map(va, len(data))
        self.mu.mem_write(va, data)
        self._mark_slack(new, va, va + len(data), key)
        self.unknown.remove_range(va, va + len(data))
        self.file_data.remove_range(va, va + len(data))
        self.provenance[key] = evidence
        self.defined.add(va, va + len(data), key)

    def synthetic(self, name: str, size: int) -> int:
        """A synthetic object (e.g. an owner the dump does not hold): every byte unknown until defined."""
        va = self._synth_top
        self._synth_top += _al(size) + PAGE
        self._map(va, size)
        self.unknown.add(va, va + size, name + ' (synthetic, undefined)')
        self.regions.add(va, va + size, name)
        return va

    def alloc(self, size: int, align: int = 16) -> int:
        """Bump allocation with exact-size reuse of freed blocks (deterministic: last freed, first reused). Blocks are zeroed."""
        n = (max(size, 1) + 15) // 16 * 16
        free = self._free.get(n)
        p = next((q for q in reversed(free) if q % align == 0), None) if free else None
        if p is not None:
            free.remove(p)
        else:
            p = (self.heap_top + align - 1) // align * align
            if p + n > HEAP + HEAP_SIZE:  # stop the run explicitly (an exception inside a Unicorn hook would be lost)
                if self._stop is None: self._stop = 'pesemu heap exhausted (%#x bytes live or never freed)' % HEAP_SIZE
                self.mu.emu_stop()
                return 0
            self.heap_top = p + n
        self._sizes[p] = n
        self.mu.mem_write(p, b'\0' * n)
        return p

    def free(self, p: int) -> None:
        """Return a block alloc gave; any other pointer (a dump heap object, null) is ignored."""
        n = self._sizes.pop(p, None)
        if n is not None: self._free.setdefault(n, []).append(p)

    def read(self, va: int, n: int) -> bytes:
        self._ensure(va, n)
        return bytes(self.mu.mem_read(va, n))

    def write(self, va: int, data: bytes) -> None:
        self._ensure(va, len(data))
        self.mu.mem_write(va, data)

    # ---- code replacement -----------------------------------------------------------------------------------------------------------
    def replace(self, va: int, fn) -> None:
        """Replace the function at va with fn(emu) (which sets rax as needed); the replacement returns to the caller."""
        self.replaced[va] = fn
        self.mu.hook_add(UC_HOOK_CODE, self._on_replaced, begin=va, end=va)

    def on(self, va: int, fn) -> None:
        """Call fn(emu) when execution reaches va (observation only; execution continues)."""
        self.mu.hook_add(UC_HOOK_CODE, lambda uc, a, size, ud: fn(self), begin=va, end=va)

    def replace_allocator(self) -> None:
        """The game allocator (0x1403FB240 wrapper (size, align), 0x1403FB410 core (&kind, size, align), frees 0x1403FB5B0 and
        0x1403FB2E0) as a deterministic bump allocator. Addresses change; values do not (a stated substitution)."""
        def a_wrap(e): e.reg('rax', e.alloc(e.reg('rcx'), max(16, e.reg('rdx') or 16)))
        def a_core(e): e.reg('rax', e.alloc(e.reg('rdx'), max(16, e.reg('r8') or 16)))
        self.replace(0x1403FB240, a_wrap)
        self.replace(0x1403FB410, a_core)
        self.replace(0x1403FB5B0, lambda e: e.free(e.reg('rdx')))  # (&kind, ptr)
        self.replace(0x1403FB2E0, lambda e: e.free(e.reg('rcx')))  # (ptr)
        self.provenance['allocator'] = ('game allocator replaced by a bump allocator with exact-size reuse of freed blocks (addresses only; '
                                        'the game\'s own addresses and reuse order differ)')

    def reg(self, name: str, value: int | None = None) -> int:
        r = {'rax': UC_X86_REG_RAX, 'rcx': UC_X86_REG_RCX, 'rdx': UC_X86_REG_RDX, 'r8': UC_X86_REG_R8, 'r9': UC_X86_REG_R9,
             'rsp': UC_X86_REG_RSP, 'rip': UC_X86_REG_RIP}[name]
        if value is not None: self.mu.reg_write(r, value)
        return self.mu.reg_read(r)

    def _on_replaced(self, uc, addr, size, ud) -> None:
        self.replaced[addr](self)
        sp = uc.reg_read(UC_X86_REG_RSP)
        uc.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', bytes(uc.mem_read(sp, 8)))[0])
        uc.reg_write(UC_X86_REG_RSP, sp + 8)

    # ---- imports ----------------------------------------------------------------------------------------------------------------------
    def _file_off(self, va: int) -> int | None:
        r = va - IMAGE_BASE
        for s in self.secs:
            if s[2] <= r < s[2] + max(s[1], s[3]) and r - s[2] < s[3]:
                return s[4] + r - s[2]
        return None

    def _wire_imports(self) -> None:
        X = self.X
        # The program's own import table: 0x14252F000..0x142531000, slots holding hint/name RVAs in the file (filled at start-up). The PE
        # data directory 12 points elsewhere (the start-up protector's table in .tls$), which is not used here.
        iat_rva, iat_size = 0x252F000, 0x2000
        self._map(STUBS, 0x10000)
        self.mu.mem_write(STUBS, b'\xc3' * 0x10000)
        self.stub_name: dict[int, str] = {}
        self.iat: list[tuple[int, int]] = []
        for k, a in enumerate(range(IMAGE_BASE + iat_rva, IMAGE_BASE + iat_rva + iat_size, 8)):
            o = self._file_off(a)
            v = struct.unpack_from('<Q', X, o)[0] if o is not None else 0
            if v == 0 or v >> 63 or v >= IMAGE_BASE: continue
            no = self._file_off(IMAGE_BASE + v)
            if no is None: continue
            self.stub_name[STUBS + 2 * k] = X[no + 2:no + 64].split(b'\0')[0].decode(errors='replace')
            self.mu.mem_write(a, struct.pack('<Q', STUBS + 2 * k))
            self.iat.append((a, STUBS + 2 * k))
            self.unknown.remove_range(a, a + 8)

    def _on_stub(self, uc, addr, size, ud) -> None:
        nm = self.stub_name.get(addr, '?')
        h = self.import_handlers.get(nm)
        if h is None:
            ret = struct.unpack('<Q', bytes(uc.mem_read(uc.reg_read(UC_X86_REG_RSP), 8)))[0]
            self._halt('import %s called from %#x (not modelled)' % (nm, ret))
            return
        if nm == 'sqrtf' and 0x80000000 < uc.reg_read(UC_X86_REG_XMM0) & 0xffffffff <= 0xff800000:  # the library then also sets errno and the FP control word
            self._halt('import sqrtf: negative argument')
            return
        self.fp.imports[nm] = self.fp.imports.get(nm, 0) + 1
        if h(self) is False:
            self._halt('import %s: handler refused these arguments' % nm)

    # ---- hooks --------------------------------------------------------------------------------------------------------------------------
    def _halt(self, why: str) -> None:
        if self._stop is None: self._stop = why
        self.mu.emu_stop()

    def _region_off(self, a: int) -> tuple[str, int]:
        r = self.regions.find(a)
        return (r[2], a - r[0]) if r else ('?', a)

    def _on_read(self, uc, acc, addr, size, val, ud) -> None:
        for a in (addr, addr + size - 1):
            u = self.unknown.find(a)
            if u:
                self._halt('read of %s at %#x (rip %#x)' % (u[2], a, uc.reg_read(UC_X86_REG_RIP)))
                return
        d = self.defined.find(addr)
        if d: self.fp.defined_reads.add(d[2])
        if self.file_data.find(addr): self.fp.file_data_reads.update(range(addr, addr + size))
        n, o = self._region_off(addr)
        self.fp.reads.setdefault(n, set()).update(range(o, o + size))

    def _on_write(self, uc, acc, addr, size, val, ud) -> None:
        n, o = self._region_off(addr)
        self.fp.writes.setdefault(n, set()).update(range(o, o + size))
        if self.unknown.find(addr): self.unknown.remove_range(addr, addr + size)  # written first: established by the code itself
        if self.file_data.find(addr): self.file_data.remove_range(addr, addr + size)

    def _on_unmapped(self, uc, acc, addr, size, val, ud) -> bool:
        md = getattr(self, 'minidump', None)
        if md is not None:
            if self._page_from_minidump(addr // PAGE * PAGE): return True
            self._halt('unmapped access at %#x (rip %#x): not captured in the minidump' % (addr, uc.reg_read(UC_X86_REG_RIP)))
            return False
        self._halt('unmapped access at %#x (rip %#x)' % (addr, uc.reg_read(UC_X86_REG_RIP)))
        return False

    def _page_from_minidump(self, pg: int) -> bool:
        """Map one page from the attached minidump; bytes of it the dump lacks become unknown (a read of one stops the run). False when
        the dump holds nothing of the page."""
        md = self.minidump
        pieces = md.ranges_in(pg, pg + PAGE)
        if not pieces: return False
        self._map(pg, PAGE)
        covered = pg
        for va, n in pieces:
            if va > covered: self.unknown.add(covered, va, 'minidump: not captured')
            self.mu.mem_write(va, md.read(va, n))
            covered = va + n
        if covered < pg + PAGE: self.unknown.add(covered, pg + PAGE, 'minidump: not captured')
        if not self.regions.find(pg): self.regions.add(pg, pg + PAGE, 'minidump')
        if not self.track: self._install_range_hooks()
        return True

    def _ensure(self, va: int, n: int) -> None:
        """For host-side reads and writes: map the dump's pages under [va, va + n) not mapped yet (MissingMemory-style error if absent)."""
        if getattr(self, 'minidump', None) is None: return
        for pg in range(va // PAGE, (va + max(n, 1) + PAGE - 1) // PAGE):
            if pg not in self.mapped and not self._page_from_minidump(pg * PAGE):
                raise RuntimeError('%#x: not mapped and not captured in the minidump' % (pg * PAGE))

    def attach_minidump(self, md) -> None:
        """Back every address the emulator has not mapped with a minidump (minidump.Minidump), page by page on first access. The exe's
        own sections stay mapped from the file; overlay a runtime range from the dump with load_from_minidump. An address the dump does
        not hold stops the run with that reason."""
        self.minidump = md
        self.provenance['minidump'] = 'unmapped memory from %s on demand' % md.path

    def route_import_to_minidump(self, name: str) -> int:
        """Run import `name` as the real function the dump's import slot points to (a DLL's code, captured in the dump), instead of a
        Python model. For deterministic library functions only (e.g. the CRT qsort, which calls back into game code). Returns the
        target address; recorded in the provenance."""
        slots = [slot for slot, stub in self.iat if self.stub_name.get(stub) == name]
        if not slots: raise KeyError('import %s not in the import table' % name)
        target = struct.unpack('<Q', self.minidump.read(slots[0], 8))[0]
        def jump(e, target=target):
            e.mu.reg_write(UC_X86_REG_RIP, target)
        self.import_handlers[name] = jump
        self.provenance['import ' + name] = 'real %s at %#x from the minidump import slot %#x' % (name, target, slots[0])
        return target

    def load_from_minidump(self, va: int, n: int, name: str) -> None:
        """Overlay [va, va + n) from the attached minidump as a capture (for example .data and .bss at the dump's moment). Raises
        minidump.MissingMemory when any byte is not captured."""
        self.load(name, va, self.minidump.read(va, n))

    def _on_block(self, uc, addr, size, ud) -> None:
        self._count += 1
        if self.relocated.find(addr):
            why = self._relocated_block_ok(addr, size)
            if why:
                self._halt(why)
                return
        i = bisect.bisect_right(self._fstarts, addr) - 1
        if i >= 0 and self.functions[i][0] == addr: self.fp.functions.add(addr)

    def _pdata(self) -> list[tuple[int, int]]:
        X = self.X
        pe = struct.unpack_from('<I', X, 0x3C)[0]
        er, es = struct.unpack_from('<II', X, pe + 24 + 0x70 + 3 * 8)
        o = self._file_off(IMAGE_BASE + er)
        return sorted((IMAGE_BASE + struct.unpack_from('<I', X, o + 12 * i)[0], IMAGE_BASE + struct.unpack_from('<I', X, o + 12 * i + 4)[0])
                      for i in range(es // 12))

    # ---- calls ---------------------------------------------------------------------------------------------------------------------------
    def call(self, fn: int, *args: int, max_insns: int = 0, timeout_us: int = 0) -> Result:
        """Call fn with the x64 Windows ABI (integer arguments; the fifth and later on the stack above the 0x20 home area).
        max_insns > 0 stops the run after that many instructions (Unicorn's own count, so it holds in fast mode too); 0 means no limit.
        timeout_us > 0 stops the run after that much wall-clock time (Unicorn's emu_start timeout, microseconds); 0 means none."""
        self.fp = Footprint()
        self._stop = None
        self._count = 0
        self._verified = set()
        if not self.track: self._install_range_hooks()
        sp = STACK + STACK_SIZE - 0x10000
        frame = struct.pack('<Q', RET_GUARD) + b'\0' * 0x20 + b''.join(struct.pack('<Q', a & (2**64 - 1)) for a in args[4:])
        self.mu.mem_write(sp, frame)
        for r, v in zip(ARG_REGS, args[:4]): self.mu.reg_write(r, v & (2**64 - 1))
        self.mu.reg_write(UC_X86_REG_RSP, sp)
        try:
            t0 = time.monotonic()
            self.mu.emu_start(fn, RET_GUARD, timeout=timeout_us, count=max_insns)
            if timeout_us and self._stop is None and self.mu.reg_read(UC_X86_REG_RIP) != RET_GUARD \
                    and (time.monotonic() - t0) * 1e6 >= timeout_us:
                self._stop = 'wall-clock timeout %d us reached' % timeout_us
        except UcError as e:
            if self._stop is None: self._stop = 'cpu error: %s at rip %#x' % (e, self.mu.reg_read(UC_X86_REG_RIP))
        ok = self._stop is None and self.mu.reg_read(UC_X86_REG_RIP) == RET_GUARD
        if not ok and self._stop is None and max_insns: self._stop = 'instruction limit %d reached' % max_insns
        return Result(ok, 'returned' if ok else (self._stop or 'stopped at %#x' % self.mu.reg_read(UC_X86_REG_RIP)),
                      self.mu.reg_read(UC_X86_REG_RAX), self.mu.reg_read(UC_X86_REG_XMM0), self._count, self.fp)


# ---- C runtime functions the C standard fixes -------------------------------------------------------------------------------------------
def _memset(e: Emu) -> None:
    e.write(e.reg('rcx'), bytes([e.reg('rdx') & 0xFF]) * e.reg('r8'))
    e.reg('rax', e.reg('rcx'))


def _memcpy(e: Emu) -> None:  # memmove semantics (correct for memcpy's defined cases too)
    e.write(e.reg('rcx'), e.read(e.reg('rdx'), e.reg('r8')))
    e.reg('rax', e.reg('rcx'))


def _memcmp(e: Emu) -> None:
    n = e.reg('r8')
    a, b = e.read(e.reg('rcx'), n), e.read(e.reg('rdx'), n)
    d = next((x - y for x, y in zip(a, b) if x != y), 0)
    e.reg('rax', 0 if d == 0 else (2**64 - 1 if d < 0 else 1))  # sign is what callers test (ucrt returns -1 / 1)


def _powf_standard_cases(e: Emu) -> bool | None:
    """powf only where the C standard fixes the result (C17 F.10.4.4): powf(x, +-0) = 1 for any x, powf(+1, y) = 1 for any y.
    Every other argument pair is refused: the Windows UCRT powf is not established by any evidence here."""
    x = struct.unpack('<f', struct.pack('<I', e.mu.reg_read(UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
    y = struct.unpack('<f', struct.pack('<I', e.mu.reg_read(UC_X86_REG_XMM1) & 0xFFFFFFFF))[0]
    if y != 0.0 and x != 1.0:
        e.refused.append(('powf', x, y))
        return False
    e.mu.reg_write(UC_X86_REG_XMM0, 0x3F800000)  # 1.0f in the low lane; the upper lanes are not part of the float return
    return None


def _ceilf(e: Emu) -> None:  # C17 F.10.6.1: exact for every argument, whatever the implementation
    x = struct.unpack('<f', struct.pack('<I', e.mu.reg_read(UC_X86_REG_XMM0) & 0xFFFFFFFF))[0]
    if math.isfinite(x): x = math.copysign(float(math.ceil(x)), x)
    e.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', x))[0])


def load_snapshot(e: Emu, directory: str) -> dict[str, tuple[int, int]]:
    """A probe 56-style snapshot (manifest.txt: name, va hex, size hex, ..., file): every range mapped at its own address."""
    out = {}
    for line in open(directory + '/manifest.txt', encoding='utf-8', errors='replace'):
        c = line.rstrip('\r\n').split('\t')
        if len(c) >= 5 and c[3].endswith('.bin'):
            va, size = int(c[1], 16), int(c[2], 16)
            e.load(c[0], va, open(directory + '/' + c[3], 'rb').read()[:size])
            out[c[0]] = (va, size)
    return out


def footprint_text(r: Result, top: int = 12) -> str:
    """A compact report of a result's footprint."""
    f = r.footprint
    lines = ['stop: %s; blocks %d; %s' % (r.stop, r.instructions, r.fp_note)]
    for kind, d in (('reads', f.reads), ('writes', f.writes)):
        for n, offs in sorted(d.items()):
            if n == 'stack': continue
            s = sorted(offs)
            lines.append('  %s %-14s %6d bytes  %s%s' % (kind, n, len(s), ' '.join(hex(x) for x in s[:top]), ' ...' if len(s) > top else ''))
    lines.append('  functions entered: %d' % len(f.functions))
    lines.append('  relocated bodies entered: %s' % (' '.join('%#x' % b for b in sorted(f.relocated)) or '-'))
    lines.append('  imports: %s' % (f.imports or '-'))
    lines.append('  defined values read: %s' % (sorted(f.defined_reads) or '-'))
    lines.append('  .data read from the file image (initial values): %d bytes' % len(f.file_data_reads))
    return '\n'.join(lines)
