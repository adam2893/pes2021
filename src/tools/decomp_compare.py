#!/usr/bin/env python3
"""Compare pseudocode of the same functions from several decompiler runs (docs/ida-ghidra-assessment.md).

usage: python3 -I src/tools/decomp_compare.py <out.tsv> <label>=<dir> [<label>=<dir> ...]

Each <dir> holds <va>.c files (src/tools/ida_bench.py, src/tools/ghidra_bench.py). Per function and run:
lines, approximate tokens (characters / 4), goto, switch/case counts, and the set of called names
(FUN_x / sub_X normalised to the address). "missing" lists callees that another run shows and this one
does not: a cheap sign of dropped blocks or unrecovered jump tables, to be confirmed in the disassembly.
Writes the full table to <out.tsv> and prints a short summary.
"""
import re
import sys
from pathlib import Path

SKIP = {"if", "while", "for", "switch", "return", "sizeof", "case", "LOBYTE", "HIBYTE", "LOWORD", "HIWORD",
        "LODWORD", "HIDWORD", "BYTE1", "BYTE2", "BYTE3", "WORD1", "SLODWORD", "SHIDWORD", "CONCAT44", "CONCAT31",
        "CONCAT71", "CONCAT11", "CONCAT22", "SUB41", "SUB81", "SUB84", "ZEXT48", "SEXT48", "ZEXT14", "ZEXT18"}


def callees(text: str) -> set:
    out = set()
    for name in re.findall(r"\b([A-Za-z_][A-Za-z0-9_:]*)\s*\(", text):
        if name in SKIP or name.startswith(("__", "_mm_", "CONCAT", "SUB", "ZEXT", "SEXT")):
            continue
        m = re.fullmatch(r"(?:FUN_|sub_|thunk_FUN_|j_sub_)([0-9A-Fa-f]{6,})", name)
        out.add(("0x" + m.group(1).lower()) if m else name)
    return out


def main():
    out_path = Path(sys.argv[1])
    runs = [(a.split("=", 1)[0], Path(a.split("=", 1)[1])) for a in sys.argv[2:]]
    vas = sorted({p.stem for _, d in runs for p in d.glob("0x*.c")})
    rows = ["va\trun\tlines\ttokens\tgoto\tswitch\tcase\tcallees\tmissing"]
    for va in vas:
        texts = {lab: (d / f"{va}.c").read_text(encoding="utf8") for lab, d in runs if (d / f"{va}.c").exists()}
        calls = {lab: callees(t) for lab, t in texts.items()}
        union = set().union(*calls.values()) if calls else set()
        # a name only counts as missing if it is not a pure naming difference (the function's own name is excluded)
        for lab, t in texts.items():
            first = t.split("(", 1)[0]
            own = set(re.findall(r"[A-Za-z_][A-Za-z0-9_:]*", first)[-1:])
            missing = sorted(union - calls[lab] - own - set().union(*(set(re.findall(r"[A-Za-z_][A-Za-z0-9_:]*", x.split("(", 1)[0])[-1:]) for x in texts.values())))
            rows.append("\t".join(map(str, [va, lab, t.count("\n"), len(t) // 4, len(re.findall(r"\bgoto\b", t)),
                                             len(re.findall(r"\bswitch\b", t)), len(re.findall(r"\bcase\b", t)),
                                             len(calls[lab]), ",".join(missing)])))
    out_path.write_text("\n".join(rows) + "\n", encoding="utf8")
    for r in rows:
        f = r.split("\t")
        print("\t".join(f[:8]) + "\t" + str(len(f[8].split(",")) if f[8] and f[0] != "va" else f[8]))


if __name__ == "__main__":
    main()
