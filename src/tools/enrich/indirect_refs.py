#!/usr/bin/env python3
"""Indirect references through pointer tables (requirement 4): strings, functions and tables reached from a
function's data references, with the full chain; plus a table inventory (function-pointer tables, vtable-like).

usage: IDADIR=... IDAUSR=<isolated> <ida-mcp venv python> indirect_refs.py <work.i64> <ps4_ref.sqlite>
       [--max-slots 64] [--depth 2]

For every data reference func -> T (inventory table dref, non-string, non-function target), read consecutive
qwords T, T+8, ... (at most --max-slots; stop at the first slot that is not a pointer into a loaded segment, or at
the start of another referenced item). A slot counts as a pointer when its value lies in a loaded segment;
`reloc` = 1 when IDA holds a fixup for the slot (R_X86_64_RELATIVE applied at image base 0, verified for all
230,264 relocations, docs/ida-ghidra-assessment.md 20), 0 when only the value range says so. A pointer to a string
literal gives kind `string`, to a function start `func`, to other data `data` (followed once more up to --depth).
Tables:
  iref(func, depth, chain, target, kind, text, reloc)   chain = JSON list of addresses func -> T(+slot) -> ...
  ptable(table, slots, nfunc, nstr, ndata, writers, readers)  one row per scanned table at depth 1
Direct references stay in dref/sref; everything here is inferred (`iref`), never mixed into `call`.
Opens the work copy without saving; refuses canonical paths (ps4_export.open_ida).
"""
import json
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ps4_export import PROTECTED, connect, open_ida, s64  # noqa: E402


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        raise SystemExit(__doc__)
    i64, ref = a[0], a[1]
    max_slots = int(a[a.index("--max-slots") + 1]) if "--max-slots" in a else 64
    depth_max = int(a[a.index("--depth") + 1]) if "--depth" in a else 2
    platform = a[a.index("--platform") + 1] if "--platform" in a else "ps4"
    idapro = open_ida(i64, platform)
    import ida_bytes, ida_fixup, ida_funcs, ida_nalt, ida_segment
    con = connect(ref)
    con.executescript("""
      drop table if exists iref; drop table if exists ptable;
      create table iref(func integer, depth integer, chain text, target integer, kind text, text text, reloc integer);
      create table ptable(tab integer primary key, slots integer, nfunc integer, nstr integer, ndata integer,
                          writers integer, readers integer);""")
    referenced = {t & 0xFFFFFFFFFFFFFFFF for (t,) in con.execute("select distinct target from dref")}
    writers = {}
    for t, k in con.execute("select target, count(distinct func) from dref group by target"):
        writers[t & 0xFFFFFFFFFFFFFFFF] = k

    def is_ptr(v):
        seg = ida_segment.getseg(v)
        return seg is not None and ida_bytes.is_loaded(v)

    impseg = ida_segment.get_segm_by_name(".impdata")
    imp = (impseg.start_ea, impseg.end_ea) if impseg else None

    def kind_of(v):
        if platform == "win" and (v >= PROTECTED or (imp and imp[0] <= v < imp[1])):
            return "protected", None  # fail closed: no content read from protected space (CLAUDE.md)
        return kind_of_open(v)

    def kind_of_open(v):
        fl = ida_bytes.get_flags(v)
        if ida_bytes.is_strlit(fl):
            s = ida_bytes.get_strlit_contents(v, -1, ida_nalt.get_str_type(v))
            return "string", (s.decode("utf-8", "replace")[:300] if s else None)
        f = ida_funcs.get_func(v)
        if f is not None and f.start_ea == v:
            return "func", None
        return "data", None

    cache = {}

    def scan(tab):
        if tab in cache:
            return cache[tab]
        out = []
        for i in range(max_slots):
            slot = tab + 8 * i
            if i and slot in referenced:
                break  # next referenced item starts here
            v = ida_bytes.get_qword(slot)
            if v == 0 or not is_ptr(v):
                break
            k, txt = kind_of(v)
            out.append((i, v, k, txt, 1 if ida_fixup.exists_fixup(slot) else 0))
        cache[tab] = out
        return out

    t0, n = time.time(), 0
    rows = con.execute("select func, target from dref where kind in ('ro','rw')").fetchall()
    for func, t in rows:
        t &= 0xFFFFFFFFFFFFFFFF
        if kind_of(t)[0] != "data":
            continue
        slots = scan(t)
        if not slots or writers.get(t, 0) > 50:
            continue  # shared tables (> 50 readers) are inventoried in ptable only, not expanded per function
        for i, v, k, txt, rel in slots:
            chain = [hex(func), "%s+%d" % (hex(t), 8 * i)]
            con.execute("insert into iref values(?,?,?,?,?,?,?)", (func, 1, json.dumps(chain), s64(v), k, txt, rel))
            if k == "data" and depth_max >= 2:
                for j, v2, k2, txt2, rel2 in scan(v)[:max_slots]:
                    if k2 == "data":
                        continue
                    con.execute("insert into iref values(?,?,?,?,?,?,?)",
                                (func, 2, json.dumps(chain + ["%s+%d" % (hex(v), 8 * j)]), s64(v2), k2, txt2,
                                 rel * rel2))
        n += 1
        if n % 20000 == 0:
            con.commit()
            print("indirect: %d refs scanned, %.0fs" % (n, time.time() - t0), flush=True)
    for tab, slots in cache.items():
        if slots:
            con.execute("insert or replace into ptable values(?,?,?,?,?,?,?)",
                        (s64(tab), len(slots), sum(s[2] == "func" for s in slots), sum(s[2] == "string" for s in slots),
                         sum(s[2] == "data" for s in slots), None, writers.get(tab, 0)))
    con.executescript("create index if not exists iref_f on iref(func); create index if not exists iref_t on iref(target);"
                      "create index if not exists iref_k on iref(kind);")
    con.execute("insert or replace into meta values('indirect', ?)", (json.dumps(
        {"ts": time.strftime("%Y-%m-%dT%H:%M:%S"), "refs": n, "tables": sum(1 for s in cache.values() if s),
         "max_slots": max_slots, "depth": depth_max, "seconds": round(time.time() - t0)}),))
    con.commit()
    print("indirect done: %d refs with tables, %d tables, %.0fs" % (n, sum(1 for s in cache.values() if s),
                                                                     time.time() - t0))
    con.close()
    idapro.close_database(False)


if __name__ == "__main__":
    main()
