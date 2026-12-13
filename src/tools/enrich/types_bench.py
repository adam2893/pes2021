#!/usr/bin/env python3
"""Stage H benchmark: accessor-group structure recovery on a DERIVED copy, measured on pseudocode quality.

usage: IDADIR=... IDAUSR=<isolated> <ida-mcp venv python> types_bench.py <derived_*.i64> <ps4_ref.sqlite>
           <name> <rva> [<rva> ...] [--save]

For the given family (functions believed to take the same object as their first argument, e.g. one cluster's
accessors), collect from the stored pseudocode every `*(T *)(a1 + N)` / `*((T *)a1 + k)` access, build one struct
(field at each offset, width from the access type, `gap` fillers), add it to the derived copy's local types, set
`<name> *` as the first parameter of each function, re-decompile and compare with the stored text:
casts per 100 lines, raw-offset expressions (`a1 + N`), tokens, lines. Writes table typebench(name, ea, before_casts,
after_casts, before_raw, after_raw, before_tokens, after_tokens). The canonical and work copies are never modified;
--save keeps the types in the derived copy for later re-export.
"""
import re
import sqlite3
import sys
import zlib
from pathlib import Path

WIDTH = {"_BYTE": 1, "char": 1, "unsigned __int8": 1, "_WORD": 2, "__int16": 2, "unsigned __int16": 2, "_DWORD": 4,
         "int": 4, "unsigned int": 4, "float": 4, "_QWORD": 8, "__int64": 8, "unsigned __int64": 8, "double": 8,
         "_OWORD": 16, "__m128": 16, "__m128i": 16}
ACC1 = re.compile(r"\*\(\s*(?:unsigned\s+)?([\w ]+?)\s*\*\s*\)\s*\(\s*a1\s*\+\s*(0x[0-9A-Fa-f]+|\d+)\s*\)")
ACC2 = re.compile(r"\*\(\s*\(\s*(?:unsigned\s+)?([\w ]+?)\s*\*\s*\)\s*a1\s*\+\s*(0x[0-9A-Fa-f]+|\d+)\s*\)")
CAST = re.compile(r"\(\s*(?:unsigned\s+|signed\s+)?(?:__int\d+|_[A-Z]+WORD|_BYTE|char|int|float|double|void)\s*\**\s*\)")
RAW = re.compile(r"\ba1\s*\+\s*(0x[0-9A-Fa-f]+|\d+)")
TOK = re.compile(r"\w+|[^\s\w]")


def metrics(c):
    lines = max(c.count("\n"), 1)
    return len(CAST.findall(c)) * 100.0 / lines, len(RAW.findall(c)), len(TOK.findall(c))


CTYPE = {"float": "float", "double": "double", "int": "int", "__int64": "__int64", "char": "char", "__int16": "__int16",
         "__m128": "__m128", "__m128i": "__m128i"}
UTYPE = {1: "unsigned __int8", 2: "unsigned __int16", 4: "unsigned int", 8: "unsigned __int64", 16: "__m128i"}


def layout(codes):
    """Field type = the most common observed access type at that offset (float stays float, signed stays signed);
    Hex-Rays' _DWORD/_QWORD-style names map to the unsigned type of their width."""
    fields, seen = {}, {}
    for c in codes:
        for rx, scale in ((ACC1, 1), (ACC2, None)):
            for t, off in rx.findall(c):
                t = t.strip()
                w = WIDTH.get(t)
                if not w:
                    continue
                o = int(off, 0) * (w if scale is None else 1)
                fields[o] = max(fields.get(o, 0), w)
                seen.setdefault(o, {}).setdefault((w, t), 0)
                seen[o][(w, t)] += 1
    out, pos = [], 0
    for o in sorted(fields):
        if o < pos:
            continue  # overlapping access (union-like): keep the first
        if o > pos:
            out.append("  unsigned __int8 gap_%X[%d];" % (pos, o - pos))
        w = fields[o]
        best = max(((n, t) for (ww, t), n in seen[o].items() if ww == w), default=(0, None))[1]
        out.append("  %s f_%X;" % (CTYPE.get(best, UTYPE[w]), o))
        pos = o + w
    return out, len(fields)


def main():
    a = [x for x in sys.argv[1:] if x != "--save"]
    if len(a) < 4:
        raise SystemExit(__doc__)
    i64, ref, name, eas = a[0], a[1], a[2], [int(x, 16) for x in a[3:]]
    if "/enrichment/db/derived_" not in str(Path(i64).resolve()):
        raise SystemExit("refusing: types are applied only to a derived copy")
    con = sqlite3.connect(ref, timeout=300)
    before = {e: zlib.decompress(r[0]).decode() for e in eas
              for r in [con.execute("select code from dec where ea=?", (e,)).fetchone()] if r and r[0]}
    body, nf = layout(before.values())
    if nf < 3:
        raise SystemExit("fewer than 3 fields found; not a useful family")
    decl = "struct %s {\n%s\n};" % (name, "\n".join(body))
    import idapro
    if idapro.open_database(i64, False) != 0:
        raise SystemExit("open failed")
    import ida_hexrays, ida_typeinf, idc
    ida_hexrays.init_hexrays_plugin()
    til = ida_typeinf.get_idati()
    if ida_typeinf.parse_decls(til, decl, None, ida_typeinf.HTI_DCL) != 0:
        idapro.close_database(False)
        raise SystemExit("struct declaration did not parse:\n" + decl)
    con.execute("create table if not exists typebench(name text, ea integer, before_casts real, after_casts real, "
                "before_raw integer, after_raw integer, before_tokens integer, after_tokens integer)")
    for e, old in before.items():
        cf = ida_hexrays.decompile(e)
        if cf is None:
            continue
        proto = ida_typeinf.tinfo_t()
        if not cf.get_func_type(proto):
            continue
        fd = ida_typeinf.func_type_data_t()
        proto.get_func_details(fd)
        if fd.size() == 0:
            continue
        pt = ida_typeinf.tinfo_t()
        pt.get_named_type(til, name)
        ptr = ida_typeinf.tinfo_t()
        ptr.create_ptr(pt)
        fd[0].type = ptr
        newt = ida_typeinf.tinfo_t()
        newt.create_func(fd)
        ida_typeinf.apply_tinfo(e, newt, ida_typeinf.TINFO_DEFINITE)
        new = str(ida_hexrays.decompile(e, None, ida_hexrays.DECOMP_NO_CACHE))
        b, a_ = metrics(old), metrics(new)
        con.execute("insert into typebench values(?,?,?,?,?,?,?,?)", (name, e, b[0], a_[0], b[1], a_[1], b[2], a_[2]))
    con.commit()
    rows = con.execute("select count(*), avg(before_casts), avg(after_casts), sum(before_raw), sum(after_raw), "
                       "sum(before_tokens), sum(after_tokens) from typebench where name=?", (name,)).fetchone()
    print("%s: %d fields; %d functions: casts/100 lines %.1f -> %.1f, raw a1+N %d -> %d, tokens %d -> %d" %
          ((name, nf) + rows))
    idapro.close_database("--save" in sys.argv)


if __name__ == "__main__":
    main()
