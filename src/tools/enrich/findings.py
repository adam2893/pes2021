"""Load curated static findings into the work reference: tables finding, ucall, rtti_reviewed.

usage: python3 -I src/tools/enrich/findings.py <ps4_work.sqlite> <findings_dir>
       python3 -I src/tools/enrich/findings.py selftest

<findings_dir> (private-reference/enrichment/findings/) holds hand-written TSVs, one row per claim, written by the
session that read the code; this loader only validates and imports them (tables are replaced on every load):
  findings.tsv       id, topic, platform, claim, addresses, ps4_identity, win_equivalence, behaviour, static_chain,
                     source. Confidences: confirmed | probable | guess | n/a. Runtime is not part of this workstream
                     (README section 0) and is not recorded.
  ucall.tsv          unresolved indirect calls: site, object_source, slot, candidates, status, source.
  rtti_reviewed.tsv  class identities established by reading (not by rtti_map's automatic families): ps4_vtable,
                     win_vtable, class, confidence, evidence, source. rtti_map uses them as family `reviewed`.
"""
import os, sqlite3, sys

CONF = {"confirmed", "probable", "guess", "n/a"}
SPEC = {
    "findings.tsv": ("finding", ["id", "topic", "platform", "claim", "addresses", "ps4_identity", "win_equivalence",
                                 "behaviour", "static_chain", "source"]),
    "ucall.tsv": ("ucall", ["site", "object_source", "slot", "candidates", "status", "source"]),
    "rtti_reviewed.tsv": ("rtti_reviewed", ["ps4_vtable", "win_vtable", "class", "confidence", "evidence", "source"]),
}


def read(path, cols):
    rows = []
    for n, line in enumerate(open(path), 1):
        if line.startswith("#") or not line.strip():
            continue
        c = line.rstrip("\n").split("\t")
        if len(c) != len(cols):
            raise SystemExit(f"{path}:{n}: {len(c)} fields, expected {len(cols)}")
        d = dict(zip(cols, c))
        for k in ("ps4_identity", "win_equivalence", "behaviour", "confidence"):
            if k in d and d[k] not in CONF:
                raise SystemExit(f"{path}:{n}: {k}={d[k]!r} not in {sorted(CONF)}")
        if "static_chain" in d and d["static_chain"] not in ("partial", "complete"):
            raise SystemExit(f"{path}:{n}: static_chain must be partial or complete")
        for k in ("ps4_vtable", "win_vtable"):
            if k in d:
                d[k] = int(d[k], 16)
        rows.append(d)
    return rows


def load(work, d):
    w = sqlite3.connect(work)
    for fname, (table, cols) in SPEC.items():
        p = os.path.join(d, fname)
        rows = read(p, cols) if os.path.exists(p) else []
        w.execute(f"drop table if exists {table}")
        w.execute(f"create table {table}({', '.join(cols)})")
        w.executemany(f"insert into {table} values({','.join('?' * len(cols))})", [tuple(r[c] for c in cols) for r in rows])
        print(f"{table}: {len(rows)} rows")
    w.commit()


def selftest():
    import tempfile
    d = tempfile.mkdtemp()
    with open(os.path.join(d, "rtti_reviewed.tsv"), "w") as f:
        f.write("# h\n0x10\t0x140000000\tns::C\tprobable\tread\tnotes\n")
    with open(os.path.join(d, "findings.tsv"), "w") as f:
        f.write("X1\tt\tps4\tclaim\t0x1\tconfirmed\tn/a\tn/a\tcomplete\tsrc\n")
    db = os.path.join(d, "w.sqlite")
    load(db, d)
    c = sqlite3.connect(db)
    assert c.execute("select ps4_vtable, class from rtti_reviewed").fetchone() == (16, "ns::C")
    assert c.execute("select count(*) from ucall").fetchone()[0] == 0
    with open(os.path.join(d, "findings.tsv"), "w") as f:
        f.write("X1\tt\tps4\tclaim\t0x1\tsure\tn/a\tn/a\tcomplete\tsrc\n")
    try:
        load(db, d)
        raise AssertionError("bad confidence accepted")
    except SystemExit:
        pass
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif len(a) == 2:
        load(*a)
    else:
        raise SystemExit(__doc__)
