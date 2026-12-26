#!/usr/bin/env python3
"""Match-engine catalogue, evidence-seeded (requirement 3 of the fourth message). Reference preparation only.

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/me_catalogue.py <ps4_work.sqlite> <out_dir>

Seed sets (each seed carries its evidence):
  match_flow   functions reading the Match.cpp MatchRetryWork step-name table (indirect strings) or strings naming
               Game\\Match\\ source paths; plus their direct callers
  physics      functions reading gravity (9.8 / 9.80665) as float or double from read-only data
  pitch        functions reading at least two pitch-geometry constants (105, 68, 52.5, 34, 16.5, 9.15, 0.11)
  input        functions calling scePadReadState / scePadGetControllerInformation / scePadSetVibration
  referee      PS4 functions that are accepted twins of callers/callees of the Windows Referee_* functions
               (the referee code itself has no accepted twin yet) and functions whose strings name fouls/offside
  camera, replay  functions whose direct or indirect strings name camera / replay
Expansion (direct calls plus indirect edges: reader of a pointer table -> each function in it): each seed set grows
through callees and callers up to depth 2, skipping hubs (> 60 callers) and
functions whose rank-1 subsystem label is middleware (mw:*) or UI/menu, and stopping at 400 functions per area.
Per area: members, entry points (members called from outside the area), shared state (read-write globals read
by >= 3 members), external dependencies (most-called non-members), SIMD share. Confidence per member: number of
independent evidence kinds (seed evidence, graph distance, subsystem label). Everything is `suggested`; an area
name says which seed evidence led there, not that the code is that system. Writes table me_area(ea, area, depth,
confidence, evidence) and <out_dir>/me_catalogue.md.
"""
import json
import sqlite3
import struct
import sys
import zlib
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import MAIN  # noqa: E402

HUB, CAP = 60, 400


def f32(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def f64(x):
    v = struct.unpack("<Q", struct.pack("<d", x))[0]
    return v - (1 << 64) if v >= 1 << 63 else v


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    ref, out = sys.argv[1], Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    con = sqlite3.connect(ref, timeout=300)
    name = dict(con.execute("select ea, name from func"))
    callers, callees = defaultdict(set), defaultdict(set)
    for s, d in con.execute("select distinct src, dst from call"):
        d &= 0xFFFFFFFFFFFFFFFF
        if d in name and d != s:
            callees[s].add(d)
            callers[d].add(s)
    # indirect callers: a function that reads a pointer table holding T reaches T (vtable / dispatch table)
    for f, t in con.execute("select func, target from iref where kind='func' and depth=1 and reloc=1"):
        t &= 0xFFFFFFFFFFFFFFFF
        if t in name and t != f:
            callers[t].add(f)
            callees[f].add(t)
    label = dict(con.execute("select ea, label from subsys where rank=1"))
    excluded = {e for e, l in label.items() if l.startswith("mw:") or l in ("UI", "MLMenu", "MenuModeStartType")}
    seeds = defaultdict(dict)

    def seed(area, ea, ev):
        if ea in name:
            seeds[area].setdefault(ea, []).append(ev)

    texts = defaultdict(list)
    for f, t in con.execute("select func, text from sref"):
        texts[f].append(("direct", t or ""))
    for f, t in con.execute("select func, text from iref where kind='string' and reloc=1"):
        texts[f].append(("indirect", t or ""))
    for f, ts in texts.items():
        for how, t in ts:
            if "MatchRetryWork" in t or "Game\\Match\\" in t:
                seed("match_flow", f, "%s string %s" % (how, t[-40:]))
            low = t.lower()
            if "camera" in low:
                seed("camera", f, "%s string %s" % (how, t[:40]))
            if "replay" in low or "highlight" in low:
                seed("replay", f, "%s string %s" % (how, t[:40]))
            if "foul" in low or "offside" in low or "referee" in low:
                seed("referee", f, "%s string %s" % (how, t[:40]))
    for f in list(seeds["match_flow"]):
        for c in callers[f]:
            seed("match_flow", c, "calls step-table reader 0x%x" % f)
        for (t,) in con.execute("select distinct target from dref where func=?", (f,)):  # co-readers of its tables
            rd = [g for (g,) in con.execute("select distinct func from dref where target=?", (t,))]
            if len(rd) <= 20:
                for g in rd:
                    if g != f:
                        seed("match_flow", g, "reads the same data 0x%x as 0x%x" % (t & 0xFFFFFFFFFFFFFFFF, f))
    grav = [f32(9.8), f32(9.80665), f64(9.8), f64(9.80665)]
    for (f,) in con.execute("select distinct func from dref where kind='ro' and value in (?,?,?,?)", grav):
        seed("physics", f, "reads gravity constant")
    pitch = {f32(x): x for x in (105.0, 68.0, 52.5, 34.0, 16.5, 9.15, 0.11)}
    hits = defaultdict(set)
    for f, v in con.execute("select func, value from dref where kind='ro' and value in (%s)" % ",".join(map(str, pitch))):
        hits[f].add(pitch[v])
    for f, vs in hits.items():
        if len(vs) >= 2:
            seed("pitch", f, "reads pitch constants %s" % sorted(vs))
    pad = {e for e, n in name.items() if n in ("scePadReadState", "scePadGetControllerInformation", "scePadSetVibration")}
    for p in pad:
        for c in callers[p]:
            seed("input", c, "calls %s" % name[p])
    # referee: accepted twins next to the Windows referee code
    m = sqlite3.connect(f"file:{MAIN}/db/functions.sqlite?mode=ro", uri=True)
    wref = [a for (a,) in m.execute("select pc_addr from functions where subsystem='Referee'")]
    win = sqlite3.connect("file:%s?mode=ro" % str(Path(ref).with_name("win_ref.sqlite")), uri=True)
    wnb = set()
    for a in wref:
        wnb |= {d & 0xFFFFFFFFFFFFFFFF for (d,) in win.execute("select dst from call where src=?", (a,))}
        wnb |= {s for (s,) in win.execute("select src from call where dst=?", (a,))}
    twins = dict(con.execute("select win_ea, ps4_ea from xmatch where status != 'candidate'"))
    for wa in wnb:
        if wa in twins:
            seed("referee", twins[wa], "twin of a neighbour (0x%x) of Windows Referee code" % wa)
    simd = {}
    for ea, blob in con.execute("select ea, code from dec where code is not null"):
        c = zlib.decompress(blob).decode()
        simd[ea] = c.count("_mm") / max(1, c.count("\n"))
    con.execute("drop table if exists me_area")
    con.execute("create table me_area(ea integer, area text, depth integer, confidence integer, evidence text)")
    md = ["# PS4 match-engine catalogue (generated; all areas `suggested`)\n\n",
          "Seeds come from concrete evidence (strings, constants, imports, Windows referee neighbours); areas grow "
          "two call levels without hubs, middleware or UI. Confidence = independent evidence kinds per function.\n"]
    for area in ("match_flow", "physics", "pitch", "input", "referee", "camera", "replay"):
        s = {e: ev for e, ev in seeds.get(area, {}).items() if e not in excluded}
        depth = {e: 0 for e in s}
        frontier = list(s)
        for d in (1, 2):
            nxt = []
            for e in frontier:
                for n in callees[e] | callers[e]:
                    if n in depth or n in excluded or len(callers[n]) > HUB or len(depth) >= CAP:
                        continue
                    depth[n] = d
                    nxt.append(n)
            frontier = nxt
        members = set(depth)
        entry = sorted(e for e in members if callers[e] - members)[:15]
        gl = Counter()
        for (f, t) in con.execute("select func, target from dref where kind='rw' and func in (%s)" %
                                  ",".join(map(str, members))) if members else []:
            if 0 <= t < 0x6000000:  # inside the PS4 image only
                gl[t] += 1
        shared = [(hex(t & 0xFFFFFFFFFFFFFFFF), k) for t, k in gl.most_common(8) if k >= 3]
        ext = Counter(n for e in members for n in callees[e] if n not in members)
        deps = [(name.get(n, hex(n)), k) for n, k in ext.most_common(8)]
        for e in members:
            ev = s.get(e, [])
            conf = (1 if ev else 0) + (1 if depth[e] <= 1 else 0) + (1 if label.get(e) and not label[e].startswith("mw:")
                                                                     else 0)
            con.execute("insert into me_area values(?,?,?,?,?)", (e, area, depth[e], conf, json.dumps(ev[:3])))
        sd = sum(simd.get(e, 0) for e in members) / max(1, len(members))
        md.append("\n## %s: %d seeds, %d members (depth <= 2), SIMD %.3f per line\n" % (area, len(s), len(members), sd))
        md.append("- seeds: %s\n" % ", ".join("%s (%s)" % (hex(e), ev[0][:60]) for e, ev in list(s.items())[:10]))
        md.append("- entry points: %s\n- shared state (rw globals, readers): %s\n- external dependencies: %s\n" %
                  (", ".join(hex(e) for e in entry), shared, deps))
    con.commit()
    (out / "me_catalogue.md").write_text("".join(md))
    print("".join(md)[:3000])


if __name__ == "__main__":
    main()
