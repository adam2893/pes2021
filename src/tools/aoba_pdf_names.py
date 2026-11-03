#!/usr/bin/env python3
"""Extract function names from the text of Aoba's PES2021 wiki PDF for use as community seeds.

usage: python3 -I src/tools/aoba_pdf_names.py <aoba.txt> <db/functions.sqlite>
Prints TSV: pc_addr, name, page, status. status: new (catalogued start, unnamed in our db),
named (we already have a name; ours wins), not_start (not a catalogued function start: likely a
PES 2020 address or a mid-function site), conflict (several names for one address).
Rules: "sub_X Name" or "Name(sub_X)" on a line that does not mention PES 2020 / PES 2017.
"""
import re, sqlite3, sys
from collections import defaultdict

text, dbp = sys.argv[1], sys.argv[2]
NAME = r"([A-Z][A-Za-z0-9]*(?:_[A-Za-z0-9]+)*)"
found = defaultdict(lambda: defaultdict(set))  # addr -> name -> pages
page = 0
STOP = {"Checks", "Hardcoded", "Player", "Not", "None", "AND", "Record", "Setter", "Reader"}  # table words, not names
for line in open(text, encoding="utf-8"):
    line = line.replace("\ufb01", "fi").replace("\ufb02", "fl")  # PDF ligatures
    m = re.match(r"=== page (\d+) ===", line)
    if m:
        page = int(m.group(1)); continue
    if re.search(r"PES ?20(20|17)|PES ?2017|PES2020", line):
        continue
    for m in re.finditer(r"\bsub_(1[0-9A-Fa-f]{8})\s+" + NAME, line):
        if m.group(2) not in STOP: found[int(m.group(1), 16)][m.group(2)].add(page)
    for m in re.finditer(NAME + r"\s*\(\s*sub_(1[0-9A-Fa-f]{8})\s*\)", line):
        if m.group(1) not in STOP: found[int(m.group(2), 16)][m.group(1)].add(page)

db = sqlite3.connect(dbp)
for a in sorted(found):
    names = found[a]
    row = db.execute("select name from functions where pc_addr=?", (a,)).fetchone()
    if row is None: status = "not_start"
    elif row[0]: status = "named"
    elif len(names) > 1: status = "conflict"
    else: status = "new"
    for n, pages in sorted(names.items()):
        print("0x%x\t%s\t%s\t%s" % (a, n, ",".join(map(str, sorted(pages))), status))
