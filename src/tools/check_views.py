#!/usr/bin/env python3
"""Nobody outside the career reads the words the original packs its records into: only src/game may (its views are ml/career_view.h).

Exempt, with the reason: the readers of captured memory and of the program file, whose job is to take such words apart, and the research tools beside them.
Prints every use; exit 1 when there is one. A test (`career_views`)."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EXEMPT = ("src/game/", "src/platform/pc/editdata", "src/platform/pc/exe_tables", "src/tools/oracle/", "src/tools/me/")
PACKED = re.compile(
    r"(?:\.|->)(?:w13c|f13c|f14a|f144|f147|f148|f149|w300|w304|w308|w30c|w2f8|w230|w63c|w20|w24|w28|w2a|w2c|w30)\b"  # words kept as the original packs them
    r"|(?:\.|->)dev\[[^\]]*\]\.f\["  # a player's values by number instead of by name
    r"|>>\s*14\b|&\s*0x3FFF\b"  # a team's handle taken apart
    r"|>>\s*16\s*&\s*0xFF\b"  # a date taken apart
)
STRIP = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"', re.S)


def uses(text):
    clean = STRIP.sub(lambda m: "\n" * m.group().count("\n") or " ", text)
    return [(n, line.strip()) for n, line in enumerate(clean.split("\n"), 1) if PACKED.search(line)]


def main():
    assert uses("int a = p.w13c & 1;\n// p.w13c\n\"p.w13c\";\nh >> 14;") == [(1, "int a = p.w13c & 1;"), (4, "h >> 14;")]
    files = [f for f in sorted((ROOT / "src").rglob("*")) if f.suffix in (".cpp", ".h") and not str(f.relative_to(ROOT)).startswith(EXEMPT)]
    found = [(f.relative_to(ROOT), n, line) for f in files for n, line in uses(f.read_text(encoding="utf-8"))]
    for f, n, line in found:
        print(f"{f}:{n}: {line[:140]}")
    print(f"check_views: {len(files)} files outside the career, {len(found)} uses of packed words")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
