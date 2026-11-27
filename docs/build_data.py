#!/usr/bin/env python3
"""Build docs/summary.json, the ONLY data file the public dashboard reads.

Run from anywhere: python3 docs/build_data.py

Privacy rule: summary.json holds counts computed from the private sources plus
the hand-written plain-language text below. Nothing from the game binary
(addresses, names, offsets, formulas, ids, paths) may reach it. A self-check at
the end refuses to write a file that looks like it does. data.json is no longer
produced and must not be published.
"""
import json, re, sys
from datetime import date, datetime, timezone
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "summary.json"

# ---- hand-written content (plain language, no game internals) -------------
HEADLINE = {
    "sim_percent": [70, 75],
    "mode_percent": 30,
    "note": "Both figures are our own estimates, not measurements. The simulation is the rules engine "
            "behind Master League (matches, condition, money, calendar, contracts, transfers). It now runs "
            "20 seasons on its own; what keeps it below 100 is the computer clubs' real transfer search, "
            "scouting, the user's transfer rules, a few international tournaments and some approximate "
            "parts. The whole mode also needs menus, transfer negotiation, news and saving, which are not started.",
}

AREAS = [
    {"name": "Match results for computer teams", "status": "exact",
     "text": "Computer-versus-computer matches reproduce the real game's results and dice rolls, including cup extra time and penalties."},
    {"name": "Daily player condition", "status": "exact",
     "text": "Stamina, form, injury countdowns and the daily chance of a tiring injury follow the real game day by day. Morale after matches is mostly right but not fully."},
    {"name": "Competition calendar", "status": "exact",
     "text": "Leagues, domestic cups, promotion playoffs (including Chile's), Champions League, Europa League, Libertadores, AFC Champions League, Club World Cup, the World Cup and its qualifiers are built and scheduled as the game does. Draws for the next season's continental lists are exact. The game's calendar has no 29 February, and neither does the model."},
    {"name": "Finances", "status": "exact",
     "text": "Monthly income, prize money, match bonuses, gate receipts, the owner's reward and the fan count are modelled. Several of these match the game to the cent on the checked months."},
    {"name": "Player events", "status": "exact",
     "text": "The daily roll that decides which players get a special event is exact, provided the model is told the state the game tracks. Rebuilding that state from scratch is still being checked."},
    {"name": "Contracts, development and the season switch", "status": "mixed",
     "text": "Loan returns, contract renewals, youth intake, the season-switch development and the replacement of retired players by new young players follow the game. Players also develop a second time on 1 January; the model matches the game's observed results there. Which players choose to retire is our own approximation."},
    {"name": "Computer-club transfers", "status": "approximate",
     "text": "A behaviour model reproduces what computer clubs do in the summer and January windows: the numbers of transfers, loans and free signings and the squad shapes match the game's first two seasons. A moved player's new wage follows the game's rule. It is not the game's own search. The game's computer clubs pay no transfer fees and have no budgets, so by default the model has none either."},
]

CHECKS_INTRO = ("We saved snapshots of the real game on a Windows virtual machine, logged every random dice roll "
                "it made between them, and replayed the same days in our own engine. A result only counts "
                "when the model lands on the same numbers.")
CHECKS = [
    {"value": "661 of 662", "label": "computer-team match results reproduced roll for roll across the logged match days"},
    {"value": "20,329 of 20,329", "label": "player condition levels correct across the off-season days checked"},
    {"value": "240 of 240", "label": "Champions League and Europa League group fixtures built correctly"},
    {"value": "1,187 of 1,187", "label": "player-event dice rolls matched, given the tracked state"},
    {"value": "8,022", "label": "matches played by the model in one simulated second season (a run of the model alone, not a comparison)"},
    {"value": "775 of 775", "label": "players retiring at the season switch identified correctly"},
    {"value": "296 of 296", "label": "World Cup qualifier matches built as the game builds them"},
    {"value": "16,646 of 16,668", "label": "players whose abilities after the 1 January development fit the game's rule"},
    {"value": "473 of 487", "label": "permanent transfers in the July 2021 window given the game's new wage"},
    {"value": "4 x 20", "label": "seasons simulated in four long runs without a crash (a run of the model alone, not a comparison)"},
]

MATCH_METRICS = {
    "unique_signatures": {
        "matched": 115, "total": 115,
        "label": "Unique function signatures found once in the pinned executable image",
        "scope": "Signature location check only; this is not a count of reconstructed functions proven equivalent.",
        "as_of": "2026-11-03",
    },
    "function_start_overlap": {
        "matched": 98, "total": 140,
        "label": "Cross-version function-start address overlap",
        "scope": "Address overlap only; 42 compared addresses are documented interior sites. Not function-body or AOT equivalence.",
        "as_of": "2026-11-02",
    },
    "version_comparator_bytes": {
        "matched": 42, "total": 42,
        "label": "Reference-version comparator bytes matched",
        "scope": "A narrow version check, not total byte coverage or AOT output equivalence.",
        "as_of": "2026-11-02",
    },
}

LEFT = [
    {"group": "Needs the Windows VM", "items": [
        "Verifying the Champions League and Europa League group-draw values.",
        "What the game does when the user never renews a contract.",
        "A long run of the real game, to compare the ages of players many seasons ahead.",
        "Scouting and the computer clubs' real transfer search."]},
    {"group": "Offline work that remains", "items": [
        "Keeping each club's starting line-up in step with squad changes.",
        "Filling every continental competition place the way the game does.",
        "The European Championship and the other international tournaments.",
        "The game's own rule for which players retire, and morale."]},
    {"group": "Not started", "items": [
        "Menus and screens for Master League.",
        "The transfer negotiation flow for the user.",
        "News and messages.",
        "Saving and loading a career.",
        "A real search for CPU transfers (replacing the rough model)."]},
]

TIMELINE = [
    ("2026-11-02", "Project set up", "Tools, notes and a first naming database exist; the host program starts on a Mac."),
    ("2026-11-03", "Game data readers and first competition rules", "Archive and texture readers match reference tools; the first league and cup rules are read from the game."),
    ("2026-11-04", "League schedules and cups replay", "Fixture lists and every knockout cup built at career start match the game."),
    ("2026-11-05", "Season set-up draws", "The shuffles and draws used when a career season is built replay exactly."),
    ("2026-11-06", "Computer match simulation", "The engine plays computer matches the way the game does, roll for roll, and updates daily condition."),
    ("2026-11-07", "A whole day, and the first season switch", "Day-by-day driver, injuries, stamina and the first look at transfers and the season rollover."),
    ("2026-11-08", "Calendar, finances and contracts", "Continental competitions, playoffs, a full free-running season, the first finance layers and contract expiry."),
    ("2026-11-09", "Player events and consistency", "The daily player-event roll, Italy's playoff and the year-turn behaviour are added; replays are re-checked end to end."),
    ("2026-11-12", "World Cup draw and pending events", "The World Cup draw is exact on two captures, and the list of pending player events is kept by the model."),
    ("2026-11-13", "Season-switch money, renewals and youth", "Finances at the season switch, computer contract renewals and the youth intake follow the game."),
    ("2026-11-15", "Player-event tracking", "The state behind the player-event roll is read from the game."),
    ("2026-11-16", "Accuracy plan and first audit", "Exact where the rules are read, faithful behaviour elsewhere, approximations labelled. A first audit of five free-running seasons lists what is missing."),
    ("2026-11-17", "Computer transfers and long runs", "Computer clubs now transfer, loan and sign free agents through both windows. Four 20-season runs found a leap-year bug, now fixed, and the World Cup qualifiers were added."),
    ("2026-11-18", "Player ratings and money", "The second yearly development step stops ratings drifting down. Computer clubs turn out to have no money in the game, so the model's fees are switched off by default."),
]

# ---- counts computed from the private sources -----------------------------
def rows(path):
    for line in path.read_text(errors="replace").splitlines():
        if line.strip() and not line.startswith("#"):
            yield line.split("\t")

def compute():
    seeds = ROOT / "db" / "seeds"
    addrs, names = set(), set()
    for p in seeds.glob("*.tsv"):
        for r in rows(p):
            addrs.add(r[0]);
            if len(r) > 1: names.add(r[1])
    for p in (seeds / "data").glob("*.tsv"):
        for r in rows(p):
            addrs.add(r[0])
            if len(r) > 2: names.add(r[2])
    ports = {"reimplemented": 0, "in host": 0, "verified": 0, "named": 0}
    fid = {"exact": 0, "behavioural": 0}
    for p in (seeds / "ports").glob("*.tsv"):
        for r in rows(p):
            ports[r[1]] = ports.get(r[1], 0) + 1
            fid[r[2]] = fid.get(r[2], 0) + 1
    cm = (ROOT / "CMakeLists.txt").read_text()
    tests = len(re.findall(r"^\s*add_test\(", cm, re.M))
    for m in re.finditer(r"foreach\(t ([^)]*)\)(.*?)endforeach", cm, re.S):
        if "add_test(" in m.group(2): tests += len(m.group(1).split()) - 1
    fnd = (ROOT / "FINDINGS.md").read_text()
    entries = len(re.findall(r"^#{2,3} \d{4}-\d{2}-\d{2}:", fnd, re.M))
    return names, {"named_addresses": len(addrs), "tests": tests,
                   "port_rows_total": sum(ports.values()), "port_rows_by_status": ports,
                   "port_rows_by_fidelity": fid, "findings_entries": entries}

def self_check(text, names):
    bad = []
    for pat in (r"0x[0-9A-Fa-f]", r"\.tsv", r"\.cpp", r"\.hpp", r"\.sqlite", r"FINDINGS\.md", r"/Users/"):
        if re.search(pat, text): bad.append(pat)
    for n in names:
        if len(n) >= 6 and n in text: bad.append("seed name " + n)
    if bad:
        sys.exit("SELF-CHECK FAILED, summary.json not written: " + ", ".join(bad[:10]))

def current_progress():
    # Publish only allowlisted descriptions, never raw private notes or commit subjects.
    plan = (ROOT / "docs" / "ml-constructor-plan-2026-11-20.md").read_text()
    standard = bool(re.search(r"^## 33\. S1a closed: the standard constructor", plan, re.M))
    original = bool(re.search(r"^## 34\. K9: Master League Original Lineup", plan, re.M)
                    and "**Delivered:**" in plan.split("## 34. K9:")[-1])
    milestones = [
        {"name": "Standard career creation", "status": "exact" if standard else "mixed",
         "text": "Constructed from original files without captured-state dependencies; verification is scoped to tested careers." if standard else "Constructor verification in progress."},
        {"name": "Original Lineup career creation", "status": "mixed",
         "text": "Implemented and matched on the first reference career; independent regional verification remains." if original else "Implementation and verification pending."},
    ]
    history = list(TIMELINE)
    if standard:
        history.append(("2026-11-27", "Standard constructor completed", "Career creation no longer depends on captured state."))
    if original:
        history.append(("2026-11-28", "Original Lineup implemented", "Shared constructor matches the first reference career; independent verification remains."))
    return milestones, history

def main():
    names, counts = compute()
    milestones, history = current_progress()
    headline = dict(HEADLINE)
    headline["note"] = "Historical estimates, not automatically measured completion. Current constructor milestones and research counts are shown below."
    data = {"updated": datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%M UTC"), "headline": headline, "areas": milestones + AREAS,
            "checks": {"intro": CHECKS_INTRO, "items": CHECKS}, "left": LEFT,
            "timeline": [{"date": d, "title": t, "text": x} for d, t, x in history],
            "counts": counts, "match_metrics": MATCH_METRICS}
    data["source_commit"] = subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT, text=True).strip()
    text = json.dumps(data, indent=2, ensure_ascii=False)
    self_check(text, names)
    OUT.write_text(text + "\n")
    # Embed the same JSON in index.html so the page also works from file:// (fetch is blocked there).
    html = ROOT / "docs" / "index.html"
    page = re.sub(r'(<script type="application/json" id="summary-data">).*?(</script>)',
                  lambda m: m.group(1) + text.replace("</", "<\\/") + m.group(2), html.read_text(), flags=re.S)
    html.write_text(page)
    print("wrote", OUT, len(text), "bytes; self-check passed;", counts)

if __name__ == "__main__":
    main()
