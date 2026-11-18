#!/usr/bin/env python3
"""Export public PES research metadata from explicitly selected source files.

This is intentionally separate from summary.json. It publishes original research
notes, function names, addresses and port metadata, not executable bytes, game
assets, disassembly dumps or arbitrary files from the private repository.
"""
import csv
import json
import re
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SEEDS = ROOT / "db" / "seeds"
OUTPUT = ROOT / "docs" / "data.json"


def records(folder, columns):
    result = []
    for path in sorted(folder.glob("*.tsv")):
        with path.open(encoding="utf-8-sig", errors="replace", newline="") as stream:
            reader = csv.reader(stream, delimiter="\t")
            for row in reader:
                if not row or not row[0].strip() or row[0].lstrip().startswith("#"):
                    continue
                if len(row) < len(columns):
                    continue
                entry = {name: row[i].strip() for i, name in enumerate(columns)}
                entry["source"] = str(path.relative_to(ROOT))
                result.append(entry)
    return result


def findings():
    # Preserve the notebook's wording and correction history. Only this named
    # research notebook is exported; no other private files are traversed.
    path = ROOT / "FINDINGS.md"
    content = path.read_text(encoding="utf-8", errors="replace")
    # Avoid leaking absolute local home-directory paths in public notes.
    content = re.sub(r"/Users/[^/\\s`]+/", "/Users/[redacted]/", content)
    content = re.sub(r"/home/[^/\\s`]+/", "/home/[redacted]/", content)
    sections = re.split(r"(?=^## \d{4}-\d{2}-\d{2}:)", content, flags=re.M)
    result = []
    for section in sections:
        match = re.match(r"^## (\d{4}-\d{2}-\d{2}): ([^\n]+)", section)
        if match:
            result.append({"date": match.group(1), "title": match.group(2),
                           "body": section[match.end():].strip()})
    return result


def main():
    functions = records(SEEDS, ("address", "name", "confidence", "reviewed", "evidence"))
    # Some name seeds use a different schema. Publish them as separate data
    # records without assuming that column 2 is a function name.
    data_seeds = records(SEEDS / "data", ("address", "field1", "field2", "field3", "evidence"))
    ports = records(SEEDS / "ports", ("address", "status", "fidelity", "implementation", "evidence"))
    document = {
        "updated": date.today().isoformat(),
        "description": "Community research metadata, not game source or assets. Confidence labels are provisional.",
        "functions": functions,
        "data_seeds": data_seeds,
        "ports": ports,
        "findings": findings(),
    }
    OUTPUT.write_text(json.dumps(document, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"wrote {OUTPUT}: {len(functions)} functions, {len(ports)} ports, {len(document['findings'])} findings")


if __name__ == "__main__":
    main()
