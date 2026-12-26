#!/usr/bin/env python3
"""Stage A boundary audit: the inventory (func/chunk tables) against the ELF's .eh_frame FDEs, without IDA.

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/fde_check.py <ps4_ref.sqlite> [<eboot.elf>]

Parses FDEs with the same code that seeded the import (src/tools/ida_import_ps4.py phdrs/fdes), stores them in
table `fde(start, end_ea, func)` and an `anomaly(ea, kind, detail)` table, and prints counts per class:
  match              FDE start is a function start and its end equals the function end or a chunk end
  ud2_tail           function ends 2 bytes before the FDE end and those bytes are 0F 0B (unreachable trap)
  shorter / longer   other end differences (IDA end before / after the FDE end)
  fde_not_function   FDE start is not a function start (inside a function or no function)
  no_fde             function without an FDE (thunks, stubs, data-like code, FDE-less leaf code)
  overlap            function range overlaps the next function's start
An FDE is evidence for a frame, not proof of a separate function (outlined parts and shared FDEs exist).
"""
import importlib.util
import sqlite3
import sys
from bisect import bisect_right
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import PRIVATE  # noqa: E402

ELF = f"{PRIVATE}/pesrecomp/out/ps4/eboot.elf"
SHA = "d71d00c17b0dc63bae7df18f949c03052e4c5da847e3fc955eb5d1d4488dc0ed"


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    ref, elf = sys.argv[1], (sys.argv[2] if len(sys.argv) > 2 else ELF)
    import hashlib
    b = open(elf, "rb").read()
    if hashlib.sha256(b).hexdigest() != SHA:
        raise SystemExit("refusing: %s is not the pinned PS4 ELF" % elf)
    spec = importlib.util.spec_from_file_location("imp", Path(__file__).resolve().parents[1] / "ida_import_ps4.py")
    imp = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imp)
    ph = imp.phdrs(b)
    fdes, _ = imp.fdes(b, ph)
    code = [p for p in ph if p[0] == 1 and p[3] == 0][0]  # CODE segment: file offset = vaddr - p_vaddr + p_offset

    def byte_at(va, n):
        off = va - code[3] + code[2]
        return b[off:off + n]

    con = sqlite3.connect(ref)
    funcs = con.execute("select ea, end_ea from func order by ea").fetchall()
    starts = [f[0] for f in funcs]
    ends = dict(funcs)
    chunk_ends = {}
    for f, _s, e in con.execute("select func, start, end_ea from chunk"):
        chunk_ends.setdefault(f, set()).add(e)
    con.execute("drop table if exists fde")
    con.execute("create table fde(start integer, end_ea integer, func integer)")
    con.execute("drop table if exists anomaly")
    con.execute("create table anomaly(ea integer, kind text, detail text)")
    counts = {}

    def note(ea, kind, detail=""):
        counts[kind] = counts.get(kind, 0) + 1
        if kind != "match":
            con.execute("insert into anomaly values(?,?,?)", (ea, kind, detail))

    fde_starts = set()
    for s, e in fdes:
        fde_starts.add(s)
        i = bisect_right(starts, s) - 1
        owner = starts[i] if i >= 0 and s < ends[starts[i]] else None
        con.execute("insert into fde values(?,?,?)", (s, e, owner))
        if owner != s:
            note(s, "fde_not_function", "inside 0x%x" % owner if owner is not None else "no function")
            continue
        fe = ends[s]
        if fe == e or e in chunk_ends.get(s, ()):
            note(s, "match")
        elif e - fe == 2 and byte_at(fe, 2) == b"\x0f\x0b":
            note(s, "ud2_tail")
        elif fe < e:
            note(s, "shorter", "ida end 0x%x fde end 0x%x" % (fe, e))
        else:
            note(s, "longer", "ida end 0x%x fde end 0x%x" % (fe, e))
    for i, (s, e) in enumerate(funcs):
        if s not in fde_starts:
            note(s, "no_fde", "size %d" % (e - s))
        if i + 1 < len(funcs) and e > funcs[i + 1][0]:
            note(s, "overlap", "end 0x%x next 0x%x" % (e, funcs[i + 1][0]))
    con.execute("create index if not exists anomaly_k on anomaly(kind)")
    con.commit()
    print("FDEs %d, functions %d" % (len(fdes), len(funcs)))
    for k, v in sorted(counts.items(), key=lambda x: -x[1]):
        print("  %-18s %d" % (k, v))


if __name__ == "__main__":
    main()
