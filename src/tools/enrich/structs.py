#!/usr/bin/env python3
"""Persistent structure recovery from vtable families (requirement 5 of the fourth message). No IDA needed.

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/structs.py <ps4_work.sqlite> [--min-methods 3]

Family = one function-pointer table (iref depth-1, reloc-backed, every slot a function, 3-64 slots): its methods are
assumed to share `this` (first parameter a1). From each method's stored (settled) pseudocode:
  field accesses on a1: `*(T *)(a1 + N)`, `*((T *)a1 + k)`, `a1[k]` -> offset, width, type, read or write
    (write = the access is the left side of `=`), per function;
  nested pointers: `*(T *)(*(_QWORD *)(a1 + N) + M)` -> field N points to a sub-object accessed at M;
  constructors: functions (members or not) that read the table address as data and store it at a1+0
    (`*(_QWORD *)a1 = &off_...` / `*a1 = off_...`) -> vtable writers (constructor/destructor candidates).
Tables written (all evidence kept, nothing named):
  sfamily(fam, vtable, methods, ctor_candidates, extent, fields, conflicts)
  sfield(fam, offset, width, types, readers, writers, nfuncs, conflict)
  sptr(fam, offset, sub_offsets)
Field names are never invented: consumers call them f_<offset>. A field seen in >= 2 functions with one width is
`consistent`; several widths at one offset is a `conflict` (union, bitfield or wrong family assumption).
"""
import json
import re
import sqlite3
import sys
import zlib
from collections import defaultdict

WIDTH = {"_BYTE": 1, "char": 1, "unsigned __int8": 1, "__int8": 1, "bool": 1, "_WORD": 2, "__int16": 2,
         "unsigned __int16": 2, "_DWORD": 4, "int": 4, "unsigned int": 4, "float": 4, "_QWORD": 8, "__int64": 8,
         "unsigned __int64": 8, "double": 8, "_OWORD": 16, "__m128": 16, "__m128i": 16, "void *": 8}
NUM = r"(0x[0-9A-Fa-f]+|\d+)(?:uLL|LL|i64|u)?"
ACC1 = re.compile(r"\*\(\s*(?:unsigned\s+)?([\w ]+?)\s*\*\s*\)\s*\(\s*a1\s*\+\s*" + NUM + r"\s*\)")
ACC2 = re.compile(r"\*\(\s*\(\s*(?:unsigned\s+)?([\w ]+?)\s*\*\s*\)\s*a1\s*\+\s*" + NUM + r"\s*\)")
NEST = re.compile(r"\*\(\s*(?:unsigned\s+)?[\w ]+?\s*\*\s*\)\s*\(\s*\*\(\s*_QWORD\s*\*\s*\)\s*\(\s*a1\s*\+\s*" + NUM +
                  r"\s*\)\s*\+\s*" + NUM + r"\s*\)")
VTW = re.compile(r"^\s*\*\s*\(?\s*(?:\(\s*_QWORD\s*\*\s*\)\s*)?a1\)?\s*=\s*&?(off|unk)_([0-9A-F]+)", re.M)


def accesses(code):
    out = []
    for rx, scaled in ((ACC1, False), (ACC2, True)):
        for m in rx.finditer(code):
            t = m.group(1).strip()
            w = WIDTH.get(t)
            if not w:
                continue
            off = int(m.group(2), 0) * (w if scaled else 1)
            tail = code[m.end(): m.end() + 4]
            write = bool(re.match(r"\s*=[^=]", tail))
            out.append((off, w, t, write))
    return out


def main():
    a = sys.argv[1:]
    if not a:
        raise SystemExit(__doc__)
    ref = a[0]
    min_m = int(a[a.index("--min-methods") + 1]) if "--min-methods" in a else 3
    con = sqlite3.connect(ref, timeout=300)
    fams = defaultdict(set)
    for ch, t in con.execute("select chain, target from iref where kind='func' and depth=1 and reloc=1"):
        fams[int(json.loads(ch)[1].split("+")[0], 16)].add(t & 0xFFFFFFFFFFFFFFFF)
    readers_of = defaultdict(set)
    for f, t in con.execute("select func, target from dref"):
        readers_of[t & 0xFFFFFFFFFFFFFFFF].add(f)
    code_cache = {}

    def code(ea):
        if ea not in code_cache:
            r = con.execute("select code from dec where ea=?", (ea,)).fetchone()
            code_cache[ea] = zlib.decompress(r[0]).decode() if r and r[0] else ""
        return code_cache[ea]

    con.executescript("""drop table if exists sfamily; drop table if exists sfield; drop table if exists sptr;
      create table sfamily(fam integer primary key, vtable integer, methods text, ctor_candidates text, extent integer,
                           fields integer, conflicts integer);
      create table sfield(fam integer, offset integer, width integer, types text, readers text, writers text,
                          nfuncs integer, conflict integer);
      create table sptr(fam integer, offset integer, sub_offsets text);""")
    nf = 0
    for tab, methods in sorted(fams.items()):
        if not (min_m <= len(methods) <= 64):
            continue
        fields = defaultdict(lambda: {"w": set(), "t": set(), "r": set(), "wr": set()})
        nest = defaultdict(set)
        for mth in methods:
            c = code(mth)
            for off, w, t, wr in accesses(c):
                f = fields[off]
                f["w"].add(w)
                f["t"].add(t)
                (f["wr"] if wr else f["r"]).add(mth)
            for m in NEST.finditer(c):
                nest[int(m.group(1), 0)].add(int(m.group(2), 0))
        if len(fields) < 3:
            continue
        # constructor / destructor candidates: readers of the table (or table - 16) that store it at a1+0
        ctors = []
        for base in (tab, tab - 16):
            for f in readers_of.get(base, ()):
                for m in VTW.finditer(code(f)):
                    if int(m.group(2), 16) in (tab, tab - 16):
                        ctors.append(f)
        nf += 1
        conflicts = sum(1 for f in fields.values() if len(f["w"]) > 1)
        extent = max(o + max(f["w"]) for o, f in fields.items())
        con.execute("insert into sfamily values(?,?,?,?,?,?,?)", (nf, tab, json.dumps([hex(x) for x in sorted(methods)]),
                    json.dumps(sorted({hex(x) for x in ctors})), extent, len(fields), conflicts))
        for off, f in sorted(fields.items()):
            fn = f["r"] | f["wr"]
            con.execute("insert into sfield values(?,?,?,?,?,?,?,?)", (nf, off, max(f["w"]), json.dumps(sorted(f["t"])),
                        json.dumps(sorted(hex(x) for x in f["r"])), json.dumps(sorted(hex(x) for x in f["wr"])),
                        len(fn), int(len(f["w"]) > 1)))
        for off, subs in nest.items():
            con.execute("insert into sptr values(?,?,?)", (nf, off, json.dumps(sorted(subs))))
    con.commit()
    row = con.execute("select count(*), sum(fields), sum(conflicts), sum(ctor_candidates != '[]') from sfamily").fetchone()
    cons = con.execute("select count(*), sum(nfuncs >= 2 and conflict = 0) from sfield").fetchone()
    print("families %d, fields %d (consistent in >= 2 functions: %d), conflicting offsets %d, families with "
          "constructor candidates %d, pointer fields %d" % (row[0], cons[0], cons[1], row[2], row[3],
                                                            con.execute("select count(*) from sptr").fetchone()[0]))


if __name__ == "__main__":
    main()
