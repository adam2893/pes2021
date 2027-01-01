#!/usr/bin/env python3
"""The coverage register of the original's offline interface: docs/interface-audit.tsv, one row per page, changed by hand as work goes on.

  interface_coverage.py            prints the counts by part and by stage
  interface_coverage.py --check    the same and fails if the table is inconsistent: pages lost or doubled, unknown words, register rows that
                                   do not exist, a page that is not done and has no stage, or other numbers in docs/interface-audit.md
"""
import collections
import csv
import re
import sys
from pathlib import Path

DOCS = Path(__file__).resolve().parents[2] / "docs"
PAGES = 667
CLASSES = ["full", "partly", "missing", "match", "graphics", "excluded"]
ORIGINAL = {"seen", "in its stage", "files only", "-"}


def problems(rows, register, document):
    out = []
    if len(rows) != PAGES or len({r["page"] for r in rows}) != PAGES:
        out.append(f"{len(rows)} rows, {len({r['page'] for r in rows})} pages, expected {PAGES}")
    for r in rows:
        if r["class"] not in CLASSES or r["original"] not in ORIGINAL or None in r.values():
            out.append(f"{r['page']}: unknown word or missing column")
        if r["class"] not in ("full", "excluded") and not r["stage"].startswith(("UI-", "next migration")):
            out.append(f"{r['page']}: no stage")
        if r["class"] == "excluded" and len(r["missing"]) < 5:
            out.append(f"{r['page']}: excluded without a reason")
        for i in re.findall(r"\b(?:UI-[AP]\d+|PH-\d+|S1[DE]-\d+)\b", r["register"]):
            if not re.search(rf"^\| \**{i}\** \|", register, re.M):
                out.append(f"{r['page']}: {i} is not in the register")
    n = collections.Counter(r["class"] for r in rows)
    line = "| **Together** | " + " | ".join(f"**{v}**" for v in [len(rows)] + [n[c] for c in CLASSES]) + " |"
    if line not in document:
        out.append("docs/interface-audit.md does not hold the line: " + line)
    return out


def main():
    rows = list(csv.DictReader(open(DOCS / "interface-audit.tsv", encoding="utf-8"), delimiter="\t"))
    n = collections.Counter(r["class"] for r in rows)
    print(f"{PAGES - n['excluded']} pages in scope: " + ", ".join(f"{c} {n[c]}" for c in CLASSES))
    for s, k in sorted(collections.Counter(r["stage"] for r in rows if r["class"] not in ("full", "excluded")).items()):
        print(f"  {s}: {k}")
    if "--check" in sys.argv:
        bad = problems(rows, (DOCS / "s1b-obligations.md").read_text(), (DOCS / "interface-audit.md").read_text())
        print("\n".join(bad[:20]) or "interface coverage ok")
        return 1 if bad else 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
