#!/usr/bin/env python3
"""Multi-signal subsystem classification of PS4 functions (requirement 5); every label is `suggested`.

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/subsystems.py <ps4_ref.sqlite> [<out_dir>]

Seeds (label sources, weight):
  project      known (db/seeds/ps4) -> Windows counterpart's subsystem in db/functions.sqlite (1.0)
  pair         xmatch project-pair / string-anchor / auto-strong whose Windows function has a subsystem
               (1.0 / 0.8 / 0.7; +0.2 when an independent review said `same`)
  middleware   direct or indirect (reloc-backed) strings naming third-party code: OpenSSL, Enlighten, Lua, CRI,
               Fox engine core, Havok, zlib (0.7)
Edges (propagation, weight): calls without hubs (> 60 distinct callers) 1.0; shared read-write globals read by
<= 20 functions 0.5; co-membership in a function-pointer table (all slots functions, <= 64) 0.7.
Scores spread three rounds with decay 0.5 from the seeds only (suggested names are never a source). Per function
the top 3 labels are kept with their share of the function's total score, the number of distinct seeds behind
them and the edge kinds that carried them. Band: `anchored` (the function is itself a seed), `strong` (share >= 0.7,
>= 3 seeds and score >= 0.15; rows under 0.02 are dropped), `weak` otherwise. Keyword hits in strings and SIMD density are stored as hints only: they never
assign a label (floating point or SIMD alone does not make code match-engine code).
Writes tables subsys(ea, rank, label, score, share, seeds, via, band) and subsys_hint(ea, hint, value), and
<out_dir>/subsystems.tsv with per-label counts by band.
"""
import json
import re
import sqlite3
import sys
import zlib
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import MAIN  # noqa: E402

MAIN_DB = f"{MAIN}/db/functions.sqlite"
HUB = 60
MIDDLEWARE = {
    "mw:OpenSSL": re.compile(r"openssl|\bSSL_|\bX509|\bASN1|crypto[\\/]", re.I),
    "mw:Enlighten": re.compile(r"enlighten", re.I),
    "mw:Lua": re.compile(r"\blua_|\bluaL_|'string\.gfind'|\bLUA_|attempt to (index|call) a"),
    "mw:CRI": re.compile(r"\bcri[A-Z_]|\bCRI |\bCriMv|\bADX2?\b|\.acb\b|\.awb\b|\.usm\b"),
    "mw:FoxCore": re.compile(r"\bFoxCore\b|\bfox::"),
    "mw:Havok": re.compile(r"\bhk[A-Z]\w+|havok", re.I),
    "mw:zlib": re.compile(r"incorrect header check|invalid distance too far back|deflate \d|inflate \d"),
}
HINTS = {
    "kw:ball": re.compile(r"\bball\b", re.I), "kw:referee": re.compile(r"referee|offside|\bfoul\b", re.I),
    "kw:keeper": re.compile(r"goal ?keeper|\bGK\b"), "kw:camera": re.compile(r"camera", re.I),
    "kw:anim": re.compile(r"\banim|motion", re.I), "kw:replay": re.compile(r"replay|highlight", re.I),
    "kw:match": re.compile(r"Game\\Match\\|MatchRetryWork|kick ?off|half ?time", re.I),
}


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    ref = sys.argv[1]
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(ref).parent / "subsystems"
    out.mkdir(parents=True, exist_ok=True)
    con = sqlite3.connect(ref, timeout=300)
    funcs = {e for (e,) in con.execute("select ea from func")}
    m = sqlite3.connect("file:%s?mode=ro" % MAIN_DB, uri=True)
    wsub = {}
    for a, n, s in m.execute("select pc_addr, name, subsystem from functions where name is not null"):
        wsub[a] = s or (n.split("_")[0] if "_" in n else None)
    m.close()
    seeds = defaultdict(dict)  # ea -> label -> (weight, source)

    def seed(ea, label, w, src):
        if label and ea in funcs and w > seeds[ea].get(label, (0, ""))[0]:
            seeds[ea][label] = (w, src)

    for ea, win in con.execute("select ea, win_ea from known where win_ea is not null"):
        seed(ea, wsub.get(win), 1.0, "project")
    reviewed = {(w, p) for w, p in con.execute("select win_ea, ps4_ea from xreview where verdict='same'")} if \
        con.execute("select 1 from sqlite_master where name='xreview'").fetchone() else set()
    for w, p, st in con.execute("select win_ea, ps4_ea, status from xmatch where status != 'candidate'"):
        base = {"project-pair": 1.0, "string-anchor": 0.8, "auto-strong": 0.7}.get(st, 0)
        seed(p, wsub.get(w), min(1.0, base + (0.2 if (w, p) in reviewed else 0)), "pair:" + st)
    texts = defaultdict(list)
    for f, t in con.execute("select func, text from sref"):
        texts[f].append(t)
    if con.execute("select 1 from sqlite_master where name='iref'").fetchone():
        for f, t in con.execute("select func, text from iref where kind='string' and reloc=1"):
            texts[f].append(t)
    hints = []
    for f, ts in texts.items():
        joined = "\n".join(t for t in ts if t)
        for lab, rx in MIDDLEWARE.items():
            if rx.search(joined):
                seed(f, lab, 0.7, "middleware-string")
        for h, rx in HINTS.items():
            k = len(rx.findall(joined))
            if k:
                hints.append((f, h, k))
    for ea, blob in con.execute("select ea, code from dec where code is not null"):
        c = zlib.decompress(blob).decode()
        n = c.count("_mm")
        if n >= 8:
            hints.append((ea, "simd_intrinsics", n))
    # edges
    callers = Counter()
    calls = set()
    for s, d in con.execute("select distinct src, dst from call"):
        d &= 0xFFFFFFFFFFFFFFFF
        if d in funcs and s != d:
            calls.add((s, d))
            callers[d] += 1
    adj = defaultdict(list)
    for s, d in calls:
        if callers[d] <= HUB:
            adj[s].append((d, 1.0, "call"))
            adj[d].append((s, 1.0, "call"))
    readers = defaultdict(set)
    for f, t in con.execute("select func, target from dref where kind='rw'"):
        readers[t].add(f)
    for t, fs in readers.items():
        if 2 <= len(fs) <= 20:
            fl = sorted(fs)
            for i, a in enumerate(fl):
                for b in fl[i + 1:]:
                    adj[a].append((b, 0.5, "global"))
                    adj[b].append((a, 0.5, "global"))
    if con.execute("select 1 from sqlite_master where name='iref'").fetchone():
        tabs = defaultdict(set)
        for ch, t in con.execute("select chain, target from iref where kind='func' and depth=1 and reloc=1"):
            tabs[json.loads(ch)[1].split("+")[0]].add(t & 0xFFFFFFFFFFFFFFFF)
        for fs in tabs.values():
            if 2 <= len(fs) <= 64:
                fl = sorted(f for f in fs if f in funcs)
                for i, a in enumerate(fl):
                    for b in fl[i + 1:]:
                        adj[a].append((b, 0.7, "vtable"))
                        adj[b].append((a, 0.7, "vtable"))
    # propagation from seeds only
    score = defaultdict(lambda: defaultdict(float))
    srcs = defaultdict(lambda: defaultdict(set))
    via = defaultdict(lambda: defaultdict(set))
    frontier = {}
    for ea, labs in seeds.items():
        for lab, (w, _src) in labs.items():
            score[ea][lab] += w
            srcs[ea][lab].add(ea)
            frontier[(ea, lab)] = w
    for _ in range(3):
        nxt = defaultdict(float)
        for (ea, lab), w in frontier.items():
            nb = adj.get(ea, ())
            if not nb:
                continue
            share = 0.5 * w / max(1.0, len(nb) ** 0.5)
            for b, ew, kind in nb:
                v = share * ew
                if v < 1e-3:
                    continue
                nxt[(b, lab)] += v
                srcs[b][lab] |= srcs[ea][lab] if len(srcs[ea][lab]) < 50 else set(list(srcs[ea][lab])[:50])
                via[b][lab].add(kind)
        for (b, lab), v in nxt.items():
            score[b][lab] += v
        frontier = nxt
    con.executescript("drop table if exists subsys; drop table if exists subsys_hint;"
                      "create table subsys(ea integer, rank integer, label text, score real, share real, seeds integer,"
                      " via text, band text); create table subsys_hint(ea integer, hint text, value integer);")
    rows = []
    for ea, labs in score.items():
        tot = sum(labs.values())
        for r, (lab, sc) in enumerate(sorted(labs.items(), key=lambda x: -x[1])[:3], 1):
            share = sc / tot
            nseed = len(srcs[ea][lab])
            if lab not in seeds.get(ea, {}) and sc < 0.02:
                continue  # too little propagated evidence: leave unlabelled
            band = "anchored" if lab in seeds.get(ea, {}) else (
                "strong" if share >= 0.7 and nseed >= 3 and sc >= 0.15 else "weak")
            rows.append((ea, r, lab, round(sc, 4), round(share, 3), nseed, ",".join(sorted(via[ea][lab])), band))
    con.executemany("insert into subsys values(?,?,?,?,?,?,?,?)", rows)
    con.executemany("insert into subsys_hint values(?,?,?)", hints)
    con.executescript("create index subsys_e on subsys(ea); create index subsys_l on subsys(label);"
                      "create index subsys_h on subsys_hint(hint)")
    con.commit()
    top = Counter((r[2], r[7]) for r in rows if r[1] == 1)
    labels = sorted({k[0] for k in top}, key=lambda l: -sum(v for k, v in top.items() if k[0] == l))
    with open(out / "subsystems.tsv", "w") as fh:
        fh.write("label\tanchored\tstrong\tweak\n")
        for l in labels:
            fh.write("%s\t%d\t%d\t%d\n" % (l, top[(l, "anchored")], top[(l, "strong")], top[(l, "weak")]))
    print("seeded %d functions, labelled %d (rank 1: anchored %d, strong %d, weak %d), labels %d" % (
        len(seeds), len({r[0] for r in rows}), sum(v for k, v in top.items() if k[1] == "anchored"),
        sum(v for k, v in top.items() if k[1] == "strong"), sum(v for k, v in top.items() if k[1] == "weak"),
        len(labels)))


if __name__ == "__main__":
    main()
