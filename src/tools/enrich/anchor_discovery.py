#!/usr/bin/env python3
"""Active anchor discovery for under-covered Windows subsystems (requirement 2 of the fourth message).

usage:
  python3 src/tools/enrich/anchor_discovery.py select <ps4_ref> <win_ref> <out_dir> [--subsystems A,B,..] [--n 30]
  python3 src/tools/enrich/anchor_discovery.py accept <ps4_ref> <review_dir> <label>

select  For named Windows functions (db/functions.sqlite) in the target subsystems that have no accepted twin, take
        the matcher's top PS4 candidate (xcand) and keep it only when it is distinctive: score >= 1.5 x the
        runner-up (or no runner-up) AND it shares at least one rare token (df <= 3 on each side) of family
        table, string, rodata value or immediate. Ranked by rare-token weight; at most --n, spread over
        subsystems. Writes <out_dir>/sample.txt (win ps4 class signals) for ida_query + review.py brief, and
        candidates.tsv with the evidence.
accept  Reads <review_dir>/verdicts.tsv + key.tsv (review.py format) and stores pairs judged `same` in table
        anchor_reviewed(win_ea, ps4_ea, subsystem, evidence, reviewer, ts). match.py seeds from it as class
        `reviewed-anchor` (independently corroborated, still not a project identity). `unsure`/`different` are
        stored with that verdict and never seed.
"""
import json
import math
import sqlite3
import sys
import time
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import MAIN  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parent))
from match import Side  # noqa: E402  same token extraction as the matcher

MAIN_DB = f"{MAIN}/db/functions.sqlite"
TARGETS = "Competition,OwnerObjective,PlayerSearch,Team,Lineup,MatchSim,Referee"


def select(ps4, win, out, subs, n):
    p, w = Side(ps4, "ps4"), Side(win, "win")
    df_w, df_p = defaultdict(int), defaultdict(int)
    for ts in w.tok.values():
        for t in ts:
            df_w[t] += 1
    for ts in p.tok.values():
        for t in ts:
            df_p[t] += 1
    m = sqlite3.connect("file:%s?mode=ro" % MAIN_DB, uri=True)
    named = {a: (nm, s) for a, nm, s in m.execute("select pc_addr, name, subsystem from functions where name is not null")
             if s in subs}
    con = sqlite3.connect("file:%s?mode=ro" % ps4, uri=True)
    have = {wa for (wa,) in con.execute("select win_ea from xmatch where status != 'candidate'")}
    # a pair already reviewed (same, different or unsure) is not proposed again
    reviewed = set(con.execute("select win_ea, ps4_ea from anchor_reviewed")) if con.execute(
        "select 1 from sqlite_master where name='anchor_reviewed'").fetchone() else set()
    cand = defaultdict(list)
    for wa, rank, pa, sc in con.execute("select win_ea, rank, ps4_ea, score from xcand order by win_ea, rank"):
        cand[wa].append((pa, sc))
    rows = []
    for wa, (nm, sub) in named.items():
        if wa in have or not cand.get(wa):
            continue
        (pa, s1), s2 = cand[wa][0], (cand[wa][1][1] if len(cand[wa]) > 1 else 0)
        if (s2 and s1 < 1.5 * s2) or (wa, pa) in reviewed:
            continue
        rare = [t for t in w.tok.get(wa, set()) & p.tok.get(pa, set()) if df_w[t] <= 3 and df_p[t] <= 3 and t[0] in "tsrij"]
        if not rare:
            continue
        weight = sum(math.log((len(w.size) + len(p.size)) / (df_w[t] + df_p[t])) for t in rare)
        fams = sorted({{"t": "table", "s": "string", "r": "rodata", "i": "imm", "j": "istring"}[t[0]] for t in rare})
        rows.append((weight, sub, wa, pa, nm, fams, rare[:6], s1, s2))
    rows.sort(reverse=True)
    per, picked = defaultdict(int), []
    cap = n if "--no-cap" in sys.argv else max(3, n // max(1, len(subs)) + 2)
    for r in rows:
        if per[r[1]] < cap and len(picked) < n:
            per[r[1]] += 1
            picked.append(r)
    Path(out).mkdir(parents=True, exist_ok=True)
    with open(Path(out) / "sample.txt", "w") as fh:
        for r in picked:
            fh.write("0x%x 0x%x discovery %s\n" % (r[2], r[3], "+".join(r[5])))
    with open(Path(out) / "candidates.tsv", "w") as fh:
        fh.write("subsystem\twin\twin_name\tps4\tfamilies\trare_tokens\tscore\trunner_up\tweight\n")
        for wt, sub, wa, pa, nm, fams, rare, s1, s2 in picked:
            fh.write("%s\t0x%x\t%s\t0x%x\t%s\t%s\t%.2f\t%.2f\t%.1f\n" % (sub, wa, nm, pa, "+".join(fams),
                                                                       json.dumps(rare)[:200], s1, s2, wt))
    print("eligible %d (no accepted twin, distinctive top candidate with rare shared tokens); picked %d: %s" %
          (len(rows), len(picked), dict(per)))


def accept(ps4, d, label):
    key = {l.split("\t")[0]: l.rstrip("\n").split("\t") for l in open(Path(d) / "key.tsv")}
    m = sqlite3.connect("file:%s?mode=ro" % MAIN_DB, uri=True)
    sub = dict(m.execute("select pc_addr, subsystem from functions"))
    con = sqlite3.connect(ps4, timeout=300)
    con.execute("create table if not exists anchor_reviewed(win_ea integer, ps4_ea integer, subsystem text, "
                "verdict text, evidence text, reviewer text, ts text)")
    counts = {}
    for line in open(Path(d) / "verdicts.tsv"):
        c = line.rstrip("\n").split("\t")
        if len(c) < 3 or c[0] not in key:
            continue
        _, w, p, _cls, _sig = key[c[0]]
        con.execute("insert into anchor_reviewed values(?,?,?,?,?,?,?)", (int(w, 16), int(p, 16), sub.get(int(w, 16)),
                    c[1], c[2], label, time.strftime("%Y-%m-%dT%H:%M:%S")))
        counts[c[1]] = counts.get(c[1], 0) + 1
    con.commit()
    print("anchor_reviewed: %s" % counts)


if __name__ == "__main__":
    a = sys.argv[1:]
    if len(a) < 3:
        raise SystemExit(__doc__)
    if a[0] == "select":
        subs = (a[a.index("--subsystems") + 1] if "--subsystems" in a else TARGETS).split(",")
        select(a[1], a[2], a[3], set(subs), int(a[a.index("--n") + 1]) if "--n" in a else 30)
    elif a[0] == "accept":
        accept(a[1], a[2], a[3] if len(a) > 3 else "review")
