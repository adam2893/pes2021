#!/usr/bin/env python3
"""Subsystem clusters and the match-engine catalogue (Stage F graph families, section 17 preparation).

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/clusters.py <ps4_ref.sqlite> <out_dir>

1. Call graph without hubs (functions with > HUB distinct callers: allocators, asserts, string helpers) and
   without library/import thunks; Louvain communities (networkx, fixed seed) = candidate function families.
2. Each community is labelled from evidence inside it: referenced strings matched against AREA keywords, source
   paths, project identities (`known`), SIMD intrinsic density from the pseudocode. Labels are `suggested`.
3. Writes tables cluster(ea, cid) and cluster_info(cid, size, area, score, top_strings, known, simd) into the
   reference and the catalogue me_catalogue.md / clusters.tsv into <out_dir> (derived material: private-reference).
Keywords are deliberately literal; a community labelled "ball" means its strings mention ball terms, nothing more.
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

import networkx as nx

HUB = 60
AREAS = {
    "player_ai": r"\b(ai|think|brain|decision|tactic|strategy|mark(ing)?|press(ing)?|support|position(ing)?|formation)\b",
    "ball_physics": r"\b(ball|spin|bounce|trajectory|curve|dribble)\b",
    "collision": r"\b(collision|collide|hit|contact|capsule|sphere|ray)\b",
    "animation": r"\b(anim\w*|motion\w*|blend\w*|pose|bone\w*|skeleton)\b",
    "movement": r"\b(sprint\w*|walk\w*|dash|accel\w*|velocity)\b",
    "passing": r"\b(pass|passes|passing|through ?pass|lob ?pass|cross(es|ing)?)\b",
    "shooting": r"\b(shoot\w*|shot|shots|volley\w*)\b",
    "goalkeeping": r"\b(gk|keeper|goalkeeper|save|dive|catch|punch)\w*",
    "referee_rules": r"\b(referee|foul|offside|card|yellow|red|penalty|free ?kick|throw|corner|advantage|var)\b",
    "input": r"\b(gamepad|controller|button\w*|analog ?stick|vibration)\b",
    "camera": r"\b(camera\w*|zoom\w*|fov)\b",
    "match_state": r"\b(kick ?off|half ?time|extra ?time|full ?time|whistle|matchretrywork)\b",
    "replay": r"\b(replay|highlight|playback|record)\w*",
    "network": r"\b(ssl|tls|http|socket|session|lobby|online|nat|rsa|x509|asn1)\w*",
    "render_ui": r"\b(texture|shader|render|draw|font|layout|widget|menu|ui)\w*",
    "audio": r"\b(sound|audio|voice|bgm|se_|cri|adx|acb)\w*",
    "data_files": r"\b(\.bin|\.dat|\.cpk|\.fpk|\.lua|file|load|save)\w*",
}
AREA_RE = {k: re.compile(v, re.I) for k, v in AREAS.items()}


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    ref, out = sys.argv[1], Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    con = sqlite3.connect(ref)
    kind = dict(con.execute("select ea, name_kind from func"))
    size = dict(con.execute("select ea, size from func"))
    callers = Counter()
    edges = set()
    for s, d in con.execute("select distinct src, dst from call"):
        d &= 0xFFFFFFFFFFFFFFFF
        if d in kind and d != s:
            edges.add((s, d))
            callers[d] += 1
    hubs = {f for f, c in callers.items() if c > HUB} | {f for f, k in kind.items() if k == "lib"}
    g = nx.Graph()
    g.add_nodes_from(f for f in kind if f not in hubs)
    g.add_edges_from((a, b) for a, b in edges if a not in hubs and b not in hubs)
    comms = nx.community.louvain_communities(g, seed=2021, resolution=2.0)  # 1.0 gave 12-18k-function blobs
    comms = sorted((c for c in comms if len(c) >= 3), key=len, reverse=True)
    strings = defaultdict(list)
    for f, t in con.execute("select func, text from sref"):
        strings[f].append(t)
    known = dict(con.execute("select ea, name from known")) if con.execute(
        "select 1 from sqlite_master where name='known'").fetchone() else {}
    winpref = {}
    if con.execute("select 1 from sqlite_master where name='xmatch'").fetchone():
        m = sqlite3.connect(f"file:{MAIN}/db/functions.sqlite?mode=ro", uri=True)
        wn = dict(m.execute("select pc_addr, name from functions where name is not null"))
        m.close()
        for w, p_ in con.execute("select win_ea, ps4_ea from xmatch where status != 'candidate'"):
            if w in wn and "_" in wn[w]:
                winpref[p_] = wn[w].split("_")[0]
    simd = {}
    for ea, blob in con.execute("select ea, code from dec where code is not null"):
        c = zlib.decompress(blob).decode()
        n = c.count("_mm")
        if n:
            simd[ea] = n / max(c.count("\n"), 1)
    con.execute("drop table if exists cluster")
    con.execute("create table cluster(ea integer primary key, cid integer)")
    con.execute("drop table if exists cluster_info")
    con.execute("create table cluster_info(cid integer primary key, size integer, bytes integer, area text, "
                "area_scores text, top_strings text, known text, simd real, win_prefixes text)")
    rows = []
    for cid, c in enumerate(comms):
        con.executemany("insert into cluster values(?,?)", [(f, cid) for f in c])
        strs = [t for f in c for t in strings.get(f, ())]
        sc = Counter()
        for t in strs:
            for a, rx in AREA_RE.items():
                if rx.search(t):
                    sc[a] += 1
        area = sc.most_common(1)[0][0] if sc and sc.most_common(1)[0][1] >= 2 else None
        top = [t for t, _ in Counter(strs).most_common(8)]
        kn = sorted(known[f] for f in c if f in known)
        wp = Counter(winpref[f] for f in c if f in winpref)  # subsystem prefixes of named Windows twins
        sd = sum(simd.get(f, 0) for f in c) / len(c)
        con.execute("insert into cluster_info values(?,?,?,?,?,?,?,?,?)",
                    (cid, len(c), sum(size.get(f, 0) for f in c), area, json.dumps(dict(sc.most_common(5))),
                     json.dumps(top), json.dumps(kn), round(sd, 4), json.dumps(dict(wp.most_common(5)))))
        rows.append((cid, len(c), area, dict(sc.most_common(3)), top[:4], kn[:5], round(sd, 3), min(c)))
    con.commit()
    with open(out / "clusters.tsv", "w") as fh:
        fh.write("cid\tsize\tarea\tarea_scores\tsimd_per_line\tfirst_rva\tknown\ttop_strings\n")
        for cid, n, area, sc, top, kn, sd, first in rows:
            fh.write("%d\t%d\t%s\t%s\t%s\t%s\t%s\t%s\n" % (cid, n, area, json.dumps(sc), sd, hex(first), ",".join(kn),
                                                         json.dumps(top)[:300]))
    me = [r for r in rows if r[2] in ("player_ai", "ball_physics", "collision", "animation", "movement", "passing",
                                      "shooting", "goalkeeping", "referee_rules", "input", "camera", "match_state",
                                      "replay")]
    simd_heavy = sorted((r for r in rows if r[6] >= 0.05), key=lambda r: -r[6])[:40]
    with open(out / "me_catalogue.md", "w") as fh:
        fh.write("# Match-engine cluster catalogue (generated by clusters.py; all labels `suggested`)\n\n")
        fh.write("Communities: %d (>= 3 functions), hubs removed: %d. Area = most frequent keyword family in the "
                 "community's referenced strings (>= 2 hits).\n\n" % (len(rows), len(hubs)))
        by = defaultdict(list)
        for r in me:
            by[r[2]].append(r)
        for area in sorted(by):
            fh.write("## %s (%d clusters, %d functions)\n\n" % (area, len(by[area]), sum(r[1] for r in by[area])))
            for cid, n, _a, sc, top, kn, sd, first in sorted(by[area], key=lambda r: -r[1])[:25]:
                fh.write("- cid %d: %d functions, first %s, simd %.3f, scores %s, known %s, strings %s\n" %
                         (cid, n, hex(first), sd, json.dumps(sc), kn, json.dumps(top)[:200]))
            fh.write("\n")
        fh.write("## SIMD-heavy clusters (math / physics / animation candidates)\n\n")
        for cid, n, area, sc, top, kn, sd, first in simd_heavy:
            fh.write("- cid %d: %d functions, first %s, simd %.3f, area %s, strings %s\n" %
                     (cid, n, hex(first), sd, area, json.dumps(top)[:160]))
    print("communities %d, hubs %d, ME-labelled %d, simd-heavy %d" % (len(rows), len(hubs), len(me), len(simd_heavy)))


if __name__ == "__main__":
    main()
