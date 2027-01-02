"""Curated tables of the PS4 reference: dump to TSV (backed up) and re-import after a rebuild.

usage: python3 -I src/tools/enrich/curated.py export <ps4_work.sqlite> <out_dir>
       python3 -I src/tools/enrich/curated.py import <ps4_work.sqlite> <in_dir>
       python3 -I src/tools/enrich/curated.py selftest

The reference databases are excluded from the Gitea backup as regenerable, but these tables were filled by reviews,
agent proposals and measurements across sessions and cannot be recomputed from the binaries: anchor_reviewed (blind
anchor reviews and table-byte corroborations; match.py seeds from it), xreview (blind matcher reviews), suggest,
suggest_rejected, suggest_batch, suggest_grade (agent name proposals, never used for matching), repro and typebench
(recorded measurements). export writes one TSV per table with its CREATE statement and a row count; import recreates each
table exactly (refusing a file whose row count does not match). Run export after every session that adds reviews
(refresh.sh does) and import in rebuild.sh before the matcher.
"""
import base64, json, os, sqlite3, sys

TABLES = ("anchor_reviewed", "xreview", "suggest", "suggest_rejected", "suggest_batch", "suggest_grade", "repro",
          "typebench")


def enc(v):
    if v is None:
        return "\\N"
    if isinstance(v, bytes):
        return "b64:" + base64.b64encode(v).decode()
    return json.dumps(v) if not isinstance(v, str) else json.dumps(v)


def dec(s):
    if s == "\\N":
        return None
    if s.startswith("b64:"):
        return base64.b64decode(s[4:])
    return json.loads(s)


def export(work, out):
    c = sqlite3.connect(f"file:{work}?mode=ro", uri=True)
    os.makedirs(out, exist_ok=True)
    have = {r[0]: r[1] for r in c.execute("select name, sql from sqlite_master where type='table'")}
    total = {}
    for t in TABLES:
        if t not in have:
            continue
        rows = c.execute("select * from %s" % t).fetchall()
        with open(os.path.join(out, t + ".tsv"), "w") as fh:
            fh.write("#sql\t" + json.dumps(have[t]) + "\n#rows\t%d\n" % len(rows))
            for r in rows:
                fh.write("\t".join(enc(v) for v in r) + "\n")
        total[t] = len(rows)
    print("exported", total)


def import_(work, src):
    c = sqlite3.connect(work)
    total = {}
    for t in TABLES:
        p = os.path.join(src, t + ".tsv")
        if not os.path.exists(p):
            continue
        lines = open(p).read().split("\n")
        sql = json.loads(lines[0].split("\t", 1)[1])
        n = int(lines[1].split("\t", 1)[1])
        rows = [tuple(dec(x) for x in l.split("\t")) for l in lines[2:] if l]
        if len(rows) != n:
            raise SystemExit("%s: %d rows, header says %d" % (p, len(rows), n))
        c.execute("drop table if exists %s" % t)
        c.execute(sql)
        if rows:
            c.executemany("insert into %s values(%s)" % (t, ",".join("?" * len(rows[0]))), rows)
        total[t] = n
    c.commit()
    print("imported", total)


def selftest():
    import tempfile
    d = tempfile.mkdtemp()
    a, b = os.path.join(d, "a.sqlite"), os.path.join(d, "b.sqlite")
    c = sqlite3.connect(a)
    c.execute("create table xreview(win_ea integer, ps4_ea integer, verdict text, reason text)")
    c.executemany("insert into xreview values(?,?,?,?)", [(1, 2, "same", "tab\there"), (3, None, "unsure", "line\nbreak")])
    c.execute("create table suggest(ea integer, code blob)")
    c.execute("insert into suggest values(5, ?)", (b"\x00\x01",))
    c.commit()
    export(a, os.path.join(d, "out"))
    import_(b, os.path.join(d, "out"))
    x = sqlite3.connect(b)
    assert x.execute("select * from xreview order by win_ea").fetchall() == [(1, 2, "same", "tab\there"), (3, None, "unsure", "line\nbreak")]
    assert x.execute("select * from suggest").fetchall() == [(5, b"\x00\x01")]
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif a[:1] == ["export"] and len(a) == 3:
        export(*a[1:])
    elif a[:1] == ["import"] and len(a) == 3:
        import_(*a[1:])
    else:
        raise SystemExit(__doc__)
