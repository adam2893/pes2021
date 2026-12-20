#!/usr/bin/env python3
"""Mandatory lint for cdb probe scripts before they reach the VM (user decision "Session 139 closure", 2026-12-20).

Each rule is a mistake that froze a probe run (memory "cdb probe pitfalls"):
  semicolon-in-comment  a `$$` comment ends at `;`, so the rest of the line runs as a command (probes 62, R4)
  script-in-if          `$$><` (or `$$<`, `$$>a<`) inside a `.if` / `.elsif` / `.else` block. Only allowed form: the whole
                        `.if` inside an outer `.block { }` (runtime-proven, probe 99b `f99_ans.txt` -> `f99_dump.txt` dumps)
  kc                    `kc` instead of `k` (no return addresses)

usage: cdb_lint.py <file-or-dir>...   (a directory means its top-level *.txt files)
Exit 0 when clean, 1 on any finding, 2 on a usage or read error. Fail closed: no warnings mode, no suppressions.
"""
import os
import re
import sys

SCRIPT_RUN = re.compile(r"\$\$>?a?<")          # $$<  $$><  $$>a<
CONTROL = re.compile(r"\.(if|elsif|else|block)\b")
KC = re.compile(r"(?:^|[\s;{\"])kc(?:\s|$|;|\"|})")


def _script_run_unsafe(stack):
    """A script run is unsafe inside a conditional block unless a .block encloses the outermost conditional."""
    if "if" not in stack:
        return False
    return "block" not in stack[:stack.index("if")]


def lint_text(text):
    """Return a list of (line_number, rule, line_text)."""
    findings = []
    stack = []      # one entry per open brace: "if" (.if / .elsif / .else), "block" (.block) or None
    pending_control = None
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.rstrip("\r")
        i = 0
        code = []   # the line without comment text, for the kc rule
        while i < len(line):
            run = SCRIPT_RUN.match(line, i)
            if run:
                if _script_run_unsafe(stack):
                    findings.append((number, "script-in-if", line))
                code.append(run.group(0))
                i = run.end()
                continue
            if line.startswith("$$", i):
                end = line.find(";", i)
                if end >= 0:
                    findings.append((number, "semicolon-in-comment", line))
                    i = end + 1
                    continue
                break                       # comment runs to the end of the line
            control = CONTROL.match(line, i)
            if control:
                pending_control = "block" if control.group(1) == "block" else "if"
                code.append(control.group(0))
                i = control.end()
                continue
            ch = line[i]
            if ch == '"':
                # A quoted command string (bp / ba / sxe -c) runs later in its own context: lint it as its own script.
                j = i + 1
                while j < len(line) and line[j] != '"':
                    j += 2 if line[j] == "\\" else 1
                inner = line[i + 1:j].replace('\\"', '"')
                findings.extend((number, rule, line) for _, rule, _ in lint_text(inner))
                code.append('""')
                i = j + 1
                continue
            if ch == "{":
                stack.append(pending_control)
                pending_control = None
            elif ch == "}":
                if stack:
                    stack.pop()
            elif ch == ";":
                pending_control = None
            code.append(ch)
            i += 1
        if KC.search("".join(code)):
            findings.append((number, "kc", line))
    return findings


def script_paths(arg):
    if os.path.isdir(arg):
        return sorted(os.path.join(arg, n) for n in os.listdir(arg)
                      if n.lower().endswith(".txt") and os.path.isfile(os.path.join(arg, n)))
    return [arg]


def main(argv):
    if not argv:
        print(__doc__.strip().splitlines()[-2], file=sys.stderr)
        return 2
    total, checked = 0, 0
    for arg in argv:
        for path in script_paths(arg):
            try:
                with open(path, encoding="utf-8", errors="strict") as f:
                    text = f.read()
            except (OSError, UnicodeDecodeError) as e:
                print(f"{path}: cannot read: {e}", file=sys.stderr)
                return 2
            checked += 1
            for number, rule, line in lint_text(text):
                print(f"{path}:{number}: {rule}: {line.strip()}")
                total += 1
    print(f"cdb_lint: {checked} script(s), {total} finding(s)", file=sys.stderr)
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
