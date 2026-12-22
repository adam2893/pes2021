#!/usr/bin/env python3
"""Append one gate result to docs/verification-log.tsv, the public verification record the dashboard reads.

usage: python3 -I src/tools/gate_record.py <tag> --commit <sha> --baseline <ref> --kind <kind> [--date YYYY-MM-DD]
           [--dir private-reference/remediation] [--out FILE] [--ctest FILE] [--note TEXT] [--log docs/verification-log.tsv]
       python3 -I src/tools/gate_record.py selftest

Run after a gate finishes, in the integration commit (never during the gate: the gated tree stays unchanged). Reads the
gate's saved stdout `<dir>/<tag>.out` (verdict lines of gates.sh) and, when present, `<dir>/ctest_<tag>.txt` for failed
and skipped tests. Only public-safe fields are written: date, tag, kind, commit, baseline, test counts, SAME / DIFF per
comparison group, inputs unchanged or not, and a short note. kind: gate (pre-merge on a branch), post-merge, clean-rerun,
promotion (the run that became a new baseline; its regression column is expected to differ from the old baseline),
fresh (fresh-career integrated audit with resume), integrated (scripted-user integrated audit).
"""
import argparse, datetime, os, re, sys

COLUMNS = ["date", "tag", "kind", "commit", "baseline", "tests_total", "tests_failed", "tests_skipped", "regression",
           "idle", "resume", "inputs", "unsupported_classes", "note"]
KINDS = {"gate", "post-merge", "clean-rerun", "promotion", "fresh", "integrated"}
MAIN = ("METRICS", "LOG", "STATE", "STEPS")


def parse_out(text):
    """Verdicts from gates.sh stdout: {'total', 'regression', 'idle', 'inputs'}; missing parts are None / 'n/a'."""
    total = re.search(r"tests passed(?:, \d+ tests failed)? out of (\d+)", text)
    verdict = dict(re.findall(r"^(?:FRESH )?(IDLE (?:METRICS|LOG|STATE)|RESUME STATE|METRICS|LOG|STATE|STEPS) (SAME|DIFF\w*)",
                              text, re.M))
    # gates.sh and fresh.sh print a verdict only when files are equal; a difference shows as cmp's "differ:" line (or the first diverging step).
    for name, ext, other in re.findall(r"^\S*/((?:audit|state)5[fi]?)_\S+\.(tsv|log) \S*/([a-z]+5[a-z]*)_\S+ differ: ", text, re.M):
        key = "RESUME STATE" if other == "state5fr" else "STATE" if name.startswith("state") else "METRICS" if ext == "tsv" else "LOG"
        verdict["IDLE " + key if name.endswith("i") else key] = "DIFF"
    if re.search(r"^first diverging step", text, re.M):
        verdict["STEPS"] = "DIFF"

    def group(keys):
        seen = {k: verdict[k] for k in keys if k in verdict}
        if not seen:
            return "n/a"
        diff = [k.replace("IDLE ", "") for k, v in seen.items() if v != "SAME"]
        return "SAME" if not diff else "DIFF " + ",".join(diff)

    inputs = re.search(r"INPUTS (UNCHANGED|CHANGED)", text)
    unsup = re.search(r"^unsupported classes:\s*(\d+)", text, re.M)
    return {"total": int(total.group(1)) if total else None, "regression": group(MAIN),
            "idle": group(["IDLE " + k for k in MAIN[:3]]), "resume": group(["RESUME STATE"]),
            "inputs": inputs.group(1).lower() if inputs else "n/a", "unsupported": unsup.group(1) if unsup else "n/a"}


def parse_ctest(text):
    """(total, failed, skipped) from a ctest log; None where absent."""
    m = re.search(r"(\d+)% tests passed, (\d+) tests? failed out of (\d+)", text)
    if m:
        total, failed = int(m.group(3)), int(m.group(2))
    else:
        m = re.search(r"100% tests passed out of (\d+)", text)
        total, failed = (int(m.group(1)), 0) if m else (None, None)
    tail = text.split("The following tests did not run:", 1)
    skipped = len(re.findall(r"\((?:Skipped|Not Run|Disabled)\)", tail[1])) if len(tail) == 2 else (0 if total else None)
    return total, failed, skipped


def row(tag, kind, commit, baseline, date, out_text, ctest_text, note):
    if kind not in KINDS:
        raise SystemExit("kind must be one of " + ", ".join(sorted(KINDS)))
    if not re.fullmatch(r"[0-9a-f]{7,40}", commit):
        raise SystemExit("commit must be a hex sha")
    if re.search(r"[\t\n]|/Users/|private-reference", note):
        raise SystemExit("note must be one public-safe line")
    o = parse_out(out_text)
    total, failed, skipped = parse_ctest(ctest_text) if ctest_text else (o["total"], None, None)
    if total is None and kind not in ("fresh", "integrated"):
        raise SystemExit("no ctest result in the gate output")
    if failed is None:  # gates.sh prints "100% tests passed" only when nothing failed
        failed = 0 if re.search(r"100% tests passed", out_text) else None
    if o["regression"] == "n/a":
        raise SystemExit("no comparison verdicts in the gate output")
    cell = lambda v: "n/a" if total is None else "?" if v is None else str(v)
    return [date, tag, kind, commit[:10], baseline, "n/a" if total is None else str(total), cell(failed), cell(skipped),
            o["regression"], o["idle"], o["resume"], o["inputs"], o["unsupported"], note]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tag")
    ap.add_argument("--commit", required=True)
    ap.add_argument("--baseline", required=True)
    ap.add_argument("--kind", required=True)
    ap.add_argument("--date", default=datetime.date.today().isoformat())
    ap.add_argument("--dir", default="private-reference/remediation")
    ap.add_argument("--note", default="")
    ap.add_argument("--out", help="gate stdout file (default <dir>/<tag>.out)")
    ap.add_argument("--ctest", help="ctest log (default <dir>/ctest_<tag>.txt)")
    ap.add_argument("--log", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "docs",
                                                   "verification-log.tsv"))
    a = ap.parse_args()
    out_text = open(a.out or os.path.join(a.dir, a.tag + ".out")).read()
    cpath = a.ctest or os.path.join(a.dir, "ctest_%s.txt" % a.tag)
    ctest_text = open(cpath).read() if os.path.exists(cpath) else ""
    r = row(a.tag, a.kind, a.commit, a.baseline.upper(), a.date, out_text, ctest_text, a.note)
    new = not os.path.exists(a.log)
    with open(a.log, "a") as fh:
        if new:
            fh.write("# " + "\t".join(COLUMNS) + "\n")
        fh.write("\t".join(r) + "\n")
    print("recorded:", " ".join(r))


def selftest():
    out = ("ctest exit 0\n100% tests passed out of 149\nMETRICS SAME\nLOG SAME\nSTATE SAME\nSTEPS SAME\n"
           "IDLE METRICS SAME\nIDLE LOG SAME\nIDLE STATE SAME\nINPUTS UNCHANGED (763d49925b4578f6)\n")
    assert parse_out(out) == {"total": 149, "regression": "SAME", "idle": "SAME", "resume": "n/a", "inputs": "unchanged",
                              "unsupported": "n/a"}
    fr = "RESUME STATE SAME\nunsupported classes:        5\nFRESH METRICS SAME\nFRESH LOG SAME\nFRESH STATE SAME\nFRESH STEPS SAME\n"
    assert row("f", "fresh", "c6feb9e", "FC1B", "2026-12-13", fr, "", "")[5:13] == [
        "n/a", "n/a", "n/a", "SAME", "n/a", "SAME", "n/a", "5"]
    assert parse_out(out.replace("STATE SAME\nSTEPS", "STATE DIFF\nSTEPS"))["regression"] == "DIFF STATE"
    cmp = lambda f, a, b: f"/r/{f % a} /r/{f % b} differ: char 9, line 2\n"
    dif = (out.replace("METRICS SAME\nLOG SAME\nSTATE SAME\nSTEPS SAME\n", cmp("audit5_%s.tsv", "x", "c") + "LOG SAME\n" + cmp("state5_%s.tsv", "x", "c") +
                       "first diverging step (baseline): < STEP 9\n", 1).replace("IDLE LOG SAME\n", cmp("audit5i_%s.log", "x", "c")))
    assert (parse_out(dif)["regression"], parse_out(dif)["idle"]) == ("DIFF METRICS,STATE,STEPS", "DIFF LOG"), parse_out(dif)
    frd = fr.replace("FRESH STATE SAME\n", cmp("state5f_%s.tsv", "x", "fc")).replace("RESUME STATE SAME\n", "/r/state5f_x.tsv /r/state5fr_x.tsv differ: char 9, line 2\n")
    assert (parse_out(frd)["regression"], parse_out(frd)["resume"]) == ("DIFF STATE", "DIFF RESUME STATE"), parse_out(frd)
    ct = "100% tests passed out of 147\n\nThe following tests did not run:\n\t 22 - pesemu_relocated (Skipped)\n"
    assert parse_ctest(ct) == (147, 0, 1)
    assert parse_ctest("98% tests passed, 3 tests failed out of 149\n") == (149, 3, 0)
    r = row("s1", "post-merge", "6778b00abc", "C27F", "2026-12-14", out, "", "")
    assert r[5:12] == ["149", "0", "?", "SAME", "SAME", "n/a", "unchanged"], r
    try:
        row("s1", "post-merge", "6778b00", "C27F", "2026-12-14", out, "", "see /Users/x")
        raise AssertionError("path accepted")
    except SystemExit:
        pass
    print("ok")


if __name__ == "__main__":
    if sys.argv[1:] == ["selftest"]:
        selftest()
    else:
        main()
