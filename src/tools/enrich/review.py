#!/usr/bin/env python3
"""Independent review of matcher output: blind brief from both pseudocodes, verdict import (requirement 2).

usage:
  python3 src/tools/enrich/review.py brief  <ref> <review_dir>   (needs <review_dir>/sample.txt "win ps4 class signals"
                                                                  and ida_query output in <review_dir>/ida/win/)
  python3 src/tools/enrich/review.py import <ref> <review_dir> <reviewer-label>

The brief shows only the two bodies (no class, signals or scores), so the reviewer judges blind; key.tsv keeps the
mapping. Verdicts (pair_id, same|different|unsure, reason) go to table xreview. A review never promotes a match.
"""
import json
import re
import sqlite3
import sys
import time
import zlib


def cut(s, n=220):
    """Drop Hex-Rays local declarations (`  type vN; // reg/stack`), which filled whole truncated excerpts in review
    2, then keep the first n lines of the body."""
    lines = [l for l in s.splitlines() if not re.match(r"^\s+[\w\s\*\[\]:<>,]+\b[va]\d+(\[\d+\])?;\s*//", l)]
    return "\n".join(lines[:n]) + ("\n... (%d more lines)" % (len(lines) - n) if len(lines) > n else "")


def brief(ref, d):
    con = sqlite3.connect("file:%s?mode=ro" % ref, uri=True)
    rows = [line.split() for line in open(d + "/sample.txt") if line.strip()]
    out = ["# Blind review: are these Windows (MSVC, PES2021.exe 1.01) and PS4 (clang, eboot) functions the same "
           "source function?\n\nDifferent compilers and builds: expect inlining differences, other variable names, "
           "struct offset shifts. Judge by logic, call structure, constants, strings. Answer one TSV line per pair: "
           "pair_id<TAB>verdict(same|different|unsure)<TAB>reason (cite concrete evidence).\n"]
    key = []
    for i, (w, p, st, sig) in enumerate(rows, 1):
        j = json.load(open("%s/ida/win/%s.json" % (d, w)))
        wc = (j.get("decompiled") or {}).get("c") or j.get("error") or "(none)"
        r = con.execute("select code from dec where ea=?", (int(p, 16),)).fetchone()
        pc = zlib.decompress(r[0]).decode() if r and r[0] else "(none)"
        out.append("\n## pair %d\n### Windows %s\n```c\n%s\n```\n### PS4 %s\n```c\n%s\n```\n" % (i, w, cut(wc), p, cut(pc)))
        key.append("%d\t%s\t%s\t%s\t%s\n" % (i, w, p, st, sig))
    open(d + "/brief.md", "w").write("".join(out))
    open(d + "/key.tsv", "w").write("".join(key))
    print("brief: %d pairs" % len(rows))


def do_import(ref, d, reviewer):
    key = {line.split("\t")[0]: line.rstrip("\n").split("\t") for line in open(d + "/key.tsv")}
    con = sqlite3.connect(ref, timeout=300)
    con.execute("create table if not exists xreview(win_ea integer, ps4_ea integer, class text, signals text, "
                "verdict text, reason text, reviewer text, ts text)")
    n = 0
    for line in open(d + "/verdicts.tsv"):
        c = line.rstrip("\n").split("\t")
        if len(c) < 3 or c[0] not in key:
            continue
        _, w, p, st, sig = key[c[0]]
        con.execute("insert into xreview values(?,?,?,?,?,?,?,?)", (int(w, 16), int(p, 16), st, sig, c[1], c[2],
                                                                     reviewer, time.strftime("%Y-%m-%dT%H:%M:%S")))
        n += 1
    con.commit()
    print(n, con.execute("select class, verdict, count(*) from xreview group by 1, 2").fetchall())


if __name__ == "__main__":
    a = sys.argv[1:]
    if len(a) < 3:
        raise SystemExit(__doc__)
    if a[0] == "brief":
        brief(a[1], a[2])
    elif a[0] == "import":
        do_import(a[1], a[2], a[3] if len(a) > 3 else "reviewer")
