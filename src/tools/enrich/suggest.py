#!/usr/bin/env python3
"""Stage G plumbing: build cluster briefs for semantic naming and import the proposals as `suggested`.

usage:
  python3 src/tools/enrich/suggest.py brief <ps4_ref.sqlite> <out.md> <rva> [<rva> ...] [--hide-known] [--max-lines N]
  python3 src/tools/enrich/suggest.py import <ps4_ref.sqlite> <proposals.tsv> <source-label>
  python3 src/tools/enrich/suggest.py score <ps4_ref.sqlite> <proposals.tsv>

brief   writes one markdown file with, per function: pseudocode (truncated to N lines, default 120), callers and
        callees with their names or proposals, strings, constants, cluster area. Known project identities are
        given as context, or hidden with --hide-known (benchmark mode). Neighbours that already carry a
        suggestion are shown with it, so identities propagate through the call graph cluster by cluster.
import  reads TSV rows `rva  name  role  subsystem  evidence` (header optional) into table suggest(ea, name, role,
        subsystem, evidence, source, ts). Never touches func names, IDA or db/seeds.
score   compares proposals with the project names in `known` (held-out benchmark): exact name, same subsystem
        prefix (first `_` token), and token overlap.
The brief is derived material: write it under private-reference/enrichment/.
"""
import json
import re
import sqlite3
import sys
import time
import zlib


def label(con, ea):
    r = con.execute("select name from func where ea=?", (ea,)).fetchone()
    s = con.execute("select name from suggest where ea=? order by ts desc limit 1", (ea,)).fetchone()
    return (r[0] if r else "?") + (" (suggested: %s)" % s[0] if s else "")


def brief(con, out, eas, hide, max_lines):
    con.execute("create table if not exists suggest(ea integer, name text, role text, subsystem text, evidence text, "
                "source text, ts text)")
    known = {} if hide else dict(con.execute("select ea, name || ' [' || identity_conf || ']' from known"))
    parts = ["# Naming brief (%d functions). PS4 eboot, RVAs at image base 0.\n" % len(eas),
             "Propose for each function: name (Subsystem_Area_Action), role (one line), subsystem, evidence "
             "(what in the code supports it). Write `unknown` rather than inventing. Output TSV: "
             "rva<TAB>name<TAB>role<TAB>subsystem<TAB>evidence\n"]
    for ea in eas:
        f = con.execute("select size, name from func where ea=?", (ea,)).fetchone()
        d = con.execute("select status, code, sig from dec where ea=?", (ea,)).fetchone()
        code = zlib.decompress(d[1]).decode() if d and d[1] else "(no pseudocode: %s)" % (d[0] if d else "not exported")
        lines = code.splitlines()
        if len(lines) > max_lines:
            code = "\n".join(lines[:max_lines]) + "\n... (%d more lines)" % (len(lines) - max_lines)
        if hide:
            code = re.sub(r"\b[A-Z][A-Za-z0-9]+_[A-Za-z0-9_]+\b", lambda m: m.group(0) if m.group(0).startswith(
                ("sub_", "loc_", "LABEL_", "dword_", "qword_", "byte_", "word_", "unk_", "off_")) else "sub_hidden", code)
        callers = [label(con, s) + "@" + hex(s) for (s,) in con.execute(
            "select distinct src from call where dst=? limit 12", (ea,))]
        callees = [label(con, x & 0xFFFFFFFFFFFFFFFF) + "@" + hex(x & 0xFFFFFFFFFFFFFFFF) for (x,) in con.execute(
            "select distinct dst from call where src=? limit 25", (ea,))]
        strs = [t for (t,) in con.execute("select text from sref where func=? limit 15", (ea,))]
        area = con.execute("select area from cluster_info join cluster using(cid) where ea=?", (ea,)).fetchone() if \
            con.execute("select 1 from sqlite_master where name='cluster'").fetchone() else None
        parts.append("\n## %s size %d%s\n" % (hex(ea), f[0] if f else 0,
                                                 " known: " + known[ea] if ea in known else ""))
        parts.append("cluster area: %s\ncallers: %s\ncallees: %s\nstrings: %s\n" %
                     (area[0] if area else None, callers, callees, json.dumps(strs)))
        parts.append("```c\n%s\n```\n" % code)
    open(out, "w").write("".join(parts))
    print("brief: %d functions -> %s" % (len(eas), out))


def read_tsv(path):
    rows = []
    for line in open(path):
        c = line.rstrip("\n").split("\t")
        if len(c) < 2 or not c[0].startswith("0x"):
            continue
        rows.append((int(c[0], 16), c[1], *(c[2:5] + [""] * (5 - len(c)))[:3]))
    return rows


def main():
    a = sys.argv[1:]
    if len(a) < 3:
        raise SystemExit(__doc__)
    cmd, ref = a[0], a[1]
    con = sqlite3.connect(ref)
    con.execute("create table if not exists suggest(ea integer, name text, role text, subsystem text, evidence text, "
                "source text, ts text)")
    if cmd == "brief":
        ml = int(a[a.index("--max-lines") + 1]) if "--max-lines" in a else 120
        eas = [int(x, 16) for x in a[3:] if x.startswith("0x")]
        brief(con, a[2], eas, "--hide-known" in a, ml)
    elif cmd == "import":
        rows = read_tsv(a[2])
        ts = time.strftime("%Y-%m-%dT%H:%M:%S")
        con.executemany("insert into suggest values(?,?,?,?,?,?,?)",
                        [(ea, n, r, s, e, a[3], ts) for ea, n, r, s, e in rows if n and n != "unknown"])
        con.commit()
        print("imported %d proposals (%d unknown skipped)" % (sum(1 for r in rows if r[1] != "unknown"),
                                                              sum(1 for r in rows if r[1] == "unknown")))
    elif cmd == "score":
        known = dict(con.execute("select ea, name from known"))
        n = exact = sub = 0
        tok = 0.0
        for ea, name, *_ in read_tsv(a[2]):
            if ea not in known:
                continue
            n += 1
            k = known[ea]
            exact += name == k
            sub += name.split("_")[0].lower() == k.split("_")[0].lower()
            tk = lambda s: set(t.lower() for t in re.findall(r"[A-Z]?[a-z]+|[A-Z]+(?![a-z])|\d+", s))  # noqa: E731
            tok += len(tk(name) & tk(k)) / max(len(tk(name) | tk(k)), 1)
        print("scored %d: exact %d, same subsystem prefix %d (%.0f%%), mean token Jaccard %.2f" %
              (n, exact, sub, 100 * sub / max(n, 1), tok / max(n, 1)))
    con.commit()


if __name__ == "__main__":
    main()
