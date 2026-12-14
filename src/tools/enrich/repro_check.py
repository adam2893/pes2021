#!/usr/bin/env python3
"""Reproducibility check of stored pseudocode (requirement 1): re-decompile a sample from a clean open of the work
copy and compare with the `dec` rows (raw text hash and normalised hash).

usage: IDADIR=... IDAUSR=<isolated> <ida-mcp venv python> repro_check.py <work.i64> <ps4_ref.sqlite> [--n 400]

Sample: deterministic, stratified by the export run that produced the row (first run started from the packed copy;
later runs started from a killed run's unpacked state) and by size. Order matters for Hex-Rays (each decompile stores
the function's guessed type, which later callers see), so a difference is classified: identical, same after
normalisation (variable numbering / auto names), or different. Writes table repro(ea, run_group, result) and prints
counts per group. Never saves the database.
"""
import hashlib
import json
import sys
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ps4_export import connect, open_ida  # noqa: E402
from build_index import normalise  # noqa: E402


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        raise SystemExit(__doc__)
    n = int(a[a.index("--n") + 1]) if "--n" in a else 400
    i64, ref = a[0], a[1]
    con = connect(ref)
    # first export run ended at the first recorded restart (09:54:09 in export.log)
    rows = con.execute("""select d.ea, d.ts < '2026-12-13T09:54:09' as run1, f.size >= 4096 as big, d.code
                          from dec d join func f using(ea) where d.code is not null and d.attempts = 1
                          order by (d.ea * 2654435761) % 1000003""").fetchall()
    sample, quota = [], {}
    for ea, run1, big, code in rows:
        k = (run1, big)
        if quota.get(k, 0) < n // 4:
            quota[k] = quota.get(k, 0) + 1
            sample.append((ea, run1, big, zlib.decompress(code).decode()))
    idapro = open_ida(i64, "ps4")
    import ida_hexrays
    ida_hexrays.init_hexrays_plugin()
    con.execute("drop table if exists repro")
    con.execute("create table repro(ea integer, run1 integer, big integer, result text, new blob)")
    t0 = time.time()
    for ea, run1, big, old in sorted(sample):
        cf = ida_hexrays.decompile(ea, None, ida_hexrays.DECOMP_NO_WAIT | ida_hexrays.DECOMP_NO_CACHE)
        new = str(cf) if cf else None
        if new is None:
            res = "now_fails"
        elif new == old:
            res = "identical"
        elif hashlib.sha1(normalise(new).encode()).digest() == hashlib.sha1(normalise(old).encode()).digest():
            res = "same_normalised"
        else:
            res = "different"
        con.execute("insert into repro values(?,?,?,?,?)", (ea, run1, big, res,
                    zlib.compress(new.encode()) if new and res != "identical" else None))
    con.commit()
    out = con.execute("select run1, big, result, count(*) from repro group by 1, 2, 3").fetchall()
    con.execute("insert or replace into meta values('repro', ?)", (json.dumps(
        {"ts": time.strftime("%Y-%m-%dT%H:%M:%S"), "n": len(sample), "seconds": round(time.time() - t0),
         "groups": [list(r) for r in out]}),))
    con.commit()
    for r in out:
        print("run1=%d big=%d %-16s %d" % r)
    con.close()
    idapro.close_database(False)


if __name__ == "__main__":
    main()
