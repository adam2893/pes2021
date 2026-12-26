#!/usr/bin/env python3
"""Find Windows<->PS4 function pairs written in project notes but not registered in db/seeds/ps4 (Stage D).

usage: python3 src/tools/enrich/mapscan.py <ps4_ref.sqlite> [--write]

Scans FINDINGS.md, docs/, research/ and private-reference notes (*.md, *.txt; enrichment/ excluded) line by line.
A pair is a Windows address (0x14xxxxxxx or sub_14xxxxxxx) and a PS4 address written as `PS4 0x...`,
`PS4 twin sub_...`, `PS4 sub_...` or `= PS4 ...` in the same line, the Windows address nearest before the PS4
one. Each pair keeps its source lines and an excerpt; flags record whether the text says both bodies were read
("both read", "equivalent", "identical", "same") or marks it a candidate ("candidate", "?", "likely", "to check").
--write stores table known_notes(ps4_ea, win_ea, win_name, in_seeds, both_read, tentative, sources, excerpt) and
writes mapscan/pairs.tsv. The written equivalence class is `noted`: the text's own wording is the evidence; nothing
is promoted (guide 8.1: mapped pairs start as `guess` until checked).
"""
import glob
import os
import re
import sqlite3
import sys
from pathlib import Path
from collections import defaultdict

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import MAIN, PRIVATE  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
PR = PRIVATE
WIN = re.compile(r"\b(?:sub_|0x)(14[0-9A-Fa-f]{7})\b")
PS4 = re.compile(r"(?i)\bPS4\b(?:\s+(?:twin|body|equivalent|function|candidate|address))?\s*(?:is\s+|=\s*)?(?:sub_|0x)([0-9A-Fa-f]{5,7})\b")
STRONG = re.compile(r"(?i)both read|equivalent|identical|\bsame\b")
WEAK = re.compile(r"(?i)candidate|likely|to check|\?|unclear|probabl|guess")


def files():
    out = [os.path.join(MAIN, "FINDINGS.md")]
    for pat in ("docs/**/*.md", "research/**/*.md", "research/**/*.txt"):
        out += glob.glob(os.path.join(MAIN, pat), recursive=True)
    for pat in ("**/*.md", "**/*.txt"):
        out += [p for p in glob.glob(os.path.join(PR, pat), recursive=True)
                if "/enrichment/" not in p and "/wt/" not in p and "claude-memory" not in p and "/ext/" not in p]
    return [f for f in out if os.path.isfile(f) and os.path.getsize(f) < 20_000_000]


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    ref = sys.argv[1]
    seeds = {}
    for line in open(os.path.join(MAIN, "db/seeds/ps4/functions.tsv")):  # main checkout, not this worktree
        if line.startswith("0x"):
            c = line.split("\t")
            seeds[int(c[0], 16)] = int(c[3], 16) if c[3].startswith("0x") else None
    m = sqlite3.connect("file:%s/db/functions.sqlite?mode=ro" % MAIN, uri=True)
    wnames = dict(m.execute("select pc_addr, name from functions where name is not null"))
    byname = {n: a for a, n in wnames.items()}
    IDENT = re.compile(r"\b[A-Z][A-Za-z0-9]*_[A-Za-z0-9_]+\b")
    pairs = defaultdict(lambda: {"src": [], "ex": "", "strong": False, "weak": False, "how": set()})
    for f in files():
        try:
            lines = open(f, errors="replace").read().splitlines()
        except OSError:
            continue
        for i, line in enumerate(lines):
            if "PS4" not in line and "ps4" not in line:
                continue
            for pm in PS4.finditer(line):
                p = int(pm.group(1), 16)
                if p >= 0x4800000:
                    continue  # data/relro, not code
                head = line[:pm.start()]
                before = [(x.start(), int(x.group(1), 16), "address") for x in WIN.finditer(head)]
                before += [(x.start(), byname[x.group(0)], "name") for x in IDENT.finditer(head) if x.group(0) in byname]
                if not before:
                    continue
                pos, w, how = max(before)
                if pm.start() - pos > 160:
                    continue  # too far apart to be the same statement
                ctx = line[max(0, pos - 40): pm.end() + 60]
                k = pairs[(p, w)]
                k["src"].append("%s:%d" % (f.replace(PR, "PR").replace(MAIN + "/", ""), i + 1))
                k["ex"] = k["ex"] or ctx.strip()
                k["how"].add(how)
                k["strong"] |= bool(STRONG.search(ctx))
                k["weak"] |= bool(WEAK.search(ctx))
    rows = []
    for (p, w), k in sorted(pairs.items()):
        in_seeds = "pair" if seeds.get(p) == w else ("ps4-only" if p in seeds else "no")
        rows.append((p, w, wnames.get(w), in_seeds, int(k["strong"]), int(k["weak"]), "; ".join(sorted(set(k["src"]))[:8]),
                     "[%s] %s" % ("+".join(sorted(k["how"])), k["ex"][:300])))
    new = [r for r in rows if r[3] != "pair"]
    print("pairs found %d: already registered %d, PS4 side registered with another/no Windows %d, unregistered %d" %
          (len(rows), sum(r[3] == "pair" for r in rows), sum(r[3] == "ps4-only" for r in rows),
           sum(r[3] == "no" for r in rows)))
    print("unregistered or differing: both-read wording %d, tentative wording %d" %
          (sum(r[4] for r in new), sum(r[5] for r in new)))
    if "--write" in sys.argv:
        con = sqlite3.connect(ref, timeout=300)  # the exporter commits every 200 functions
        con.execute("drop table if exists known_notes")
        con.execute("create table known_notes(ps4_ea integer, win_ea integer, win_name text, in_seeds text, "
                    "both_read integer, tentative integer, sources text, excerpt text)")
        con.executemany("insert into known_notes values(?,?,?,?,?,?,?,?)", rows)
        con.commit()
        os.makedirs(os.path.join(PR, "enrichment/mapscan"), exist_ok=True)
        with open(os.path.join(PR, "enrichment/mapscan/pairs.tsv"), "w") as fh:
            fh.write("ps4_rva\twin_va\twin_name\tin_seeds\tboth_read\ttentative\tsources\texcerpt\n")
            for r in rows:
                fh.write("%s\t%s\t%s\t%s\t%d\t%d\t%s\t%s\n" % ((hex(r[0]), hex(r[1])) + r[2:]))


if __name__ == "__main__":
    main()


def import_historical(ref, path=f"{PRIVATE}/pesrecomp/local/evidence/match_v2.jsonl"):
    """pesrecomp engine_match.py output of 2026-11-02 (analysis/PS4_MATCH_RESULTS.md): string-anchored, PS4 side from
    the flawed Ghidra project (same image base 0). Kept as table historical_match with its own status and score;
    never an anchor or benchmark truth (its scorer requires a shared string)."""
    import json
    con = sqlite3.connect(ref, timeout=300)
    con.execute("drop table if exists historical_match")
    con.execute("create table historical_match(win_ea integer, status text, rank integer, ps4_ea integer, score real, "
                "band text, strings text)")
    n = 0
    for line in open(path):
        r = json.loads(line)
        if r.get("status") not in ("matched", "ambiguous"):
            continue
        for i, c in enumerate(r["candidates"][:5]):
            con.execute("insert into historical_match values(?,?,?,?,?,?,?)",
                        (int(r["entry"], 16), r["status"], i + 1, int(c["entry"], 16), c["score"], c.get("confidence_band"),
                         json.dumps([s["t"] for s in c.get("evidence", {}).get("strings", [])][:5])))
            n += 1
    con.execute("create index if not exists hist_w on historical_match(win_ea)")
    con.commit()
    print("historical_match: %d candidate rows" % n)


if __name__ == "__main__" and "--historical" in sys.argv:
    import_historical(sys.argv[1])
