#!/usr/bin/env python3
"""Stage G: automated semantic enrichment in bounded cluster batches (proposals stay `suggested`).

usage:
  python3 src/tools/enrich/suggest.py next   <ref> <out_dir> [--batch N] [--bench]   -> writes <out_dir>/batch_<id>.md
  python3 src/tools/enrich/suggest.py import <ref> <batch_id> <proposals.tsv> <source-label>
  python3 src/tools/enrich/suggest.py score  <ref> <batch_id>                       (bench batches only)
  python3 src/tools/enrich/suggest.py status <ref>

Loop (driven by the main session, one Sonnet agent at a time, CLAUDE.md): `next` picks the highest-priority
community (clusters.py) that still has unnamed, unsuggested functions - priority: project identities and
cross-platform anchors inside or next to it, then neighbours that already carry accepted suggestions, then size -
and writes a brief of up to N related functions (pseudocode, callers/callees with their names or suggestions,
strings, area). The agent writes TSV `rva name role subsystem evidence`. `import` validates every row and stores it:
  accepted -> table suggest (class `suggested`), shown to later briefs as "(suggested, unverified)" so knowledge
              propagates through the call graph;
  rejected -> table suggest_rejected with the reason.
Validation: name shape Subsystem_Area_Action; evidence non-empty and grounded (cites at least one string, callee
rva, constant or identifier that occurs in that function's pseudocode, strings or callees); no collision with a
project name of another function; rva belongs to the batch. `unknown` rows are recorded as skipped.
Separation (README section 6): `suggest` is never read by match.py, never written to IDA, func.name or db/seeds.
Project identities (known) and verified cross-platform pairs stay in their own tables with their own classes.
--bench: the batch is drawn from functions with project identities; names are hidden from the brief and
`score` compares the proposals with them (naming-accuracy benchmark).
"""
import json
import re
import sqlite3
import sys
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import MAIN  # noqa: E402

NAME = re.compile(r"^[A-Z][A-Za-z0-9]*(_[A-Za-z0-9]+){1,5}$")
SCHEMA = """
create table if not exists suggest(ea integer, name text, role text, subsystem text, evidence text, source text,
  batch integer, ts text);
create table if not exists suggest_rejected(ea integer, name text, reason text, source text, batch integer, ts text);
create table if not exists suggest_batch(id integer primary key, cid integer, eas text, bench integer, status text,
  ts text);
"""


def conn(ref):
    c = sqlite3.connect(ref, timeout=300)
    c.executescript(SCHEMA)
    return c


def code_of(con, ea):
    d = con.execute("select status, code from dec where ea=?", (ea,)).fetchone()
    return zlib.decompress(d[1]).decode() if d and d[1] else ""


WIN_NAMES = {}


def win_names():
    if not WIN_NAMES:
        m = sqlite3.connect(f"file:{MAIN}/db/functions.sqlite?mode=ro", uri=True)
        WIN_NAMES.update(m.execute("select pc_addr, name || ' [' || confidence || ']' from functions where name is not null"))
        m.close()
    return WIN_NAMES


def prefixes(n=60):
    c = {}
    for v in win_names().values():
        if "_" in v:
            k = v.split("_")[0]
            c[k] = c.get(k, 0) + 1
    return [k for k, _ in sorted(c.items(), key=lambda x: -x[1])[:n]]


def label(con, ea, hidden):
    """hidden: functions whose own identity is withheld (benchmark targets): no project name, no Windows match."""
    r = con.execute("select name from func where ea=?", (ea,)).fetchone()
    out = r[0] if r else "?"
    if ea in hidden:
        return out
    k = con.execute("select name, identity_conf from known where ea=?", (ea,)).fetchone()
    if k:
        out += " (project: %s, %s)" % k
    elif con.execute("select 1 from sqlite_master where name='xmatch'").fetchone():
        for w, st in con.execute("select win_ea, status from xmatch where ps4_ea=? and status != 'candidate'", (ea,)):
            if w in win_names():
                out += " (Windows twin by matcher, %s, unreviewed: %s)" % (st, win_names()[w])
    s = con.execute("select name from suggest where ea=? order by ts desc limit 1", (ea,)).fetchone()
    if s:
        out += " (suggested, unverified: %s)" % s[0]
    return out


def pick(con, n, bench):
    known = {e for (e,) in con.execute("select ea from known")}
    done = {e for (e,) in con.execute("select ea from suggest union select ea from suggest_rejected")}
    used = set()
    for (eas,) in con.execute("select eas from suggest_batch where status != 'void'"):
        used |= set(json.loads(eas))
    if bench:
        pool = [e for e in sorted(known) if e not in used]
        return None, pool[:n]
    anchored = known | {e for (e,) in con.execute("select ps4_ea from xmatch where status != 'candidate'")} if \
        con.execute("select 1 from sqlite_master where name='xmatch'").fetchone() else known
    suggested = {e for (e,) in con.execute("select ea from suggest")}
    # project relevance: PS4 functions with a project identity or matched to a project-named Windows function
    named = set(known)
    if con.execute("select 1 from sqlite_master where name='xmatch'").fetchone():
        named |= {p for w, p in con.execute("select win_ea, ps4_ea from xmatch where status != 'candidate'")
                  if w in win_names()}
    members = {}
    for ea, cid in con.execute("select ea, cid from cluster"):
        members.setdefault(cid, []).append(ea)
    size = dict(con.execute("select ea, size from func"))
    kind = dict(con.execute("select ea, name_kind from func"))
    best = None
    for cid, ms in members.items():
        todo = [e for e in ms if e not in done and e not in used and e not in known and kind.get(e) == "auto"
                and 32 <= size.get(e, 0) <= 12000]
        if not todo:
            continue
        ms_set = set(ms)
        score = (20 * len(ms_set & named) + 3 * len(ms_set & suggested) + 0.2 * len(ms_set & anchored)
                 + min(len(todo), 20) / 20)
        if best is None or score > best[0]:
            best = (score, cid, todo)
    if best is None:
        return None, []
    _, cid, todo = best
    # a call-graph family: root = an open function adjacent to an identified one (named or anchored), then its open
    # callees breadth-first, then its open callers; related functions are named together
    ident = set(members[cid]) & (named | anchored | suggested)
    open_ = set(todo)
    callees = lambda e: [d & 0xFFFFFFFFFFFFFFFF for (d,) in con.execute("select distinct dst from call where src=?", (e,))]  # noqa: E731
    callers = lambda e: [s for (s,) in con.execute("select distinct src from call where dst=?", (e,))]  # noqa: E731
    roots = [e for e in sorted(open_) if any(x in ident for x in callees(e) + callers(e))] or sorted(open_)
    fam, queue = [], [roots[0]]
    while queue and len(fam) < n:
        e = queue.pop(0)
        if e in fam or e not in open_:
            continue
        fam.append(e)
        queue += [x for x in callees(e) if x in open_] + [x for x in callers(e) if x in open_]
    for e in roots:  # top up with other roots of the same community
        if len(fam) >= n:
            break
        if e not in fam:
            fam.append(e)
    return cid, fam[:n]


def brief(con, out, bid, eas, hide, max_lines=160):
    hidden = set(eas) if hide else set()
    hidden_names = [n for e in hidden for (n,) in con.execute(
        "select name from known where ea=? union select win_name from known where ea=? and win_name is not null", (e, e))]
    parts = ["# Naming batch %d (%d functions). PS4 eboot, RVAs at image base 0.\n\n" % (bid, len(eas)),
             "Read every function below in full before answering. For each propose: name (Subsystem_Area_Action, "
             "CamelCase parts), role (one line), subsystem, evidence (cite the callee rvas, neighbour names, constants, "
             "field offsets or strings in that function that support it). Neighbour names are context of different "
             "strength: 'project' = reviewed project identity; 'Windows twin by matcher' = unreviewed automatic match to "
             "a named Windows function; 'suggested, unverified' = an earlier guess. Infer the role from what the code "
             "does with its callees and fields; use `unknown` only when nothing supports a role. Output TSV only:\n"
             "rva<TAB>name<TAB>role<TAB>subsystem<TAB>evidence\n",
             "\nProject subsystem prefixes already in use (reuse one when it fits; Windows names, not answers): %s\n"
             % ", ".join(prefixes())]
    for ea in eas:
        f = con.execute("select size from func where ea=?", (ea,)).fetchone()
        code = code_of(con, ea) or "(no pseudocode)"
        lines = [l for l in code.splitlines()  # drop `type vN; // reg` declarations: they filled truncated excerpts
                 if not re.match(r"^\s+[\w\s\*\[\]:<>,]+\b[va]\d+(\[\d+\])?;\s*//", l)]
        code = "\n".join(lines)
        if len(lines) > max_lines:
            code = "\n".join(lines[:max_lines]) + "\n... (%d more lines)" % (len(lines) - max_lines)
        callers = [label(con, s, hidden) + "@" + hex(s) for (s,) in con.execute(
            "select distinct src from call where dst=? limit 12", (ea,))]
        callees = [label(con, x & 0xFFFFFFFFFFFFFFFF, hidden) + "@" + hex(x & 0xFFFFFFFFFFFFFFFF) for (x,) in con.execute(
            "select distinct dst from call where src=? limit 25", (ea,))]
        own = label(con, ea, hidden)
        if own != (con.execute("select name from func where ea=?", (ea,)).fetchone() or ["?"])[0]:
            callers.insert(0, "THIS FUNCTION: " + own)
        strs = [t for (t,) in con.execute("select text from sref where func=? limit 15", (ea,))]
        if has(con, "iref"):
            strs += ["(via table) " + t for (t,) in con.execute(
                "select text from iref where func=? and kind='string' and reloc=1 limit 10", (ea,))]
        if ea in hidden and has(con, "subsys"):  # benchmark: the target's own seed would leak its subsystem
            nbs = [s for (s,) in con.execute("select distinct src from call where dst=?", (ea,))] + \
                  [d & 0xFFFFFFFFFFFFFFFF for (d,) in con.execute("select distinct dst from call where src=?", (ea,))]
            cnt = {}
            for nb in nbs:
                if nb in hidden:
                    continue
                r1 = con.execute("select label from subsys where ea=? and rank=1", (nb,)).fetchone()
                if r1:
                    cnt[r1[0]] = cnt.get(r1[0], 0) + 1
            subs = ["%s (rank-1 label of %d neighbours)" % kv for kv in sorted(cnt.items(), key=lambda x: -x[1])[:3]]
        else:
            subs = [("%s %s %.2f" % r) for r in con.execute(
                "select label, band, share from subsys where ea=? order by rank", (ea,))] if has(con, "subsys") else []
        notes = []
        for nb in callers + callees:  # what the project already wrote about neighbours' Windows twins
            m_ = re.search(r"(?:project|Windows twin by matcher[^:]*): ([A-Za-z0-9_]+)", nb)
            if m_ and len(notes) < 6:
                snip = findings_line(m_.group(1))
                for hn in hidden_names:  # benchmark: a neighbour's note must not reveal a target's own name
                    snip = snip.replace(hn, "<hidden>") if snip else snip
                if snip:
                    notes.append("%s: %s" % (m_.group(1), snip))
        parts.append("\n## %s (size %d)\nsubsystem candidates (suggested, from anchors and graph): %s\ncallers: %s\n"
                     "callees: %s\nstrings: %s\nproject notes on neighbours (Windows build): %s\n```c\n%s\n```\n" %
                     (hex(ea), f[0] if f else 0, subs or None, callers, callees, json.dumps(strs),
                      json.dumps(notes) if notes else None, code))
    Path(out).write_text("".join(parts))


def has(con, table):
    return con.execute("select 1 from sqlite_master where name=?", (table,)).fetchone() is not None


FINDINGS_CACHE = {}


def findings_line(name):
    """First FINDINGS.md line naming a Windows function (main checkout), shortened: project knowledge for briefs."""
    if not FINDINGS_CACHE:
        FINDINGS_CACHE["text"] = Path(MAIN, "FINDINGS.md").read_text(errors="replace").splitlines()
    for line in FINDINGS_CACHE["text"]:
        if name in line:
            return re.sub(r"\s+", " ", line.strip())[:220]
    return None


def grounded(con, ea, evidence):
    hay = code_of(con, ea) + "\n" + "\n".join(t for (t,) in con.execute("select text from sref where func=?", (ea,)))
    hay += "\n" + " ".join(hex(d & 0xFFFFFFFFFFFFFFFF) for (d,) in con.execute("select dst from call where src=?", (ea,)))
    low = hay.lower()
    cites = re.findall(r"0x[0-9a-fA-F]+", evidence) + re.findall(r"[\"'`]([^\"'`]{3,})[\"'`]", evidence) + \
        re.findall(r"\b(?:sub_|dword_|qword_|unk_|off_)[0-9A-Fa-f]+\b", evidence)
    return any(c.lower() in low for c in cites)


def do_import(con, bid, path, source):
    row = con.execute("select eas, bench from suggest_batch where id=?", (bid,)).fetchone()
    if row is None:
        raise SystemExit("unknown batch %d" % bid)
    eas, bench = set(json.loads(row[0])), row[1]
    known_names = {n: e for e, n in con.execute("select ea, name from known")}
    ts = time.strftime("%Y-%m-%dT%H:%M:%S")
    acc = rej = unk = 0
    for line in open(path):
        c = line.rstrip("\n").split("\t")
        if len(c) < 2 or not c[0].strip().lower().startswith("0x"):
            continue
        ea, name = int(c[0], 16), c[1].strip()
        role, sub, ev = (c[2:5] + ["", "", ""])[:3]
        why = None
        if ea not in eas:
            why = "rva not in batch"
        elif name.lower() == "unknown":
            unk += 1
            con.execute("insert into suggest_rejected values(?,?,?,?,?,?)", (ea, name, "unknown (skipped)", source, bid, ts))
            continue
        elif not NAME.match(name):
            why = "name shape"
        elif not ev.strip():
            why = "no evidence"
        elif not grounded(con, ea, ev):
            why = "evidence cites nothing found in the function"
        elif name in known_names and known_names[name] != ea and not bench:
            why = "collides with project name of 0x%x" % known_names[name]
        if why:
            rej += 1
            con.execute("insert into suggest_rejected values(?,?,?,?,?,?)", (ea, name, why, source, bid, ts))
        else:
            acc += 1
            con.execute("insert into suggest values(?,?,?,?,?,?,?,?)", (ea, name, role, sub, ev, source, bid, ts))
    con.execute("update suggest_batch set status='imported' where id=?", (bid,))
    con.commit()
    print("batch %d: accepted %d, rejected %d, unknown %d" % (bid, acc, rej, unk))


def score(con, bid):
    tk = lambda s: set(t.lower() for t in re.findall(r"[A-Z]?[a-z]+|[A-Z]+(?![a-z])|\d+", s))  # noqa: E731
    rows = con.execute("select s.name, k.name from suggest s join known k using(ea) where s.batch=?", (bid,)).fetchall()
    rej = con.execute("select count(*) from suggest_rejected where batch=?", (bid,)).fetchone()[0]
    n = len(rows)
    sub = sum(a.split("_")[0].lower() == b.split("_")[0].lower() for a, b in rows)
    jac = sum(len(tk(a) & tk(b)) / max(len(tk(a) | tk(b)), 1) for a, b in rows)
    rest = lambda s: s.split("_", 1)[1] if "_" in s else s  # noqa: E731  action part, prefix convention excluded
    act = sum(len(tk(rest(a)) & tk(rest(b))) / max(len(tk(rest(a)) | tk(rest(b))), 1) for a, b in rows)
    hit = sum(bool(tk(rest(a)) & tk(rest(b))) for a, b in rows)
    print("bench batch %d: %d named, %d rejected/unknown; same subsystem prefix %d (%.0f%%); mean token Jaccard %.2f; "
          "action part: mean Jaccard %.2f, shares a word %d/%d" %
          (bid, n, rej, sub, 100 * sub / max(n, 1), jac / max(n, 1), act / max(n, 1), hit, n))
    for a, b in rows:
        print("  proposed %-45s project %s" % (a, b))


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        raise SystemExit(__doc__)
    cmd, ref = a[0], a[1]
    con = conn(ref)
    if cmd == "next":
        n = int(a[a.index("--batch") + 1]) if "--batch" in a else 6  # small: agents skim large briefs (batch 1)
        bench = "--bench" in a
        cid, eas = pick(con, n, bench)
        if not eas:
            print("nothing left")
            return
        cur = con.execute("insert into suggest_batch(cid, eas, bench, status, ts) values(?,?,?,?,?)",
                          (cid, json.dumps(eas), int(bench), "open", time.strftime("%Y-%m-%dT%H:%M:%S")))
        bid = cur.lastrowid
        out = Path(a[2]) / ("batch_%d.md" % bid)
        out.parent.mkdir(parents=True, exist_ok=True)
        brief(con, out, bid, eas, bench)
        con.commit()
        print("batch %d cluster %s: %d functions -> %s" % (bid, cid, len(eas), out))
    elif cmd == "import":
        do_import(con, int(a[2]), a[3], a[4] if len(a) > 4 else "agent")
    elif cmd == "grade-brief":  # semantic accuracy against the project's written description, not name equality
        bid, out = int(a[2]), a[3]
        rows = con.execute("select s.ea, s.name, s.role, s.subsystem, k.name, k.win_name, k.evidence from suggest s "
                           "join known k using(ea) where s.batch=? group by s.ea", (bid,)).fetchall()
        parts = ["# Grade proposed descriptions against the project's description (batch %d)\n\n" % bid,
                 "For each function compare the PROPOSAL with the PROJECT description (from reviewed project research). "
                 "Score each criterion 2 = correct, 1 = partly, 0 = wrong, na = the project text does not say: purpose, "
                 "subsystem, inputs, outputs, state_changes (what it writes or changes), relationships (callers/callees "
                 "named correctly). Ignore naming style and prefix spelling; judge meaning. Output TSV only:\n"
                 "rva<TAB>purpose<TAB>subsystem<TAB>inputs<TAB>outputs<TAB>state_changes<TAB>relationships<TAB>comment\n"]
        for ea, n, r, sub, kn, wn, ev in rows:
            parts.append("\n## %s\nPROPOSAL: %s | %s | subsystem %s\nPROJECT: %s (Windows %s)\n  evidence: %s\n"
                         "  FINDINGS: %s\n" % (hex(ea), n, r, sub, kn, wn, (ev or "")[:900], findings_line(kn) or
                                                findings_line(wn or "~") or "-"))
        Path(out).write_text("".join(parts))
        print("grade brief: %d proposals -> %s" % (len(rows), out))
    elif cmd == "grade-import":
        con.execute("create table if not exists suggest_grade(ea integer, batch integer, purpose text, subsystem text, "
                    "inputs text, outputs text, state_changes text, relationships text, comment text, grader text)")
        n = 0
        for line in open(a[3]):
            c = line.rstrip("\n").split("\t")
            if len(c) >= 7 and c[0].startswith("0x"):
                con.execute("insert into suggest_grade values(?,?,?,?,?,?,?,?,?,?)",
                            (int(c[0], 16), (con.execute("select batch from suggest where ea=? order by ts desc",
                             (int(c[0], 16),)).fetchone() or [int(a[2])])[0], *c[1:7], c[7] if len(c) > 7 else "",
                             a[4] if len(a) > 4 else ""))
                n += 1
        con.commit()
        crit = ("purpose", "subsystem", "inputs", "outputs", "state_changes", "relationships")
        for k in crit:
            v = [r[0] for r in con.execute("select %s from suggest_grade" % k)]  # all graded proposals
            num = [int(x) for x in v if x in ("0", "1", "2")]
            print("  %-14s mean %.2f of 2 over %d graded (%d na)" % (k, sum(num) / max(len(num), 1), len(num),
                                                                    len(v) - len(num)))
        print("imported %d grades" % n)
    elif cmd == "score":
        score(con, int(a[2]))
    elif cmd == "status":
        print(dict(con.execute("select status, count(*) from suggest_batch group by status").fetchall()),
              "suggested", con.execute("select count(*) from suggest").fetchone()[0],
              "rejected", con.execute("select count(*) from suggest_rejected").fetchone()[0])
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
