"""Read-only Windows minidump reader for the research oracle (generic; never linked by src/). Parses the stream directory and the
memory lists (Memory64ListStream 9, MemoryListStream 5), the module list (4), the thread list (3) and the handle data (12, when present), and reads captured memory on
demand by seeking in the file: a multi-GB full-memory dump is never loaded whole. A read of any byte the dump does not hold raises
MissingMemory; nothing is zero-filled.

usage: md = Minidump(path); md.read(va, n); md.covers(va, n); md.ranges_in(lo, hi) -> [(va, size)]; md.modules; md.threads; md.handles
"""
from __future__ import annotations

import bisect
import struct
from dataclasses import dataclass

MEMORY64_LIST, MEMORY_LIST, MODULE_LIST, THREAD_LIST, HANDLE_DATA = 9, 5, 4, 3, 12


class MissingMemory(Exception):
    """The dump does not hold these bytes."""


@dataclass
class Module:
    base: int
    size: int
    name: str


@dataclass
class Thread:
    tid: int
    teb: int
    stack_start: int
    stack_size: int
    context_rva: int
    context_size: int


@dataclass
class Handle:
    value: int
    type_name: str   # 'Event', 'Mutant', 'Semaphore', 'Thread', ... ('' when the dump omits it)
    object_name: str


class Minidump:
    def __init__(self, path: str):
        self.path = path
        self.f = open(path, 'rb')
        hdr = self.f.read(32)
        sig, _ver, nstreams, dir_rva = struct.unpack_from('<IIII', hdr, 0)
        if sig != 0x504D444D: raise ValueError('%s: not a minidump (signature %#x)' % (path, sig))
        self.streams: dict[int, tuple[int, int]] = {}
        self.f.seek(dir_rva)
        d = self.f.read(12 * nstreams)
        for i in range(nstreams):
            typ, size, rva = struct.unpack_from('<III', d, 12 * i)
            self.streams.setdefault(typ, (rva, size))
        self._starts: list[int] = []
        self._ranges: list[tuple[int, int, int]] = []  # (va, size, file offset), sorted by va
        if MEMORY64_LIST in self.streams: self._memory64()
        elif MEMORY_LIST in self.streams: self._memory32()
        else: raise ValueError('%s: no memory list stream' % path)
        self._ranges.sort()
        self._starts = [r[0] for r in self._ranges]
        self.modules = self._modules() if MODULE_LIST in self.streams else []
        self.threads = self._threads() if THREAD_LIST in self.streams else []
        self.handles = self._handles() if HANDLE_DATA in self.streams else {}

    def _blob(self, rva: int, size: int) -> bytes:
        self.f.seek(rva)
        b = self.f.read(size)
        if len(b) != size: raise ValueError('%s: truncated at %#x' % (self.path, rva))
        return b

    def _memory64(self) -> None:
        rva, _ = self.streams[MEMORY64_LIST]
        n, base = struct.unpack('<QQ', self._blob(rva, 16))
        descs = self._blob(rva + 16, 16 * n)
        off = base
        for i in range(n):
            va, size = struct.unpack_from('<QQ', descs, 16 * i)
            self._ranges.append((va, size, off))
            off += size

    def _memory32(self) -> None:
        rva, _ = self.streams[MEMORY_LIST]
        n = struct.unpack('<I', self._blob(rva, 4))[0]
        descs = self._blob(rva + 4, 16 * n)
        for i in range(n):
            va, size, data_rva = struct.unpack_from('<QII', descs, 16 * i)
            self._ranges.append((va, size, data_rva))

    def _string(self, rva: int) -> str:
        n = struct.unpack('<I', self._blob(rva, 4))[0]
        return self._blob(rva + 4, n).decode('utf-16-le', errors='replace')

    def _modules(self) -> list[Module]:
        rva, _ = self.streams[MODULE_LIST]
        n = struct.unpack('<I', self._blob(rva, 4))[0]
        out = []
        for i in range(n):
            m = self._blob(rva + 4 + 108 * i, 108)
            base, size = struct.unpack_from('<QI', m, 0)
            name_rva = struct.unpack_from('<I', m, 20)[0]
            out.append(Module(base, size, self._string(name_rva)))
        return out

    def _threads(self) -> list[Thread]:
        rva, _ = self.streams[THREAD_LIST]
        n = struct.unpack('<I', self._blob(rva, 4))[0]
        out = []
        for i in range(n):
            t = self._blob(rva + 4 + 48 * i, 48)
            tid, _susp, _pc, _prio, teb, st_start, st_size, _st_rva, ctx_size, ctx_rva = struct.unpack_from('<IIIIQQIIII', t, 0)
            out.append(Thread(tid, teb, st_start, st_size, ctx_rva, ctx_size))
        return out

    def _handles(self) -> dict[int, Handle]:
        rva, _ = self.streams[HANDLE_DATA]
        hsize, dsize, n, _res = struct.unpack('<IIII', self._blob(rva, 16))
        out = {}
        for i in range(n):
            value, type_rva, name_rva = struct.unpack_from('<QII', self._blob(rva + hsize + dsize * i, 16))
            out[value] = Handle(value, self._string(type_rva) if type_rva else '', self._string(name_rva) if name_rva else '')
        return out

    def _range_at(self, va: int):
        i = bisect.bisect_right(self._starts, va) - 1
        if i >= 0:
            r = self._ranges[i]
            if r[0] <= va < r[0] + r[1]: return r
        return None

    def covers(self, va: int, n: int) -> bool:
        end = va + n
        while va < end:
            r = self._range_at(va)
            if r is None: return False
            va = r[0] + r[1]
        return True

    def read(self, va: int, n: int) -> bytes:
        out, end = bytearray(), va + n
        while va < end:
            r = self._range_at(va)
            if r is None: raise MissingMemory('%#x not captured (%s)' % (va, self.path))
            k = min(end, r[0] + r[1]) - va
            out += self._blob(r[2] + va - r[0], k)
            va += k
        return bytes(out)

    def ranges_in(self, lo: int, hi: int) -> list[tuple[int, int]]:
        """The captured (va, size) pieces that intersect [lo, hi)."""
        out = []
        i = max(0, bisect.bisect_right(self._starts, lo) - 1)
        while i < len(self._ranges) and self._ranges[i][0] < hi:
            va, size, _ = self._ranges[i]
            a, b = max(lo, va), min(hi, va + size)
            if a < b: out.append((a, b - a))
            i += 1
        return out

    def thread_context(self, tid: int) -> bytes:
        """The raw CONTEXT record of a thread (x64 layout: rip at +0xF8, rsp at +0x98)."""
        for t in self.threads:
            if t.tid == tid: return self._blob(t.context_rva, t.context_size)
        raise KeyError('thread %x not in the dump' % tid)
