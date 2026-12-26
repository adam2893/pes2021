#!/usr/bin/env python3
"""Build the search layer of the enrichment reference (Stage C) and import project knowledge (Stage D).

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/build_index.py <ps4_ref.sqlite> [--only-new]

Adds to the reference sqlite, never touching the exported rows:
  code_fts   FTS5 over the original pseudocode (contentless; rowid = function ea; text stays zlib'd in dec.code).
             Identifiers keep '_' so names, sub_XXXX and hex constants are whole tokens.
  norm       per function: hash of the normalised pseudocode (exact duplicates) and a 64-bit simhash of its token
             3-grams (near duplicates). Normalisation drops variable numbering (v12 -> v, a3 -> a), addresses in
             auto names (sub_1B4EC50 -> sub_, dword_.. -> g_), labels and comments; constants and calls stay.
  known      PS4 identities from db/seeds/ps4/*.tsv with their three confidences (identity, Windows equivalence,
             behaviour) and evidence, plus the Windows name of the counterpart from db/functions.sqlite.
  meta       index build record.
--only-new indexes only functions whose dec row is newer than the last build (incremental).
"""
import hashlib
import json
import re
import sqlite3
import sys
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import MAIN  # noqa: E402

REPO = Path(__file__).resolve().parents[3]
MAIN_DB = Path(MAIN, "db/functions.sqlite")  # shared names db, opened read-only
MAIN_SEEDS = Path(MAIN, "db/seeds/ps4")  # main checkout (master): current project knowledge
RE_VAR = re.compile(r"\b([va])\d+\b")
RE_AUTO = re.compile(r"\b(sub|loc|locret|j_sub|nullsub)_[0-9A-F]+\b")
RE_DATA = re.compile(r"\b(dword|qword|word|byte|unk|off|stru|xmmword|ymmword|flt|dbl|asc|a[A-Z]\w*?)_[0-9A-F]{4,}\b")
RE_LABEL = re.compile(r"\bLABEL_\d+\b")
RE_COMMENT = re.compile(r"//[^\n]*")
RE_TOK = re.compile(r"[A-Za-z_][A-Za-z0-9_]*|0x[0-9A-Fa-f]+|\d+(?:\.\d+)?|==|!=|<=|>=|<<|>>|&&|\|\||->|[-+*/%&|^~!<>=?:;,(){}\[\]]")


def normalise(code: str) -> str:
    code = RE_COMMENT.sub("", code)
    code = RE_VAR.sub(r"\1", code)
    code = RE_AUTO.sub(r"\1_", code)
    code = RE_DATA.sub("g_", code)
    code = RE_LABEL.sub("LABEL", code)
    return " ".join(RE_TOK.findall(code))


def simhash(tokens) -> int:
    import numpy as np  # lazy: repro_check imports normalise() inside the IDA venv, which has no numpy
    if len(tokens) < 3:
        return 0
    hs = b"".join(hashlib.blake2b(" ".join(tokens[i:i + 3]).encode(), digest_size=8).digest()
                  for i in range(len(tokens) - 2))
    bits = np.unpackbits(np.frombuffer(hs, dtype=np.uint8).reshape(-1, 8), axis=1, bitorder="little")
    votes = bits.sum(axis=0, dtype=np.int64) * 2 - bits.shape[0]
    v = int(np.packbits(votes > 0, bitorder="little").view("<u8")[0])
    return v - (1 << 64) if v >= 1 << 63 else v


def import_seeds(con):
    con.execute("drop table if exists known")
    con.execute("""create table known(ea integer, name text, identity_conf text, win_ea integer, win_name text,
                   equivalence_conf text, behaviour_conf text, evidence text, source text)""")
    names = {}
    if MAIN_DB.exists():
        m = sqlite3.connect("file:%s?mode=ro" % MAIN_DB, uri=True)
        names = {a: (n, c) for a, n, c in m.execute("select pc_addr, name, confidence from functions where name is not null")}
        m.close()
    rows = 0
    for tsv in sorted((MAIN_SEEDS).glob("*.tsv")):
        for line in tsv.read_text().splitlines():
            if not line.strip() or line.startswith("#"):
                continue
            c = line.split("\t")
            win = int(c[3], 16) if c[3].strip().startswith("0x") else None
            con.execute("insert into known values(?,?,?,?,?,?,?,?,?)",
                        (int(c[0], 16), c[1], c[2], win, names.get(win, (None,))[0], c[4], c[5], c[6] if len(c) > 6 else "",
                         tsv.name))
            rows += 1
    return rows


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    ref = sys.argv[1]
    only_new = "--only-new" in sys.argv
    con = sqlite3.connect(ref)
    con.execute("pragma journal_mode=wal")
    con.execute("create virtual table if not exists code_fts using fts5(code, content='', tokenize=\"unicode61 tokenchars '_'\")")
    con.execute("create table if not exists norm(ea integer primary key, nhash text, simhash integer, ntok integer)")
    con.execute("create table if not exists meta(k text primary key, v text)")
    last = con.execute("select v from meta where k='index'").fetchone()
    since = json.loads(last[0])["ts"] if (only_new and last) else ""
    t0, n = time.time(), 0
    rows = con.execute("select ea, code from dec where code is not null and ts > ? order by ea", (since,)).fetchall()
    for ea, blob in rows:
        code = zlib.decompress(blob).decode()
        if only_new:  # contentless FTS: delete needs the old text; re-adding the same rowid replaces nothing, so skip known
            if con.execute("select 1 from norm where ea=?", (ea,)).fetchone():
                continue
        con.execute("insert into code_fts(rowid, code) values(?,?)", (ea, code))
        toks = normalise(code).split()
        con.execute("insert or replace into norm values(?,?,?,?)",
                    (ea, hashlib.sha1(" ".join(toks).encode()).hexdigest()[:16], simhash(toks), len(toks)))
        n += 1
        if n % 10000 == 0:
            con.commit()
            print("indexed %d %.0fs" % (n, time.time() - t0), flush=True)
    seeds = import_seeds(con)
    con.execute("create index if not exists norm_h on norm(nhash)")
    con.execute("insert or replace into meta values('index', ?)",
                (json.dumps({"ts": time.strftime("%Y-%m-%dT%H:%M:%S"), "indexed": n, "seeds": seeds,
                             "seconds": round(time.time() - t0)}),))
    con.commit()
    print("index: %d functions, %d seed rows, %.0fs" % (n, seeds, time.time() - t0))


if __name__ == "__main__":
    main()
