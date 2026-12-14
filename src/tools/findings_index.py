#!/usr/bin/env python3
"""Indexed, bounded retrieval from FINDINGS.md (the research archive; never load it whole into a session).

    python3 -I src/tools/findings_index.py                 # every section: start line, length, heading
    python3 -I src/tools/findings_index.py <regex>          # sections whose heading OR body matches (case-insensitive), with hit counts
    python3 -I src/tools/findings_index.py --show <line>    # print the section that starts at (or contains) <line>, capped
    python3 -I src/tools/findings_index.py --show <line> --max 400

Sections are the '## ' and '### ' headings. The archive stays one file because check_names.py, docs/build_data.py,
docs/build_research.py, hindsight_push.py and many FINDINGS "<section>" citations depend on it (session 129 audit).
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PATH = os.path.join(ROOT, "FINDINGS.md")


def sections(lines):
    starts = [i for i, l in enumerate(lines) if l.startswith("## ") or l.startswith("### ")]
    for k, s in enumerate(starts):
        e = starts[k + 1] if k + 1 < len(starts) else len(lines)
        yield s, e


def main(argv):
    lines = open(PATH, encoding="utf-8").read().split("\n")
    if argv[:1] == ["--show"]:
        at = int(argv[1]) - 1
        cap = int(argv[argv.index("--max") + 1]) if "--max" in argv else 200
        for s, e in sections(lines):
            if s <= at < e:
                for i in range(s, min(e, s + cap)):
                    print(f"{i + 1}\t{lines[i]}")
                if e - s > cap:
                    print(f"... {e - s - cap} more lines (use --max or --show {s + cap + 1})")
                return 0
        print("no section contains that line")
        return 1
    rx = re.compile(argv[0], re.I) if argv else None
    for s, e in sections(lines):
        if rx:
            hits = sum(1 for l in lines[s:e] if rx.search(l))
            if not hits:
                continue
            print(f"{s + 1}\t{e - s}\t{hits} hits\t{lines[s][:150]}")
        else:
            print(f"{s + 1}\t{e - s}\t{lines[s][:150]}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
