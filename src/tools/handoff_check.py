#!/usr/bin/env python3
"""Mechanical staleness check for docs/session-handoff.md. Run before saying the handoff is updated:

    python3 -I src/tools/handoff_check.py

Exit 0 only when every check passes. It checks facts the repository can confirm (save version, gates default baseline, session
numbers across sections, branches called unmerged that are merged, the ctest count, placeholders, the current branch). It cannot
judge prose: after it passes, still read sections 1-8 against what the session did. It also checks the rolling-snapshot structure
and warns when the file exceeds the size target (CLAUDE.md "Handoff maintenance").
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HANDOFF = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "docs", "session-handoff.md")
GATES = os.path.join(ROOT, "private-reference", "remediation", "gates.sh")


def git(*args):
    r = subprocess.run(["git", "-C", ROOT, *args], capture_output=True, text=True)
    return r.returncode, r.stdout.strip()


def sections(text):
    out, cur = {}, "head"
    for line in text.splitlines():
        m = re.match(r"^## (\S+?)\.? ", line)
        if line.startswith("## ") and m:
            cur = m.group(1)
        elif line.startswith("## "):
            cur = line[3:]
        out.setdefault(cur, []).append(line)
    return {k: "\n".join(v) for k, v in out.items()}


def first_bullet(sec):
    m = re.search(r"^- .*?(?=^- |\Z)", sec, re.S | re.M)
    return m.group(0) if m else ""


def main():
    text = open(HANDOFF, encoding="utf-8").read()
    S = sections(text)
    fails = []

    # 1. Session numbers: prompt NEXT == section 1 NEXT; the finished session (NEXT - 1) appears in the header line, 6, 7 and 8.
    prompt = S.get("Continuation", "") or text.split("## 0.")[0]
    pn = re.search(r'NEXT \(session (\d+)\)', prompt)
    s1 = first_bullet(S.get("1", ""))
    sn = re.search(r'NEXT \(session (\d+)\)', s1)
    if not pn or not sn or pn.group(1) != sn.group(1):
        fails.append(f"continuation prompt NEXT {pn and pn.group(1)} != section 1 first bullet NEXT {sn and sn.group(1)}")
    if sn:
        done = int(sn.group(1)) - 1
        pat = re.compile(rf"[Ss]ession {done}\b")
        for name, body in [("header line 3", text.splitlines()[2]), ("section 6 first bullet", first_bullet(S.get("6", ""))),
                           ("section 7 first bullet", first_bullet(S.get("7", ""))), ("section 8 heading + first bullet",
                           S.get("8", "").splitlines()[0] + first_bullet(S.get("8", "")))]:
            if not pat.search(body):
                fails.append(f"{name} does not mention session {done}")

    # 2. Save version.
    ws = open(os.path.join(ROOT, "src/game/ml/world_save.h"), encoding="utf-8").read()
    v = re.search(r"kWorldSaveVersion = (\d+)", ws).group(1)
    s5 = S.get("5", "")
    line = next((l for l in s5.splitlines() if re.match(rf"- Save v{v}\b", l)), None)
    if not line:
        fails.append(f"section 5 has no '- Save v{v}' bullet (kWorldSaveVersion = {v})")
    elif re.search(r"not on master|not merged", s5.split(line, 1)[1].split("\n- ")[0] + line):
        fails.append(f"section 5 says save v{v} is not on master/merged")

    # 3. Gates default baseline named in the prompt.
    if os.path.exists(GATES):
        base = re.search(r"BASE=\$\{4:-(\w+)\}", open(GATES).read()).group(1)
        if f"gates.sh default, {base}" not in prompt:
            fails.append(f"continuation prompt does not name the gates.sh default baseline {base}")

    # 4. Branches called unmerged in the current-state bullets that are in master.
    current = s1 + first_bullet(S.get("5", "")) + first_bullet(S.get("7", "")) + first_bullet(S.get("8", ""))
    for para in re.split(r"\n(?=- )", current):
        if not re.search(r"not merged|NOT merged|not on master", para):
            continue
        for b in set(re.findall(r"`([\w./-]+)`", para)):
            rc, _ = git("rev-parse", "--verify", "-q", f"origin/{b}")
            if rc == 0 and git("merge-base", "--is-ancestor", f"origin/{b}", "origin/master")[0] == 0:
                fails.append(f"current-state bullet calls `{b}` unmerged, but origin/{b} is in origin/master")

    # 5. Current branch named in section 7's first bullet.
    _, br = git("rev-parse", "--abbrev-ref", "HEAD")
    if br != "HEAD" and br not in first_bullet(S.get("7", "")):  # "HEAD": a tree checked out at a commit has no branch to name
        fails.append(f"section 7 first bullet does not name the checked-out branch {br}")

    # 6. ctest count (gates exclude audit_five_seasons) in section 8's first bullet.
    bdir = os.path.join(ROOT, "build-opt")
    if os.path.isdir(bdir):
        r = subprocess.run(["ctest", "-N"], cwd=bdir, capture_output=True, text=True)
        m = re.search(r"Total Tests: (\d+)", r.stdout)
        if m:
            n = int(m.group(1)) - 1
            if f"{n}/{n}" not in first_bullet(S.get("8", "")).replace(" / ", "/"):
                fails.append(f"section 8 first bullet does not report ctest {n}/{n} (ctest -N {m.group(1)} minus audit_five_seasons)")

    # 7. Placeholders.
    for ph in ("RESULT_", "TBD", "XXX", "FILL"):
        if ph in text:
            fails.append(f"placeholder {ph} left in the handoff")

    # 8. Public dashboard data: hard errors fail the check; review flags are printed for the session to assess (CLAUDE.md
    # "Public progress records"); they do not fail it, because only a reader can decide whether a description is out of date.
    r = subprocess.run([sys.executable, os.path.join(ROOT, "docs", "build_data.py"), "--check"], capture_output=True, text=True)
    if r.returncode != 0:
        fails.append("dashboard data: " + (r.stderr or r.stdout).strip().splitlines()[-1])
    for line in r.stdout.splitlines():
        if line.startswith("review flag"):
            print("DASHBOARD", line)

    # 9. Rolling-snapshot structure (CLAUDE.md "Handoff maintenance", user decision 2026-12-15): the eight numbered sections exist; one
    # NEXT block only; no superseded or history blocks kept; size target (warning only: an unusual session may need more).
    for k in ("1", "2", "3", "4", "5", "6", "7", "8"):
        if k not in S:
            fails.append(f"section {k} missing")
    if len(re.findall(r"NEXT \(session \d+\)", S.get("1", ""))) > 1:
        fails.append("section 1 holds more than one NEXT block (replace the superseded one)")
    for marker in ("(Superseded", "(History)", "superseded by"):
        if marker in text:
            fails.append(f"obsolete block marker '{marker}' left in the handoff (move its content to its authoritative document)")
    lines, words = text.count("\n") + 1, len(text.split())
    tokens = int(len(text) / 4)
    if lines > 200 or tokens > 5000:
        print(f"SIZE WARNING: {lines} lines, {words} words, about {tokens} tokens (target 100-200 lines, at most about 5,000 tokens)")
    else:
        print(f"size: {lines} lines, {words} words, about {tokens} tokens")

    for f in fails:
        print("STALE:", f)
    print("handoff_check:", "FAIL" if fails else "ok", f"({len(fails)} issues)")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
