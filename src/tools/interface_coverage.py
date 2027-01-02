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


def stages(document):
    """What the table in docs/interface-audit.md says of each stage: (verified, accepted)."""
    table = document.split("| Stage | Full pass | Play test | Accepted |", 1)[-1].split("\n\n", 1)[0]
    cells = [[c.strip() for c in line.strip("| ").split("|")] for line in table.splitlines() if line.startswith(("| UI-", "| AU-"))]
    return {c[0]: (c[1] != "open", bool(re.fullmatch(r"\d{4}-\d\d-\d\d", c[3])), c[2]) for c in cells}


def problems(rows, register, document):
    out = []
    known = stages(document)
    for name, (verified, accepted, play_test) in known.items():
        if accepted and not (verified and play_test == "passed"):
            out.append(f"{name}: accepted without a pass or a play test")
    if len(rows) != PAGES or len({r["page"] for r in rows}) != PAGES:
        out.append(f"{len(rows)} rows, {len({r['page'] for r in rows})} pages, expected {PAGES}")
    for r in rows:
        if r["class"] not in CLASSES or r["original"] not in ORIGINAL or None in r.values():
            out.append(f"{r['page']}: unknown word or missing column")
        if r["class"] not in ("full", "excluded") and not r["stage"].startswith(("UI-", "next migration")):
            out.append(f"{r['page']}: no stage")
        if (r["class"] in ("full", "partly")) != (r["built"] in known):
            out.append(f"{r['page']}: the stage that built it is wrong or missing")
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
    known = stages((DOCS / "interface-audit.md").read_text())
    for c in ("full", "partly"):
        built = [r for r in rows if r["class"] == c]
        verified, accepted = (sum(known.get(r["built"], (False,) * 3)[i] for r in built) for i in (0, 1))
        print(f"  {c}: built {len(built)}, verified by a full pass {verified}, accepted {accepted}")
    for s, k in sorted(collections.Counter(r["stage"] for r in rows if r["class"] not in ("full", "excluded")).items()):
        print(f"  {s}: {k}")
    if "--check" in sys.argv:
        bad = problems(rows, (DOCS / "s1b-obligations.md").read_text(), (DOCS / "interface-audit.md").read_text())
        print("\n".join(bad[:20]) or "interface coverage ok")
        return 1 if bad else 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
