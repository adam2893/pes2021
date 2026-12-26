#!/usr/bin/env python3
"""Static-table content signatures for matching (Stage E signal "static table contents").

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/tables.py <ps4_ref.sqlite> <win_ref.sqlite>

For every read-only data reference of an inventoried function, hash the first 32 bytes at the target, read
directly from the binaries (PS4 ELF, Windows PE; both pinned by SHA-256). Skipped: targets with fewer than 4
non-zero bytes, strings, and content holding pointers (PS4: a slot that is an R_X86_64_RELATIVE target; Windows:
an aligned qword inside the image range): pointer tables differ by layout, value tables (weights, lookup tables,
float curves) usually not. Writes table rotab(func, target, h) into each reference; match.py turns it into
`t:` tokens (family "table"). Only bytes of functions that the Windows inventory kept (fail-closed) are read.
"""
import hashlib
import sqlite3
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import EXE  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parent))
from reloc_mark import ELF, SHA as PS4_SHA, relative_slots  # noqa: E402

PE = EXE
PE_SHA = "58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9"


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for c in iter(lambda: f.read(1 << 24), b""):
            h.update(c)
    return h.hexdigest()


def ps4_reader(b):
    ph = []
    off, num, size = struct.unpack_from("<Q", b, 0x20)[0], struct.unpack_from("<H", b, 0x38)[0], \
        struct.unpack_from("<H", b, 0x36)[0]
    for i in range(num):
        t, _fl, o, va, _pa, fsz, _msz, _al = struct.unpack_from("<IIQQQQQQ", b, off + i * size)
        if t == 1:
            ph.append((va, va + fsz, o))

    def read(va, n):
        for lo, hi, o in ph:
            if lo <= va and va + n <= hi:
                return b[o + va - lo: o + va - lo + n]
        return None
    return read


def pe_reader(b):
    e = struct.unpack_from("<I", b, 0x3C)[0]
    nsec, optsz = struct.unpack_from("<H", b, e + 6)[0], struct.unpack_from("<H", b, e + 20)[0]
    base = struct.unpack_from("<Q", b, e + 24 + 24)[0]
    secs = []
    for i in range(nsec):
        s = e + 24 + optsz + 40 * i
        vsz, va, rsz, rptr = struct.unpack_from("<IIII", b, s + 8)
        secs.append((base + va, base + va + min(vsz, rsz), rptr))

    def read(va, n):
        for lo, hi, o in secs:
            if lo <= va and va + n <= hi:
                return b[o + va - lo: o + va - lo + n]
        return None
    return read


def run(ref, read, pointer_at):
    con = sqlite3.connect(ref, timeout=300)
    con.execute("drop table if exists rotab")
    con.execute("create table rotab(func integer, target integer, h text)")
    rows = []
    for f, t in con.execute("select distinct d.func, d.target from dref d where d.kind='ro' and d.target not in "
                            "(select target from sref)"):
        va = t & 0xFFFFFFFFFFFFFFFF
        data = read(va, 32)
        if not data or sum(1 for x in data if x) < 4 or any(pointer_at(va + 8 * i, data[8 * i: 8 * i + 8])
                                                              for i in range(4)):
            continue
        rows.append((f, t, hashlib.blake2b(data, digest_size=8).hexdigest()))
    con.executemany("insert into rotab values(?,?,?)", rows)
    con.execute("create index if not exists rotab_h on rotab(h)")
    con.commit()
    return len(rows), len({r[2] for r in rows})


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    if sha(ELF) != PS4_SHA or sha(PE) != PE_SHA:
        raise SystemExit("refusing: a binary is not the pinned one")
    eb = open(ELF, "rb").read()
    rel = relative_slots(eb)
    n1 = run(sys.argv[1], ps4_reader(eb), lambda va, q: va in rel)
    pb = open(PE, "rb").read()
    n2 = run(sys.argv[2], pe_reader(pb),
             lambda va, q: len(q) == 8 and 0x140000000 <= struct.unpack("<Q", q)[0] < 0x146000000)
    print("rotab ps4 %d rows / %d distinct; win %d rows / %d distinct" % (n1 + n2))


if __name__ == "__main__":
    main()
