#!/usr/bin/env python3
"""Build docs/summary.json, the data file of the public dashboard (plus its copy embedded in docs/index.html).

usage: python3 docs/build_data.py            write summary.json (fails on hard errors, prints review flags)
       python3 docs/build_data.py --check    validate only: exit 1 on hard errors, print review flags, write nothing
       python3 docs/build_data.py --selftest synthetic checks of the verification and review-flag rules

Single sources (nothing here is hand-counted):
  docs/public-progress.json   editorial text: subsystems, roadmap, focus, workstreams, remaining work, changelog, recorded checks
                              (plain language, reviewed by hand; each subsystem and roadmap entry carries its review date)
  docs/interface-audit.tsv  offline page counts only (no page names or internal paths are exported)
  docs/verification-log.tsv   one row per regression gate (src/tools/gate_record.py, written in the integration commit)
  db/seeds, CMakeLists.txt, FINDINGS.md   counts of named addresses, ports, fidelity labels, registered tests
  docs/ps4-eboot.json         PS4 reference statistics (src/tools/enrich/dashboard_export.py)
Freshness is reported in three parts: publication (this run), editorial review (registry dates) and verification (the
latest gated commit, compared with the commit being published). Review flags say what a human should look at; they never
change a description automatically.

Privacy rule: summary.json holds counts and the hand-written plain-language text of the registry. Nothing from the game
binary (addresses, names, offsets, formulas, ids, paths) may reach it; self_check() refuses to write a file that looks
like it does.
"""
import csv, json, re, subprocess, sys
from datetime import date, datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "summary.json"
REGISTRY = ROOT / "docs" / "public-progress.json"
VLOG = ROOT / "docs" / "verification-log.tsv"
PS4 = ROOT / "docs" / "ps4-eboot.json"
UI_AUDIT = ROOT / "docs" / "interface-audit.tsv"

AREA_STATUS = {"exact", "mixed", "approximate", "behavioural", "planned"}
ROAD_STATUS = {"complete", "active", "partial", "blocked", "deferred", "pending"}
WORKSTREAM_SCOPES = {"accepted", "branch", "prototype", "study", "planned"}
WORKSTREAM_IDS = {"career", "interface", "match", "graphics", "integration", "audio"}
MILESTONE_STATES = {"accepted", "accepted-open", "branch-built", "in-progress", "required",
                    "planned", "study", "dependent", "prototype", "pending"}
WORKSTREAM_REVIEW_DAYS = 3
UI_CLASSES = {"full", "partly", "missing", "match", "graphics", "excluded"}
VKINDS = {"runtime", "static", "crossplatform", "regression", "integrity", "resume", "longrun", "behavioural", "unsupported"}
GATE_KINDS = {"gate", "post-merge", "clean-rerun", "promotion", "fresh", "integrated"}
MASTER_KINDS = {"post-merge", "clean-rerun"}  # runs on a master commit
# paths whose change after the verified commit means the published commit's behaviour is not covered by that gate
CODE_PATHS = ("src/engine", "src/game", "src/platform", "tests", "CMakeLists.txt", "db/seeds/ports")
VLOG_COLUMNS = ["date", "tag", "kind", "commit", "baseline", "tests_total", "tests_failed", "tests_skipped", "regression",
                "idle", "resume", "inputs", "unsupported_classes", "note"]
# review thresholds (days): older entries are flagged for editorial review, never changed automatically
AREA_REVIEW_DAYS, REGISTRY_REVIEW_DAYS, VERIFY_DAYS, CHANGELOG_LAG_DAYS, PS4_DAYS = 21, 14, 14, 3, 60


class Hard(Exception):
    pass


def rows(path):
    for line in path.read_text(errors="replace").splitlines():
        if line.strip() and not line.startswith("#"):
            yield line.split("\t")


def git(*args):
    try:
        return subprocess.check_output(["git", *args], cwd=ROOT, text=True, stderr=subprocess.DEVNULL).strip()
    except (subprocess.CalledProcessError, FileNotFoundError):
        return None


# ---- counts from the project records ---------------------------------------------------------------------------
def compute():
    seeds = ROOT / "db" / "seeds"
    addrs, names = set(), set()
    for p in seeds.glob("*.tsv"):
        for r in rows(p):
            addrs.add(r[0])
            if len(r) > 1:
                names.add(r[1])
    for p in (seeds / "data").glob("*.tsv"):
        for r in rows(p):
            addrs.add(r[0])
            if len(r) > 2:
                names.add(r[2])
    ports = {"reimplemented": 0, "in host": 0, "verified": 0, "named": 0}
    fid = {"exact": 0, "behavioural": 0}
    for p in (seeds / "ports").glob("*.tsv"):
        for r in rows(p):
            ports[r[1]] = ports.get(r[1], 0) + 1
            fid[r[2]] = fid.get(r[2], 0) + 1
    cm = (ROOT / "CMakeLists.txt").read_text()
    tests = len(re.findall(r"^\s*add_test\(", cm, re.M))
    for m in re.finditer(r"foreach\(t ([^)]*)\)(.*?)endforeach", cm, re.S):
        if "add_test(" in m.group(2):
            tests += len(m.group(1).split()) - 1
    fnd = (ROOT / "FINDINGS.md").read_text()
    entries = len(re.findall(r"^#{2,3} \d{4}-\d{2}-\d{2}", fnd, re.M))
    ps4_rows = {r[0] for r in rows(seeds / "ps4" / "functions.tsv")} if (seeds / "ps4" / "functions.tsv").exists() else set()
    latest_finding = max(re.findall(r"^#{2,3} (\d{4}-\d{2}-\d{2})", fnd, re.M), default=None)
    return names, {"named_addresses": len(addrs), "tests": tests, "port_rows_total": sum(ports.values()),
                   "port_rows_by_status": ports, "port_rows_by_fidelity": fid, "findings_entries": entries,
                   "ps4_named_function_records": len(ps4_rows)}, latest_finding


# Only counts leave the interface audit. The master export reflects the accepted audit,
# not the larger candidate counts still held on development branches.
def interface_coverage(path):
    if not path.exists():
        return None
    counts = {key: 0 for key in UI_CLASSES}
    pages = set()
    with path.open(encoding="utf-8", newline="") as inp:
        reader = csv.DictReader(inp, delimiter="\t")
        if not {"page", "class"} <= set(reader.fieldnames or []):
            raise Hard("interface audit: page and class columns required")
        for row in reader:
            page, kind = row.get("page"), row.get("class")
            if not page or page in pages or kind not in UI_CLASSES:
                raise Hard("interface audit: duplicate, missing, or unclassified page")
            pages.add(page)
            counts[kind] += 1
    return {"total": len(pages) - counts["excluded"], **counts}


def validate_workstreams(items, today):
    if not isinstance(items, list):
        raise Hard("workstreams must be a list")
    keys = {"id", "name", "status", "scope", "stage", "summary", "next", "reviewed_at", "milestones"}
    seen = set()
    for item in items:
        if not isinstance(item, dict) or set(item) != keys:
            raise Hard("invalid workstream fields")
        if not all(isinstance(item[k], str) for k in keys - {"milestones"}):
            raise Hard("invalid workstream text")
        if item["id"] not in WORKSTREAM_IDS or item["id"] in seen:
            raise Hard("unknown or duplicate workstream " + item["id"])
        seen.add(item["id"])
        if item["status"] not in ROAD_STATUS or item["scope"] not in WORKSTREAM_SCOPES:
            raise Hard("invalid workstream status or scope: " + item["id"])
        if not all(item[k].strip() for k in ("name", "summary", "next")):
            raise Hard("workstream needs name, summary and next: " + item["id"])
        if date.fromisoformat(item["reviewed_at"]) > today:
            raise Hard("future workstream review date " + item["reviewed_at"])
        mseen = set()
        milestones = item["milestones"]
        if not isinstance(milestones, list) or not milestones:
            raise Hard("workstream needs milestone list: " + item["id"])
        for m in milestones:
            if not isinstance(m, dict) or set(m) != {"id", "description", "status", "note"} \
                    or not all(isinstance(v, str) for v in m.values()):
                raise Hard("invalid workstream milestone: " + item["id"])
            if not m["id"].strip() or not m["description"].strip() or m["id"] in mseen or m["status"] not in MILESTONE_STATES:
                raise Hard("bad or duplicate milestone: " + item["id"])
            mseen.add(m["id"])
    if seen != WORKSTREAM_IDS:
        raise Hard("workstreams must describe exactly " + ", ".join(sorted(WORKSTREAM_IDS)))
    return items


# ---- registry ---------------------------------------------------------------------------------------------------
def load_registry():
    reg = json.loads(REGISTRY.read_text())
    need = {"schema", "reviewed_at", "focus", "areas", "verification_kinds", "recorded_checks", "historical_metrics", "left",
            "events", "roadmap"}
    if set(reg) not in (need, need | {"workstreams"}) or reg["schema"] != 3:
        raise Hard("public-progress.json: expected schema 3 with fields " + ", ".join(sorted(need)))
    today = datetime.now(timezone.utc).date()
    if "workstreams" in reg:
        validate_workstreams(reg["workstreams"], today)
    for d in [reg["reviewed_at"]] + [a.get("reviewed_at", "") for a in reg["areas"]] + [s.get("reviewed_at", "") for s in reg["roadmap"]]:
        try:
            if date.fromisoformat(d) > today:
                raise Hard("future review date " + d)
        except ValueError:
            raise Hard("invalid review date %r" % d)
    # Schema 3 (session 139, user decision "Session 139 direction"): what is implemented, what reading the executable supports, what a
    # recorded game run confirms and what is still uncertain are separate fields; each must be stated (never left empty).
    akeys = {"name", "status", "text", "why", "implemented", "static", "runtime", "uncertainties", "blocked", "next", "verification",
             "reviewed_at"}
    seen = set()
    for a in reg["areas"]:
        if set(a) != akeys or a["status"] not in AREA_STATUS or not all(isinstance(a[k], str) for k in akeys - {"verification"}):
            raise Hard("invalid subsystem entry: %s" % a.get("name"))
        if not all(a[k].strip() for k in ("why", "implemented", "static", "runtime", "uncertainties", "next")):
            raise Hard("subsystem %s needs why, implemented, static, runtime, uncertainties and next" % a["name"])
        if not set(a["verification"]) <= VKINDS or a["name"] in seen:
            raise Hard("subsystem %s: unknown verification kind or duplicate" % a["name"])
        seen.add(a["name"])
    if {k["kind"] for k in reg["verification_kinds"]} != VKINDS:
        raise Hard("verification_kinds must describe exactly " + ", ".join(sorted(VKINDS)))
    for c in reg["recorded_checks"]:
        if set(c) != {"value", "label", "kind", "as_of"} or c["kind"] not in VKINDS:
            raise Hard("invalid recorded check: %s" % c.get("label"))
    for e in reg["events"]:
        if set(e) != {"date", "title", "text"}:
            raise Hard("invalid changelog event: %s" % e.get("title"))
        date.fromisoformat(e["date"])
    ids = set()
    for s in reg["roadmap"]:
        if set(s) != {"id", "name", "status", "summary", "reviewed_at", "track"} or s["status"] not in ROAD_STATUS \
                or s["track"] not in ("reconstruction", "research") or s["id"] in ids:
            raise Hard("invalid roadmap stage: %s" % s.get("id"))
        ids.add(s["id"])
    for g in reg["left"]:
        if set(g) != {"group", "items"}:
            raise Hard("invalid remaining-work group")
    return reg


# ---- verification log -------------------------------------------------------------------------------------------
def load_vlog():
    if not VLOG.exists():
        return []
    out = []
    for n, r in enumerate(rows(VLOG)):
        if len(r) != len(VLOG_COLUMNS):
            raise Hard("verification-log.tsv row %d: %d columns, expected %d" % (n + 1, len(r), len(VLOG_COLUMNS)))
        d = dict(zip(VLOG_COLUMNS, r))
        date.fromisoformat(d["date"])
        if d["kind"] not in GATE_KINDS or not re.fullmatch(r"[0-9a-f]{7,40}", d["commit"]):
            raise Hard("verification-log.tsv row %d: bad kind or commit" % (n + 1))
        d["order"] = n
        out.append(d)
    return out


def passed(r):
    return r["tests_failed"] in ("0", "n/a") and r["regression"] == "SAME" and r["idle"] in ("SAME", "n/a") \
        and r["resume"] in ("SAME", "n/a")


def verification(vlog, head):
    """Latest verified master commit (never the commit being published unless it was gated), with context."""
    master = [r for r in vlog if r["kind"] in MASTER_KINDS and passed(r)]
    latest = max(master, key=lambda r: (r["date"], r["order"])) if master else None
    res = {"verified_commit": None, "verified_as_of": None, "baseline": None, "tests_total": None, "tests_failed": None,
           "tests_skipped": None, "kind": None, "master_commit": head, "commits_since_verified": None,
           "master_is_verified": False, "code_changed_since_verified": None, "fresh": None, "recent": []}
    if latest:
        same_commit = [r for r in master if r["commit"] == latest["commit"]]
        res.update(verified_commit=latest["commit"], verified_as_of=latest["date"], kind=latest["kind"],
                   baseline=next((r["baseline"] for r in same_commit if not r["baseline"].endswith("OFF")), latest["baseline"]),
                   tests_total=int(latest["tests_total"]), tests_failed=int(latest["tests_failed"]),
                   tests_skipped=max(int(r["tests_skipped"]) if r["tests_skipped"].isdigit() else 0 for r in same_commit),
                   configurations=len(same_commit))
        if head:
            res["master_is_verified"] = head.startswith(latest["commit"]) or latest["commit"].startswith(head)
            n = git("rev-list", "--count", "--first-parent", latest["commit"] + "..HEAD")
            res["commits_since_verified"] = int(n) if n and n.isdigit() else None
            changed = git("diff", "--name-only", latest["commit"], "HEAD", "--", *CODE_PATHS)
            res["code_changed_since_verified"] = None if changed is None else bool(changed)
    fresh = [r for r in vlog if r["kind"] in ("fresh", "integrated")]
    if fresh:
        f = max(fresh, key=lambda r: (r["date"], r["order"]))
        res["fresh"] = {"date": f["date"], "commit": f["commit"], "baseline": f["baseline"], "kind": f["kind"],
                        "comparison": f["regression"], "resume": f["resume"], "unsupported_classes": f["unsupported_classes"]}
    keep = ("date", "kind", "commit", "baseline", "tests_total", "tests_failed", "tests_skipped", "regression", "idle",
            "resume", "inputs", "note")
    res["recent"] = [{k: r[k] for k in keep} for r in sorted(vlog, key=lambda r: (r["date"], r["order"]), reverse=True)[:16]]
    return res


# ---- PS4 reference ----------------------------------------------------------------------------------------------
def ps4_summary():
    if not PS4.exists():
        return None
    d = json.loads(PS4.read_text())
    o = d["overview"]
    src = o["identities"]["sources"]
    return {"snapshot": d.get("reference_snapshot"), "status": d["status"]["state"], "functions": o["functions"],
            "decompiled": o["decompiled_text"], "accepted_pairs": o["accepted_pairs"],
            "reviewed_identities": src["any reviewed"], "automatic_identities": src["only automatic"],
            "project_identities": src["project"], "rtti_mapped": o["rtti_mapped"], "rtti_vtables": o["rtti_vtables"]}


# ---- review flags -----------------------------------------------------------------------------------------------
def flags(reg, ver, counts, ps4, latest_finding, today):
    out = []
    age = lambda d: (today - date.fromisoformat(d)).days
    due = [a["name"] for a in reg["areas"] if age(a["reviewed_at"]) > AREA_REVIEW_DAYS]
    if due:
        out.append({"kind": "subsystem-review", "text": "%d subsystem descriptions were last reviewed more than %d days ago: %s."
                    % (len(due), AREA_REVIEW_DAYS, ", ".join(due))})
    if "workstreams" not in reg:
        out.append({"kind": "workstream-review", "text": "Detailed development workstream records are missing from the public progress registry."})
    stale_streams = [w["name"] for w in reg.get("workstreams", []) if age(w["reviewed_at"]) > WORKSTREAM_REVIEW_DAYS]
    if stale_streams:
        out.append({"kind": "workstream-review", "text": "Development workstreams last reviewed more than %d days ago: %s."
                    % (WORKSTREAM_REVIEW_DAYS, ", ".join(stale_streams))})
    stale_road = [s["id"] for s in reg["roadmap"] if age(s["reviewed_at"]) > AREA_REVIEW_DAYS]
    if stale_road:
        out.append({"kind": "roadmap-review", "text": "Roadmap entries due for review: " + ", ".join(stale_road) + "."})
    if age(reg["reviewed_at"]) > REGISTRY_REVIEW_DAYS:
        out.append({"kind": "registry-review", "text": "The progress registry was last reviewed on %s." % reg["reviewed_at"]})
    last_event = max(e["date"] for e in reg["events"])
    if latest_finding and age(last_event) - age(latest_finding) > CHANGELOG_LAG_DAYS:
        out.append({"kind": "changelog", "text": "Research records continue to %s but the newest changelog entry is from %s; "
                    "significant developments may be missing." % (latest_finding, last_event)})
    if not ver["verified_commit"]:
        out.append({"kind": "verification", "text": "No verified master commit in the verification record."})
    elif age(ver["verified_as_of"]) > VERIFY_DAYS:
        out.append({"kind": "verification", "text": "The latest verified master commit is from %s." % ver["verified_as_of"]})
    handoff = (ROOT / "docs" / "session-handoff.md").read_text() if (ROOT / "docs" / "session-handoff.md").exists() else ""
    m = re.search(r"gates\.sh default,\s*(c\d+[a-z]?)\b", handoff, re.I)
    if m and ver["baseline"] and m.group(1).upper() != ver["baseline"]:
        out.append({"kind": "baseline", "text": "The session handoff names baseline %s but the latest verified gate used %s."
                    % (m.group(1).upper(), ver["baseline"])})
    active = [s["id"] for s in reg["roadmap"] if s["status"] == "active" and s.get("track", "reconstruction") == "reconstruction"]
    if not active:
        out.append({"kind": "roadmap", "text": "No roadmap stage is marked active."})
    if ps4 is None:
        out.append({"kind": "ps4", "text": "The PS4 reference export is missing."})
    else:
        if ps4["snapshot"] and age(ps4["snapshot"][:10]) > PS4_DAYS:
            out.append({"kind": "ps4", "text": "The PS4 reference export is from %s." % ps4["snapshot"][:10]})
        if ps4["project_identities"] != counts["ps4_named_function_records"]:
            out.append({"kind": "ps4", "text": "PS4 project identities differ between the seeds (%d) and the PS4 export (%d): "
                        "regenerate the export." % (counts["ps4_named_function_records"], ps4["project_identities"])})
    return out


def self_check(text, names):
    bad = []
    for pat in (r"0x[0-9A-Fa-f]", r"\.tsv", r"\.cpp", r"\.hpp", r"\.sqlite", r"FINDINGS\.md", r"/Users/"):
        if re.search(pat, text):
            bad.append(pat)
    for n in names:
        if len(n) >= 6 and n in text:
            bad.append("seed name " + n)
    if bad:
        raise Hard("self-check failed, summary.json not written: " + ", ".join(bad[:10]))


def build():
    today = datetime.now(timezone.utc).date()
    names, counts, latest_finding = compute()
    reg = load_registry()
    head = git("rev-parse", "--short", "HEAD")
    ver = verification(load_vlog(), head)
    ps4 = ps4_summary()
    fl = flags(reg, ver, counts, ps4, latest_finding, today)
    road = reg["roadmap"]
    # reconstruction stages only: research workstreams support the reconstruction but are not part of its progress
    stage_counts = {s: sum(1 for x in road if x["status"] == s and x["track"] == "reconstruction") for s in ROAD_STATUS}
    checks = [dict(c) for c in reg["recorded_checks"]]
    if ver["verified_commit"]:
        checks.insert(0, {"value": "%d of %d" % (ver["tests_total"] - ver["tests_failed"] - ver["tests_skipped"], ver["tests_total"]),
                          "label": "tests passed at the latest verified master commit (%s, baseline %s, %s; %d skipped). "
                                   "Equivalence with the approved baseline, not with the original game."
                                   % (ver["verified_commit"], ver["baseline"], ver["verified_as_of"], ver["tests_skipped"]),
                          "kind": "regression", "as_of": ver["verified_as_of"]})
    else:
        checks.insert(0, {"value": "No record", "label": "No verified master commit in the verification record.",
                          "kind": "regression", "as_of": today.isoformat()})
    data = {
        "updated": datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%M UTC"),
        "freshness": {"published": today.isoformat(), "editorial_reviewed_at": reg["reviewed_at"],
                      "oldest_subsystem_review": min(a["reviewed_at"] for a in reg["areas"]),
                      "verification_as_of": ver["verified_as_of"], "ps4_reference_as_of": (ps4 or {}).get("snapshot")},
        "headline": {"stages": stage_counts,
                     "note": "Progress is reported by milestone, not as a percentage: function and test counts do not measure "
                             "how much of the game is complete. Current focus: " + reg["focus"] + "."},
        "focus": reg["focus"], "areas": reg["areas"], "verification_kinds": reg["verification_kinds"],
        "checks": {"intro": "Recorded comparisons with the real game (snapshots and every random roll logged on a virtual "
                            "machine, the same days replayed in the reconstruction), regression results and long runs of the "
                            "model alone. Each item names its kind and date.", "items": checks},
        "historical_metrics": reg["historical_metrics"], "left": reg["left"], "roadmap": road,
        "timeline": sorted(reg["events"], key=lambda e: e["date"]), "counts": counts, "verification": ver, "ps4": ps4,
        "review_flags": fl, "editorial_as_of": reg["reviewed_at"], "source_commit": head}
    if "workstreams" in reg:
        data["workstreams"] = reg["workstreams"]
    coverage = interface_coverage(UI_AUDIT)
    if coverage is not None:
        data["interface_coverage"] = coverage
    return data, names, fl


def selftest():
    """Synthetic records: verification picks the newest passing master run, review flags fire on stale entries."""
    row = lambda d, k, c, b, reg="SAME", f="0", sk="0": dict(zip(VLOG_COLUMNS, [d, "t", k, c, b, "10", f, sk, reg, "SAME", "n/a",
                                                                                 "unchanged", "n/a", ""]), order=0)
    log = [row("2026-12-01", "post-merge", "aaaaaaa", "C1"), row("2026-12-02", "gate", "bbbbbbb", "C1"),
           row("2026-12-03", "post-merge", "ccccccc", "C1", reg="DIFF STATE"), row("2026-12-02", "clean-rerun", "ddddddd", "C1", sk="1")]
    for i, r in enumerate(log):
        r["order"] = i
    v = verification(log, None)
    assert v["verified_commit"] == "ddddddd" and v["tests_skipped"] == 1 and v["baseline"] == "C1", v
    assert verification([], None)["verified_commit"] is None
    area = {"name": "A", "reviewed_at": "2026-11-01"}
    reg = {"areas": [area], "roadmap": [{"id": "S", "status": "pending", "reviewed_at": "2026-12-10"}],
           "reviewed_at": "2026-11-01", "events": [{"date": "2026-11-20"}]}
    ver = {"verified_commit": "ddddddd", "verified_as_of": "2026-11-01", "baseline": "C1"}
    counts = {"ps4_named_function_records": 5}
    fl = {f["kind"] for f in flags(reg, ver, counts, {"snapshot": "2026-12-01", "project_identities": 4}, "2026-12-10",
                                   date(2026, 12, 14))}
    assert {"subsystem-review", "registry-review", "changelog", "verification", "roadmap", "ps4"} <= fl, fl
    # Do not allow a malformed public workstream or unclassified audit page to publish.
    from tempfile import TemporaryDirectory
    w = [{"id": i, "name": i, "status": "active", "scope": "branch", "stage": "",
          "summary": "Development", "next": "Verification", "reviewed_at": "2026-12-10",
          "milestones": [{"id": "A", "description": "Milestone", "status": "in-progress", "note": ""}]}
         for i in sorted(WORKSTREAM_IDS)]
    assert validate_workstreams(w, date(2026, 12, 14)) == w
    w[0]["milestones"][0]["status"] = "finished maybe"
    try:
        validate_workstreams(w, date(2026, 12, 14))
    except Hard:
        pass
    else:
        assert False, "invalid milestone accepted"
    with TemporaryDirectory() as tmp:
        p = Path(tmp) / "audit"
        p.write_text("page\tclass\na\tfull\nb\tpartly\nc\texcluded\nd\tmatch\n")
        c = interface_coverage(p)
        assert c["total"] == 3 and c["full"] == 1 and c["partly"] == 1 and c["excluded"] == 1
        p.write_text("page\tclass\na\tunknown\n")
        try:
            interface_coverage(p)
        except Hard:
            pass
        else:
            assert False, "invalid page classification accepted"
    print("selftest ok")


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    check = "--check" in sys.argv[1:]
    try:
        data, names, fl = build()
        text = json.dumps(data, indent=2, ensure_ascii=False)
        self_check(text, names)
    except (Hard, ValueError, KeyError) as e:
        sys.exit("dashboard data error: %s" % e)
    for f in fl:
        print("review flag [%s]: %s" % (f["kind"], f["text"]))
    if check:
        print("dashboard check ok (%d review flags)" % len(fl))
        return
    OUT.write_text(text + "\n")
    html = ROOT / "docs" / "index.html"
    page = re.sub(r'(<script type="application/json" id="summary-data">).*?(</script>)',
                  lambda m: m.group(1) + text.replace("</", "<\\/") + m.group(2), html.read_text(), flags=re.S)
    html.write_text(page)
    print("wrote", OUT, len(text), "bytes; self-check passed;", data["counts"])


if __name__ == "__main__":
    main()
