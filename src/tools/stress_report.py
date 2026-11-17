#!/usr/bin/env python3
"""Report on long ml_audit_test runs (stress20_<name>.tsv, `key<TAB>value`, keys S<year>.<stage>.<what>).

usage: python3 -I stress_report.py [--summary] RUN.tsv [RUN.tsv ...]

Seasons are counted by elapsed season (1 = the season that ends at the first 1 July of the run), so runs from different start dumps line up; the
calendar year of the season start is shown next to it. Per metric and elapsed season it prints min..max across the runs. Then per run it flags
  drift   a monotone trend over the last 10 seasons (Spearman |rho| >= 0.8 and the mean moved by more than 5 percent of the level), and
  band    a value in the last 10 seasons outside the range of seasons 1-5 widened by 10 percent of the level.
Findings are classed a = hard failure (invariant counter, family, entrant list, abort, record capacity), b = systematic drift (same direction in
every run), c = statistical difference (drift or band exit in some runs only, or runs that differ without a trend). --summary prints only the
classification and a per-metric range table (overall min/max, plus the mean of seasons 1-5 and of the last 10).
"""
import re
import sys

# stages named S<y>.<stage> that belong to the summer after season y - 1 (the keys of the switch, the 1 July population, the year-on-year cohorts)
SUMMER = ("oct", "switch", "build", "dec", "jul1", "sw", "regen_year_later", "regen_year_post", "curve")

# (label, stage-and-key after S<year>.) ; "end" = 1 July before the switch, "oct" = 1 October, "feb" = 5 February
METRICS = [
    ("squad median (1 Jul)", "end.squad_med"), ("squad min (1 Jul)", "end.squad_min"), ("squad max (1 Jul)", "end.squad_max"),
    ("clubs under 18 (1 Jul)", "end.squads_under_18"), ("clubs under 11 (1 Jul)", "end.squads_under_11"),
    ("clubs under 18 (1 Oct)", "oct.squads_under_18"), ("clubs under 11 (1 Oct)", "oct.squads_under_11"),
    ("squad median (1 Oct)", "oct.squad_med"),
    ("free pool 1 Oct total", "oct.tp.free_pool"), ("free pool 1 Oct age <21", "oct.tp.free_pool.age_u21"),
    ("free pool 1 Oct 21-24", "oct.tp.free_pool.age_21_24"), ("free pool 1 Oct 25-29", "oct.tp.free_pool.age_25_29"),
    ("free pool 1 Oct 30+", "oct.tp.free_pool.age_30p"), ("free pool 1 Oct rating p50", "oct.tp.free_pool.rating_p50"),
    ("free pool (not youth) 1 Jul", "end.free_pool"),
    ("player records in use 1 Jul", "end.records_in_use"), ("player records in use 1 Oct", "oct.records_in_use"),
    ("rostered 1 Oct", "oct.rostered"),
    ("capacity: record slots", "end.cap.slots"), ("capacity: free slots 1 Jul", "end.cap.free_slots"),
    ("capacity: min free slots in season", "end.cap.min_free_slots"),
    ("summer retirements", "switch.retired"), ("summer regens placed", "switch.regens_placed"), ("summer left as free", "switch.left_as_free"),
    ("summer loans returned (switch)", "switch.loans_returned"), ("summer renewed", "switch.renewed"),
    ("summer resets 1 Jul-1 Oct", "oct.tm.reset"), ("winter resets 20 Dec-5 Feb", "feb.tm.reset"),
    ("summer perm moves", "oct.tm.perm"), ("summer new loans", "oct.tm.new_loan"), ("summer loan returns", "oct.tm.loan_return"),
    ("summer free signings", "oct.tm.free_signing"), ("summer releases", "oct.tm.release"),
    ("winter perm moves", "feb.tm.perm"), ("winter new loans", "feb.tm.new_loan"), ("winter loan returns", "feb.tm.loan_return"),
    ("winter free signings", "feb.tm.free_signing"), ("winter releases", "feb.tm.release"),
    ("clubs with <3 keepers (1 Oct)", "oct.tp.clubs_gk_lt3"), ("clubs with 6+ keepers (1 Oct)", "oct.tp.clubs_gk_ge6"),
    ("clubs with 0 keepers (1 Oct)", "oct.tp.clubs_gk0"),
    ("clubs with <3 keepers (5 Feb)", "feb.tp.clubs_gk_lt3"), ("clubs with 6+ keepers (5 Feb)", "feb.tp.clubs_gk_ge6"),
    ("club player age mean (1 Jul)", "end.age_mean"), ("club player age mean (1 Oct)", "oct.age_mean"),
    ("club player rating mean (1 Jul)", "end.rating_mean"), ("club player rating mean (1 Oct)", "oct.rating_mean"),
    ("team rating mean (1 Jul)", "end.team_rating_mean"),
    ("club players on month-1 contract (1 Oct)", "oct.tp.club_players_month1"), ("club players on month-1 contract (5 Feb)", "feb.tp.club_players_month1"),
    ("loans overdue (1 Oct)", "oct.tp.loan_overdue"), ("wage mean (1 Jul)", "end.wage_mean"),
    ("national roster total (1 Oct)", "oct.tp.national_roster_total"),
    # rating drift (rating_metrics.h): population, bands, starters, the switch's retirees and regens, the development curve
    ("starters rating mean (1 Jul)", "end.rt.xi.rating_mean"), ("starters rating mean (1 Oct)", "oct.rt.xi.rating_mean"),
    ("age 22-28 count (1 Jul)", "end.rt.age22_28.n"), ("age 22-28 rating mean (1 Jul)", "end.rt.age22_28.rating_mean"),
    ("age 22-28 rating mean (1 Oct)", "oct.rt.age22_28.rating_mean"),
    ("rating 16-18 (1 Jul)", "end.rt.band.16_18.rating_mean"), ("rating 19-21 (1 Jul)", "end.rt.band.19_21.rating_mean"),
    ("rating 22-24 (1 Jul)", "end.rt.band.22_24.rating_mean"), ("rating 25-28 (1 Jul)", "end.rt.band.25_28.rating_mean"),
    ("rating 29-31 (1 Jul)", "end.rt.band.29_31.rating_mean"), ("rating 32+ (1 Jul)", "end.rt.band.32p.rating_mean"),
    ("count 16-18 (1 Jul)", "end.rt.band.16_18.n"), ("count 19-21 (1 Jul)", "end.rt.band.19_21.n"), ("count 22-24 (1 Jul)", "end.rt.band.22_24.n"),
    ("count 25-28 (1 Jul)", "end.rt.band.25_28.n"), ("count 29-31 (1 Jul)", "end.rt.band.29_31.n"), ("count 32+ (1 Jul)", "end.rt.band.32p.n"),
    ("switch retirees count", "sw.retire.n"), ("switch retirees rating mean", "sw.retire.rating_mean"), ("switch retirees age mean", "sw.retire.age_mean"),
    ("switch regens rating mean", "sw.regen.rating_mean"), ("switch regens rating p50", "sw.regen.rating_p50"),
    ("regens one year later: rating change (to 30 Jun)", "regen_year_later.delta_mean"), ("regens one year later: rating change (to 1 Jul)", "regen_year_post.delta_mean"),
    ("switch development mean change (all)", "sw.dev.all.mean_delta"), ("switch development age 20", "sw.dev.a20.mean_delta"),
    ("switch development age 25", "sw.dev.a25.mean_delta"), ("switch development age 30", "sw.dev.a30.mean_delta"),
    ("year curve mean change (club players)", "curve.delta_mean"), ("year curve age 19", "curve.a19.mean_delta"),
    ("year curve age 24", "curve.a24.mean_delta"), ("year curve age 30", "curve.a30.mean_delta"),
]
# entrant lists and window results that must stay at their game values (list sizes) or at 0
LISTS = ["2", "3", "5", "8", "9", "15"]
ZERO_SUFFIX = ("window.unplayed", "window.unfilled", "window.stale_unplayed", "window.regs_incomplete", "window.undated", "tp.loan_overdue",
               "tp.clubs_gk0", "fam.failures", "slots_empty_t2", "slots_empty_t3", "slots_empty_t5")
OK_STATUS = ("ok", "n/a")


def load(path):
    d = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            if "\t" in line:
                k, v = line.rstrip("\n").split("\t", 1)
                d[k] = v
    return d


def fnum(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return None


class Run:
    def __init__(self, path):
        self.path = path
        self.name = re.sub(r"^stress20_|\.tsv$", "", path.replace("\\", "/").rsplit("/", 1)[-1])
        self.d = load(path)
        self.years = sorted({int(m.group(1)) for k in self.d if (m := re.match(r"S(\d+)\.end\.", k))})
        self.y0 = self.years[0] if self.years else 0

    def year_of(self, n, stage):  # oct / switch / build / dec of S<y> are the summer after season y-1, so they follow season n = y - y0
        return self.y0 + n if stage in SUMMER else self.y0 + n - 1

    def get(self, n, suffix):  # n = elapsed season (1-based)
        return fnum(self.d.get(f"S{self.year_of(n, suffix.split('.')[0])}.{suffix}"))

    def series(self, suffix):
        return [self.get(n, suffix) for n in range(1, len(self.years) + 1)]


def spearman(v):
    n = len(v)
    if n < 4:
        return 0.0
    def rank(x):
        o = sorted(range(len(x)), key=lambda i: x[i])
        r = [0.0] * len(x)
        i = 0
        while i < len(o):
            j = i
            while j + 1 < len(o) and x[o[j + 1]] == x[o[i]]:
                j += 1
            for t in range(i, j + 1):
                r[o[t]] = (i + j) / 2
            i = j + 1
        return r
    a, b = rank(v), list(range(n))
    ma, mb = sum(a) / n, sum(b) / n
    sa = sum((x - ma) ** 2 for x in a)
    sb = sum((y - mb) ** 2 for y in b)
    if sa == 0:
        return 0.0
    return sum((x - ma) * (y - mb) for x, y in zip(a, b)) / (sa * sb) ** 0.5


def mean(v):
    return sum(v) / len(v) if v else 0.0


def flags(vals):
    """vals: list of numbers (None dropped) per elapsed season. Returns (drift_sign, band_exit)."""
    v = [x for x in vals if x is not None]
    if len(v) < 14:
        return 0, False
    last, head = v[-10:], v[:5]
    level = max(abs(mean(v)), 1e-9)
    rho = spearman(last)
    sign = 0
    if abs(rho) >= 0.8 and abs(mean(last[-3:]) - mean(last[:3])) > 0.05 * level:
        sign = 1 if rho > 0 else -1
    pad = 0.10 * level
    band = any(x < min(head) - pad or x > max(head) + pad for x in last)
    return sign, band


def fmt(x):
    if x is None:
        return "-"
    return str(int(x)) if x == int(x) else f"{x:.2f}"


def main(argv):
    summary = "--summary" in argv
    runs = [Run(p) for p in argv if not p.startswith("--")]
    if not runs:
        print(__doc__)
        return 1
    n_max = max(len(r.years) for r in runs)
    print("runs: " + "; ".join(f"{r.name} (seasons {len(r.years)}, first season year {r.y0}, policy {r.d.get('run.policy', '?')}, "
                               f"start {r.d.get('run.start_dump', '?')}, aborted {r.d.get('run.aborted', '?')}, "
                               f"end {r.d.get('run.end_date', '?')}, steps {r.d.get('run.day_steps', '?')})" for r in runs))

    # ---- (a) hard failures --------------------------------------------------------------------------------
    print("\n== a: hard failures (should be 0) ==")
    nfail = 0
    for r in runs:
        for key in ("run.aborted", "run.family_failures", "run.entrant_list_failures"):
            if fnum(r.d.get(key)) not in (0.0, None):
                print(f"  {r.name}: {key} = {r.d[key]}"); nfail += 1
        if r.d.get("run.abort_reason", "-") != "-":
            print(f"  {r.name}: abort reason {r.d['run.abort_reason']}"); nfail += 1
        if len(r.years) < int(fnum(r.d.get("run.switches")) or 0):
            print(f"  {r.name}: only {len(r.years)} season ends for {r.d.get('run.switches')} switches"); nfail += 1
        zero = {}
        inv = {}  # counter -> {elapsed: value}
        for k, v in r.d.items():
            m = re.match(r"S(\d+)\.(\w+)\.(?:\w+\.)?inv\.(\w+)$", k)
            if m:
                inv.setdefault(m.group(3), {})[(int(m.group(1)) - r.y0 + (0 if m.group(2) in SUMMER else 1), m.group(2))] = fnum(v)
            elif any(k.endswith("." + z) for z in ZERO_SUFFIX) and fnum(v):
                m = re.match(r"S(\d+)\.(\w+)\.(.*)$", k)
                zero.setdefault(m.group(3) if m else k, []).append((int(m.group(1)) - r.y0 + (0 if m.group(2) in SUMMER else 1) if m else 0, fnum(v)))
        for name, lst_ in sorted(zero.items()):
            print(f"  {r.name}: {name} nonzero in {len(lst_)} seasons, first season {min(lst_)[0]}, max {fmt(max(v for _, v in lst_))}"); nfail += 1
        start = {k[len('start.inv.'):]: fnum(v) for k, v in r.d.items() if k.startswith("start.inv.")}
        for name, vals in sorted(inv.items()):
            nz = {k: v for k, v in vals.items() if v}
            if name == "owner_field_not_current_club":
                continue  # reported below: the start dump already carries thousands (the game's own owner field semantics)
            if nz:
                first = min(nz)
                print(f"  {r.name}: inv.{name} nonzero in {len(nz)} of {len(vals)} snapshots, first season {first[0]} ({first[1]}), max {fmt(max(nz.values()))}, start {fmt(start.get(name, 0))}"); nfail += 1
        for key in r.d:
            m = re.match(r"S(\d+)\.end\.fam\.(\w+)\.status$|C(\d+)\.fam\.(\w+)\.status$", key)
            if m and r.d[key] not in OK_STATUS:
                print(f"  {r.name}: {key} = {r.d[key]}"); nfail += 1
        for lst, want in (("2", 16), ("3", 24), ("5", 40)):  # the build-time CL / EL entrant lists (the game's sizes)
            bad = [n for n in range(1, len(r.years) + 1) if r.get(n, f"build.list{lst}_size") not in (None, want)]
            if bad:
                print(f"  {r.name}: build.list{lst}_size is not {want} in seasons {bad}"); nfail += 1
        if any((r.get(n, "end.cap.min_free_slots") or 0) < 0 for n in range(1, len(r.years) + 1)):
            print(f"  {r.name}: record capacity negative"); nfail += 1
        if any(r.get(n, "oct.new_records") or r.get(n, "oct.tm.new_records") for n in range(1, len(r.years) + 1)):
            print(f"  {r.name}: new player records created (capacity use)"); nfail += 1
    if not nfail:
        print("  none")

    # owner_field_not_current_club: baseline carried by the start dump
    print("\nowner_field_not_current_club (start / season 1 / season 10 / last, 1 Oct):")
    for r in runs:
        print(f"  {r.name}: " + " / ".join(fmt(fnum(r.d.get("start.inv.owner_field_not_current_club"))) if t == "s" else fmt(r.get(t, "oct.inv.owner_field_not_current_club"))
                                          for t in ("s", 1, min(10, len(r.years)), len(r.years))))

    # ---- families and lists ------------------------------------------------------------------------------
    print("\n== competition families and entrant lists ==")
    fams = sorted({m.group(1) for r in runs for k in r.d if (m := re.match(r"S\d+\.end\.fam\.(\w+)\.status$", k))})
    for f in fams:
        cnt = {}
        for r in runs:
            for k, v in r.d.items():
                if re.match(rf"S\d+\.end\.fam\.{f}\.status$", k):
                    cnt.setdefault(r.name, {}).setdefault(v, 0)
                    cnt[r.name][v] += 1
        print(f"  fam {f}: " + "; ".join(f"{n} {dict(c)}" for n, c in cnt.items()))
    cfams = sorted({m.group(1) for r in runs for k in r.d if (m := re.match(r"C\d+\.fam\.(\w+)\.status$", k))})
    for f in cfams:
        cnt = {}
        for r in runs:
            for k, v in r.d.items():
                if re.match(rf"C\d+\.fam\.{f}\.status$", k):
                    cnt.setdefault(r.name, {}).setdefault(v, 0)
                    cnt[r.name][v] += 1
        print(f"  calendar fam {f}: " + "; ".join(f"{n} {dict(c)}" for n, c in cnt.items()))
    for lst in LISTS:
        vals = [x for r in runs for x in r.series(f"end.list{lst}.size") if x is not None]
        if vals:
            print(f"  entrant list {lst} size at season end: min {fmt(min(vals))} max {fmt(max(vals))}")
    for fam in fams:
        e = [x for r in runs for x in r.series(f"end.fam.{fam}.expected") if x is not None]
        if e and min(e) != max(e):
            print(f"  fam {fam}: expected count varies {fmt(min(e))}..{fmt(max(e))}")

    # ---- metrics ---------------------------------------------------------------------------------------------
    cls = {"b": [], "c": []}
    rows = []
    for label, suf in METRICS:
        data = {r.name: r.series(suf) for r in runs}
        if all(all(x is None for x in v) for v in data.values()):
            continue
        fl = {r.name: flags(data[r.name]) for r in runs}
        drift = {n: f[0] for n, f in fl.items() if f[0]}
        band = [n for n, f in fl.items() if f[1]]
        def dirn(v):
            v = [x for x in v if x is not None]
            return (mean(v[-10:]) > mean(v[:5])) - (mean(v[-10:]) < mean(v[:5])) if len(v) >= 14 else 0
        dirs = {n: dirn(data[n]) for n in data}
        flagged = {n for n in data if fl[n][0] or fl[n][1]}
        if len(flagged) == len(runs) and len(set(dirs.values())) == 1 and 0 not in dirs.values():
            how = ", ".join(f"{n}: " + "+".join(x for x, f in (("trend", fl[n][0]), ("band exit", fl[n][1])) if f) for n in data)
            cls["b"].append((label, suf, ("up" if next(iter(dirs.values())) > 0 else "down") + " in all runs (" + how + ")"))
        elif flagged:
            detail = [f"{n} {'up' if dirs[n] > 0 else 'down'} (" + "+".join(x for x, f in (("trend", fl[n][0]), ("band exit", fl[n][1])) if f) + ")" for n in data if n in flagged]
            cls["c"].append((label, suf, "; ".join(detail) + "; not flagged: " + ",".join(n for n in data if n not in flagged)))
        allv = [x for v in data.values() for x in v if x is not None]
        head = [x for v in data.values() for x in v[:5] if x is not None]
        tail = [x for v in data.values() for x in v[-10:] if x is not None]
        rows.append((label, min(allv), max(allv), mean(head), mean(tail)))
        if not summary:
            print(f"\n-- {label}  [{suf}]")
            for n in range(1, n_max + 1):
                vals = [(r.name, r.get(n, suf)) for r in runs if n <= len(r.years)]
                vv = [x for _, x in vals if x is not None]
                if not vv:
                    continue
                yrs = sorted({r.y0 + n - 1 for r in runs if n <= len(r.years)})
                print(f"  season {n:2d} ({'/'.join(map(str, yrs))}): {fmt(min(vv))}..{fmt(max(vv))}   " + "  ".join(f"{nm}={fmt(x)}" for nm, x in vals))

    print("\n== b: systematic drift (same direction in every run, last 10 seasons) ==")
    for label, suf, d in cls["b"] or [("none", "", "")]:
        print(f"  {label} [{suf}]: {d}")
    print("\n== c: differences between runs without a common trend (drift or band exit in some runs only) ==")
    for label, suf, d in cls["c"] or [("none", "", "")]:
        print(f"  {label} [{suf}]: {d}")
    print("\n== ranges across all runs and seasons (min, max, mean seasons 1-5, mean last 10 seasons) ==")
    for label, lo, hi, h, t in rows:
        print(f"  {label}: {fmt(lo)} .. {fmt(hi)}   first5 {fmt(h)}   last10 {fmt(t)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
