#!/usr/bin/env python3
"""Focused test for src/tools/vm/cdb_lint.py and the lint gate in push_probe.sh (no VM contact)."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
VM = os.path.join(ROOT, "src", "tools", "vm")
sys.path.insert(0, VM)
import cdb_lint  # noqa: E402

BAD = {
    # session 139 R4 day_r4.txt try 1 (froze the game at the first day step)
    "$$ Day marker (EditData +0x1642A24; day, month)": "semicolon-in-comment",
    # probe 62 b62_final.txt (froze at BuildSeason entry)
    "$$ Probe 62: BuildSeason entry (S0); arms its return": "semicolon-in-comment",
    ".if (@$t1 != 0) { $$>< C:/games/PES2021/probe6/x.txt }": "script-in-if",
    ".if (@$t1 != 0) {\n  r $t2 = 1\n  $$>< C:/x.txt\n}": "script-in-if",
    ".if (@$t1) { r $t2 = 1 } .else { $$<C:/x.txt }": "script-in-if",
    ".if (@$t1) { .block { $$>< C:/x.txt } }": "script-in-if",   # probe 102 form: no runtime evidence
    "kc 20": "kc",
    'bp 0x140f04c70 ".if (@$t1) { $$>< C:/x.txt }"': "script-in-if",  # a quoted command is linted too
    'bp 0x140f04c70 "r $t1 = 1 ; kc ; gc"': "kc",
}

GOOD = [
    "$$ Probe 140: a plain comment, no semicolon",
    "r $t1 = 0 ; $$ trailing comment after a command is fine",
    "$$>< C:/games/PES2021/probe6/ct.txt",
    'sxe -c "$$>< C:/games/PES2021/probe6/ct104.txt" ld:imm32',
    '.if (@$t10 == 0) { ba3 e1 0x140f56090 "$$>< C:/x.txt" } .else { ba3 e1 0x140f141da "$$>< C:/y.txt" }',
    ".block { .if (@$t6 != 0) { $$>< C:/games/PES2021/probe6/e99_ct.txt } }",   # probe 99b, runtime-proven
    ".if (@$t1) { r $t2 = 1 }\n$$>< C:/x.txt",
    "k 20",
    "kb 25",
    'sxd -c2 ".echo AV2, r, kb 25, q" av',
    '.printf "B104 DAY n=%d date=%08x\\n", @$t14, dwo(@$t3+0x1642a24)',
]


def main():
    failures = []
    for text, rule in BAD.items():
        rules = [r for _, r, _ in cdb_lint.lint_text(text)]
        if rule not in rules:
            failures.append(f"missed {rule}: {text!r} -> {rules}")
    for text in GOOD:
        found = cdb_lint.lint_text(text)
        if found:
            failures.append(f"false positive: {text!r} -> {found}")
    # CRLF scripts (the probe generators write CRLF)
    if not cdb_lint.lint_text("$$ a; b\r\nkb 5\r\n"):
        failures.append("CRLF script not linted")

    with tempfile.TemporaryDirectory() as tmp:
        with open(os.path.join(tmp, "main.txt"), "w", newline="\r\n") as f:
            f.write("$$ Probe X: header; with a semicolon\ng\n")
        with open(os.path.join(tmp, "run.cmd"), "w") as f:
            f.write("echo\n")
        rc = subprocess.run([sys.executable, "-I", os.path.join(VM, "cdb_lint.py"), tmp],
                            capture_output=True, text=True).returncode
        if rc != 1:
            failures.append(f"cdb_lint.py exit {rc} on a bad dir, expected 1")
        # push_probe.sh must stop at the lint before any VM contact (unroutable host as a guard)
        env = dict(os.environ, PES_VM="nobody@192.0.2.1")
        p = subprocess.run(["sh", os.path.join(VM, "push_probe.sh"), tmp], capture_output=True, text=True,
                           env=env, timeout=60)
        if p.returncode != 1 or "nothing copied" not in p.stderr:
            failures.append(f"push_probe.sh did not refuse a bad dir: rc={p.returncode} {p.stderr[-200:]!r}")
        os.remove(os.path.join(tmp, "main.txt"))
        with open(os.path.join(tmp, "main.txt"), "w") as f:
            f.write("$$ clean\ng\n")
        rc = subprocess.run([sys.executable, "-I", os.path.join(VM, "cdb_lint.py"), tmp],
                            capture_output=True, text=True).returncode
        if rc != 0:
            failures.append(f"cdb_lint.py exit {rc} on a clean dir, expected 0")

    for line in failures:
        print("FAIL", line)
    print(f"cdb_lint_test: {len(BAD) + len(GOOD) + 4 - len(failures)} passed, {len(failures)} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
