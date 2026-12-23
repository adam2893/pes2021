#!/usr/bin/env python3
"""VM input replayer, criterion R1 (docs/vm-input-replayer-criteria-2026-12-20.md): the grammar of src/tools/vm/replay_input.ps1.

Runs the tool's own parser (-ParseOnly) through pwsh, so the test and the VM use one grammar implementation. Also runs the run mode on
scripts that send no input (expect timeout, abort_on, until, stop file, max_runtime): the stop logic of R6 without a desktop.
usage: python3 -I tests/tools/replay_input_parse_test.py   (exit 0 ok, 1 fail, 77 no pwsh)
"""
import datetime, json, os, shutil, subprocess, sys, tempfile, threading, time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOOL = os.path.join(REPO, "src/tools/vm/replay_input.ps1")
PWSH = shutil.which("pwsh")
if not PWSH:
    print("replay_input_parse: skipped (pwsh missing)")
    sys.exit(77)

fails = []
TMP = tempfile.mkdtemp(prefix="replay_input_test_")
HEAD = "max_runtime 60\nmax_events 50\n"
fed_at = {}  # tag -> when run()'s feeder began to write its last line


def check(what, cond, detail=""):
    print("%s %s %s" % ("ok  " if cond else "FAIL", what, detail if not cond else ""))
    if not cond:
        fails.append(what)


def write(name, text):
    p = os.path.join(TMP, name)
    with open(p, "w") as f:
        f.write(text)
    return p


def parse(text):
    p = write("s.txt", text)
    r = subprocess.run([PWSH, "-NoProfile", "-File", TOOL, "-ParseOnly", "-Script", p], capture_output=True, text=True, timeout=60)
    return r.returncode, json.loads(r.stdout.strip().splitlines()[-1])


def records(out, tag):
    with open(os.path.join(out, "replay_%s.log" % tag)) as f:
        return [json.loads(l) for l in f if l.strip()]


def run(text, tag, feed=None, watch=True):
    """Run mode. feed: list of (delay_s, line) appended to the watched log while the tool runs."""
    out = os.path.join(TMP, "out_" + tag)
    os.makedirs(out, exist_ok=True)
    log = os.path.join(TMP, "watch_%s.log" % tag)
    open(log, "w").close()
    s = write("s_%s.txt" % tag, text)

    def feeder():
        for d, line in feed or []:
            time.sleep(d)
            fed_at[tag] = time.time()
            with open(log, "a") as f:
                f.write(line + "\r\n")

    th = threading.Thread(target=feeder)
    th.start()
    args = [PWSH, "-NoProfile", "-File", TOOL, "-Script", s, "-OutDir", out, "-Tag", tag] + (["-Watch", log] if watch else [])
    r = subprocess.run(args, capture_output=True, text=True, timeout=120)
    th.join()
    return r.returncode, records(out, tag), out


# ---- parse: valid scripts
code, j = parse("# leg\n" + HEAD + "focus_timeout 5\nwindow notepad\nabort_on ^B139 DIALOG\n\n"
                "0 tap ENTER\n100 tap 0x41 30\n0 key SHIFT 1\n0 key SHIFT 0\n250 wait 1.5\n"
                "expect ^B139 DAY date=1d0807e6 within 60\n"
                "repeat 10 {\n  0 tap ENTER\n  expect ^B139 DAY within 60\n  repeat 2 {\n    0 tap DOWN\n  }\n  until ^B139 DAY date=0909\n}\n")
check("valid script parses", code == 0 and j.get("ok"), j)
if j.get("ok"):
    o, b = j["script"]["options"], j["script"]["body"]
    check("options", o["max_runtime"] == 60 and o["max_events"] == 50 and o["focus_timeout"] == 5 and o["window"] == "notepad"
          and o["abort_on"] == ["^B139 DIALOG"], o)
    check("tap ENTER default hold", b[0] == {"op": "tap", "line": 8, "ms": 0, "vk": 13, "hold": 60}, b[0])
    check("tap 0x41 hold 30", b[1]["vk"] == 0x41 and b[1]["hold"] == 30 and b[1]["ms"] == 100, b[1])
    check("key down / up", b[2]["down"] is True and b[3]["down"] is False and b[2]["vk"] == 0x10, b[2:4])
    check("wait", b[4]["seconds"] == 1.5 and b[4]["ms"] == 250, b[4])
    check("expect regex with spaces", b[5]["regex"] == "^B139 DAY date=1d0807e6" and b[5]["within"] == 60, b[5])
    rp = b[6]
    check("repeat with nested repeat and until", rp["op"] == "repeat" and rp["count"] == 10 and rp["line"] == 14
          and [x["op"] for x in rp["body"]] == ["tap", "expect", "repeat", "until"]
          and rp["body"][2]["count"] == 2 and rp["body"][2]["body"][0]["vk"] == 0x28
          and rp["body"][3]["regex"] == "^B139 DAY date=0909", rp)
code, j = parse(HEAD + "quiet ^B139 DAY 4 within 300\n")
check("quiet", j.get("ok") and j["script"]["body"][0] == {"op": "quiet", "line": 3, "regex": "^B139 DAY", "seconds": 4, "within": 300}, j)
code, j = parse(HEAD + "0 tap A\n0 tap 7\n0 tap 13\n0 tap F12\n")
check("single letter, digit, decimal, F-key", j.get("ok") and [x["vk"] for x in j["script"]["body"]] == [0x41, 0x37, 13, 0x7B], j)

# ---- parse: rejections carry the line number
BAD = [
    ("negative delay", HEAD + "0 tap A\n-5 tap A\n", "line 4:"),
    ("unknown statement", HEAD + "0 tap A\nclick 3 4\n", "line 4:"),
    ("unknown key", HEAD + "0 tap ENTRE\n", "line 3:"),
    ("key without state", HEAD + "0 key A\n", "line 3:"),
    ("key state 2", HEAD + "0 key A 2\n", "line 3:"),
    ("expect without within", HEAD + "expect ^X\n", "line 3:"),
    ("negative within", HEAD + "expect ^X within -1\n", "line 3:"),
    ("invalid regex", HEAD + "expect ^(X within 5\n", "line 3:"),
    ("until outside repeat", HEAD + "until ^X\n", "line 3:"),
    ("unclosed repeat", HEAD + "0 tap A\nrepeat 3 {\n0 tap A\n", "line 4:"),
    ("stray brace", HEAD + "0 tap A\n}\n", "line 4:"),
    ("empty repeat", HEAD + "repeat 2 {\n}\n", "line 4:"),
    ("zero repeat", HEAD + "repeat 0 {\n0 tap A\n}\n", "line 3:"),
    ("header after statement", HEAD + "0 tap A\nabort_on ^X\n", "line 4:"),
    ("missing max_runtime", "max_events 5\n0 tap A\n", "max_runtime"),
    ("missing max_events", "max_runtime 5\n0 tap A\n", "max_events"),
    ("negative wait", HEAD + "0 wait -2\n", "line 3:"),
    ("upper-case keyword", HEAD + "0 TAP A\n", "line 3:"),
    ("no statements", HEAD, "no statements"),
    ("quiet without within", HEAD + "quiet ^X 4\n", "line 3:"),
    ("quiet within below its time", HEAD + "quiet ^X 4 within 2\n", "line 3:"),
]
for what, text, needle in BAD:
    code, j = parse(text)
    check("rejects " + what, code == 1 and not j.get("ok") and needle in j.get("error", ""), j)

# ---- run mode without input (R6 logic; R2-R5 need the VM desktop)
code, recs, _ = run(HEAD + "expect ^NEVER within 1.5\n0 tap A\n", "timeout", feed=[(0.2, "B139 DAY date=1")])
last = recs[-1]
check("expect timeout stops with a structured record", code == 2 and last["ev"] == "stop" and last["reason"] == "expect_timeout"
      and last["step"] == 3 and "NEVER" in last["expected"] and "B139 DAY" in last["observed"], last)
check("no input after the timeout stop", not any(r["ev"] == "send" for r in recs) and last["events"] == 0, recs)

code, recs, _ = run(HEAD + "abort_on ^B139 DIALOG\nexpect ^GO within 30\n0 tap A\n", "abort",
                    feed=[(0.3, "noise"), (0.3, "B139 DIALOG poster=7")])
last = recs[-1]
check("abort_on stops at once", code == 2 and last["reason"] == "abort_on" and last["observed"] == "B139 DIALOG poster=7"
      and last["ms"] < 5000, last)
check("abort_on match logged, no input", any(r["ev"] == "match" and r["kind"] == "abort_on" for r in recs)
      and not any(r["ev"] == "send" for r in recs), recs)

code, recs, _ = run(HEAD + "repeat 5 {\n  expect ^DAY within 5\n  until date=3$\n}\n", "until",
                    feed=[(0.3, "DAY date=1"), (0.3, "DAY date=2"), (0.3, "DAY date=3"), (0.3, "DAY date=4")])
ends = [r for r in recs if r["ev"] == "repeat_end"]
check("until leaves the repeat on the third iteration", code == 0 and ends == [dict(ends[0], iteration=3, by="until")]
      and recs[-1]["reason"] == "completed", recs)
check("expect matches logged in order", [r["line"] for r in recs if r.get("kind") == "expect"] == ["DAY date=1", "DAY date=2", "DAY date=3"],
      recs)

code, recs, _ = run(HEAD + "repeat 2 {\n  expect ^DAY within 5\n  until date=9\n}\n", "count", feed=[(0.3, "DAY date=1"), (0.3, "DAY date=2")])
check("repeat ends by count when until never matches", code == 0 and [r["by"] for r in recs if r["ev"] == "repeat_end"] == ["count"], recs)

code, recs, _ = run(HEAD + "quiet ^DAY 1.5 within 20\n", "quiet",
                    feed=[(0.2, "DAY date=1"), (0.4, "DAY date=2"), (0.4, "other"), (0.4, "DAY date=3")])
q = [r for r in recs if r["ev"] == "quiet"]
# Measured from the last line, not from the tool's start: the feeder starts before PowerShell does, so "ms" depends on its start-up time.
after = [datetime.datetime.strptime(r["t"] + "+0000", "%Y-%m-%dT%H:%M:%S.%fZ%z").timestamp() - fed_at["quiet"] for r in q]
check("quiet waits until the marker stops", code == 0 and len(q) == 1 and q[0]["lines"] == 3 and after[0] >= 1.499, (after, recs))
code, recs, _ = run(HEAD + "quiet ^DAY 1 within 2\n", "quietto", feed=[(0.3 * (i > 0) + 0.3, "DAY date=%d" % i) for i in range(10)])
check("quiet timeout stops with a structured record", code == 2 and recs[-1]["reason"] == "quiet_timeout" and recs[-1]["events"] == 0, recs[-1])

out = os.path.join(TMP, "out_stop")
os.makedirs(out, exist_ok=True)
open(os.path.join(out, "replay.stop"), "w").close()
code, recs, _ = run(HEAD + "0 tap A\n", "stop")
check("existing stop file refuses before any input", code == 2 and recs[-1]["reason"] == "stop_file" and recs[-1]["events"] == 0, recs)

code, recs, _ = run("max_runtime 1\nmax_events 5\n0 wait 10\n", "runtime", watch=False)
check("max_runtime stops a wait", code == 2 and recs[-1]["reason"] == "max_runtime" and recs[-1]["ms"] < 4000, recs[-1])

code, recs, _ = run(HEAD + "expect ^X within 1\n", "nowatch", watch=False)
check("expect without -Watch refused", code == 1 and recs[-1]["reason"] == "usage_error", recs[-1])

code, recs, _ = run("max_runtime 5\nmax_events 1\n0 tap A\n", "maxev", watch=False)
check("max_events refuses a tap that needs 2 events, before focus or input", code == 2 and recs[-1]["reason"] == "max_events"
      and recs[-1]["events"] == 0, recs[-1])

shutil.rmtree(TMP, ignore_errors=True)
print("replay_input_parse: %s (%d failed)" % ("FAIL" if fails else "ok", len(fails)))
sys.exit(1 if fails else 0)
