#!/usr/bin/env python3
"""Compare two Ghidra projects' functions.jsonl exports (original vs corrected import).

usage: python3 -I src/tools/ghidra_project_compare.py <old functions.jsonl> <new functions.jsonl> <out.tsv>

Writes one row per consequential difference: kind (only_old, only_new, boundary), entry, old/new end and size,
and "cited" = where the address appears (FINDINGS.md, db/seeds, both, or empty). Functions inside the
.impdata span (0x143D14000 and above) are counted separately and never listed (fail closed: protected space is
not compared beyond eligibility). Prints a summary of 20 lines or fewer.
"""
import json
import re
import sys
from collections import Counter
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
IMPDATA = 0x143D14000


def load(path):
    out = {}
    for line in open(path, encoding="utf8"):
        d = json.loads(line)
        out[int(d["entry"], 16)] = (int(d["end"], 16), int(d.get("size", 0)), d.get("name", ""))
    return out


def cited():
    refs = {}
    text = (REPO / "FINDINGS.md").read_text(encoding="utf8", errors="replace")
    for m in re.findall(r"(?:0x|FUN_|sub_)(14[0-9A-Fa-f]{7})", text):
        refs.setdefault(int(m, 16), set()).add("findings")
    for f in (REPO / "db" / "seeds").rglob("*.tsv"):
        for m in re.findall(r"0x(14[0-9A-Fa-f]{7})", f.read_text(encoding="utf8", errors="replace")):
            refs.setdefault(int(m, 16), set()).add("seeds")
    return refs


def main():
    old, new, out = load(sys.argv[1]), load(sys.argv[2]), Path(sys.argv[3])
    refs = cited()
    rows, c = [], Counter()
    for ea in sorted(set(old) | set(new)):
        if ea >= IMPDATA:
            c["impdata_" + ("both" if ea in old and ea in new else "old" if ea in old else "new")] += 1
            continue
        o, n = old.get(ea), new.get(ea)
        kind = "only_old" if n is None else "only_new" if o is None else ("boundary" if (o[0], o[1]) != (n[0], n[1]) else None)
        if kind is None:
            c["same"] += 1
            continue
        c[kind] += 1
        where = ",".join(sorted(refs.get(ea, ())))
        if where:
            c[kind + "_cited"] += 1
        rows.append("\t".join([kind, hex(ea), hex(o[0]) if o else "", hex(n[0]) if n else "",
                               str(o[1]) if o else "", str(n[1]) if n else "", (o or n)[2], where]))
    out.write_text("kind\tentry\told_end\tnew_end\told_size\tnew_size\tname\tcited\n" + "\n".join(rows) + "\n",
                   encoding="utf8")
    print(json.dumps(dict(sorted(c.items()))))
    sizes = Counter()
    for r in rows:
        k, _, _, _, os_, ns, _, _ = r.split("\t")
        if k == "boundary":
            sizes["grew" if int(ns) > int(os_) else "shrank"] += 1
    print(json.dumps(sizes))


if __name__ == "__main__":
    main()
