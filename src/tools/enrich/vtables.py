#!/usr/bin/env python3
"""Complete vtable inventory from the ELF relocation table, plus inheritance candidates (requirement 4, fifth message).

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/vtables.py <ps4_work.sqlite> [<eboot.elf>]

Every R_X86_64_RELATIVE slot carries its target as the addend. A vtable candidate is a run of >= 2 consecutive
8-byte relocated slots whose targets are all function starts (the run may be preceded by the Itanium offset-to-top /
typeinfo words, which are not relocated here because the build has no RTTI). This finds tables no function references
as data (the match class table was missed that way). Inheritance candidates: two tables sharing identical targets at
>= 2 equal slot indices, beginning at slot 0 or 2 (after the two destructors); the table with fewer slots and all of
whose non-overridden slots appear in the other is the base candidate. Overrides = slots that differ.
Tables: vtable(addr, nslots, slots), vinherit(base, derived, shared, overridden, base_slots, derived_slots).
"""
import hashlib
import importlib.util
import json
import sqlite3
import struct
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import PRIVATE  # noqa: E402

ELF = f"{PRIVATE}/pesrecomp/out/ps4/eboot.elf"
SHA = "d71d00c17b0dc63bae7df18f949c03052e4c5da847e3fc955eb5d1d4488dc0ed"


def relative_entries(b):
    spec = importlib.util.spec_from_file_location("imp", Path(__file__).resolve().parents[1] / "ida_import_ps4.py")
    imp = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imp)
    ph = imp.phdrs(b)
    dld = [p for p in ph if p[0] == 0x61000000][0][2]
    dynp = [p for p in ph if p[0] == 2][0]
    tags = {}
    for i in range(dynp[5] // 16):
        t, v = struct.unpack_from("<qQ", b, dynp[2] + 16 * i)
        tags.setdefault(t & 0xFFFFFFFF, v)
    out = {}
    for i in range(tags[0x61000031] // 24):
        off, info, add = struct.unpack_from("<QQq", b, dld + tags[0x6100002F] + 24 * i)
        if info & 0xFFFFFFFF == 8:
            out[off] = add & 0xFFFFFFFFFFFFFFFF
    return out


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    ref = sys.argv[1]
    elf = sys.argv[2] if len(sys.argv) > 2 else ELF
    b = open(elf, "rb").read()
    if hashlib.sha256(b).hexdigest() != SHA:
        raise SystemExit("refusing: not the pinned PS4 ELF")
    rel = relative_entries(b)
    con = sqlite3.connect(ref, timeout=300)
    funcs = {e for (e,) in con.execute("select ea from func")}
    tables, run = [], []
    for off in sorted(rel):
        if rel[off] in funcs and (not run or off == run[-1][0] + 8):
            run.append((off, rel[off]))
            continue
        if len(run) >= 2:
            tables.append(run)
        run = [(off, rel[off])] if rel[off] in funcs else []
    if len(run) >= 2:
        tables.append(run)
    con.executescript("drop table if exists vtable; drop table if exists vinherit;"
                      "create table vtable(addr integer primary key, nslots integer, slots text);"
                      "create table vinherit(base integer, derived integer, shared integer, overridden integer,"
                      " base_slots integer, derived_slots integer);")
    for t in tables:
        con.execute("insert into vtable values(?,?,?)", (t[0][0], len(t), json.dumps([hex(x) for _, x in t])))
    # inheritance: index tables by (slot index, target) for slots 2.. (skip destructors), compare candidates
    idx = defaultdict(set)
    for ti, t in enumerate(tables):
        for k, (_, x) in enumerate(t):
            if k >= 2:
                idx[(k, x)].add(ti)
    pair = defaultdict(int)
    for (k, x), ts in idx.items():
        if 2 <= len(ts) <= 40:  # very common slots (shared base methods of huge hierarchies) carry little
            ts = sorted(ts)
            for i, p in enumerate(ts):
                for q in ts[i + 1:]:
                    pair[(p, q)] += 1
    n = 0
    for (p, q), shared in pair.items():
        if shared < 2:
            continue
        a, bb = tables[p], tables[q]
        base, der = (a, bb) if len(a) <= len(bb) else (bb, a)
        over = sum(1 for k in range(min(len(base), len(der))) if base[k][1] != der[k][1])
        con.execute("insert into vinherit values(?,?,?,?,?,?)", (base[0][0], der[0][0], shared, over, len(base), len(der)))
        n += 1
    con.execute("create index if not exists vinherit_b on vinherit(base)")
    con.execute("create index if not exists vinherit_d on vinherit(derived)")
    con.commit()
    sizes = sorted(len(t) for t in tables)
    print("relocated slots %d; vtable candidates %d (median %d slots, max %d); inheritance candidate pairs %d" % (
        len(rel), len(tables), sizes[len(sizes) // 2] if sizes else 0, sizes[-1] if sizes else 0, n))


if __name__ == "__main__":
    main()
