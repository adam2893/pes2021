#!/usr/bin/env python3
"""Create db/functions.sqlite (guide section 7.3) from the pesrecomp catalogue and seed tables.

usage: <pesrecomp>/.venv/bin/python -I src/tools/seed_db.py <PES2021.exe> <pesrecomp> <out.sqlite>

Rebuilds from scratch every run (refuses to overwrite a db that holds non-seed edits).
- functions: one row per catalogued start. Names only from Aoba seeds that resolve to a
  catalogued start, as `probable`. Unknowns keep name NULL (shown as sub_<addr>).
- impl_addr: for a .trace start that is a 5-byte `jmp rel32` into .impdata, the target
  (guide section 6: relocated functions).
- seeds: every imported name/address, including ones that did not resolve, and every
  FootballLife address from RE-INVENTORY.md section 1 tagged build=fl2026, applied=0.
"""
import datetime, hashlib, json, os, re, sqlite3, struct, sys

EXE, PESRECOMP, OUT = sys.argv[1:4]
REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(PESRECOMP, "tools"))
import x64recomp as XR                                              # noqa: E402

PINNED = "58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9"
h = hashlib.sha256()
with open(EXE, "rb") as f:
    for chunk in iter(lambda: f.read(1 << 24), b""):
        h.update(chunk)
assert h.hexdigest() == PINNED, "exe hash mismatch: " + h.hexdigest()

if os.path.exists(OUT):
    old = sqlite3.connect(OUT)
    edited = old.execute("select count(*) from functions where source not in ('aoba','ai') and name is not null").fetchone()[0]
    old.close()
    assert edited == 0, "db holds %d non-seed names; refusing to rebuild" % edited
    os.remove(OUT)

pe = XR.PE(EXE)
now = datetime.date.today().isoformat()
cat = json.load(open(os.path.join(PESRECOMP, "analysis/catalog_cpy-1.07.json")))
assert cat["function_count"] == len(cat["functions"])


def section(va):
    r = va - pe.base
    for s in pe.sections:
        if s["vaddr"] <= r < s["vaddr"] + max(s["vsize"], s["rsize"]):
            return s["name"]
    return None


db = sqlite3.connect(OUT)
db.executescript("""
create table functions (
  pc_addr integer primary key, size integer, section text, catalog_source text,
  impl_addr integer,              -- .impdata body when pc_addr is a relocation stub
  fl2026_addr integer, ps4_addr integer, pes2020_addr integer, pes2015_addr integer,
  name text, summary text, signature text, subsystem text, callers text, callees text,
  confidence text check (confidence in ('confirmed','probable','guess') or confidence is null),
  evidence text, source text, verified_by text,
  port_status text default 'not started', fidelity text, port_src text, updated text);
create table seeds (
  id integer primary key, build text, addr integer, name text, source text, confidence text,
  evidence text, resolved integer, applied integer, note text);
create table meta (key text primary key, value text);
create table data (                 -- globals, constants, tables, strings, and named instruction sites
  addr integer primary key, kind text check (kind in ('global','const','table','string','site')), name text,
  confidence text check (confidence in ('confirmed','probable','guess')), reviewed text, evidence text, batch text);
create table fields (
  struct text, offset integer, size integer, name text, type text,
  confidence text check (confidence in ('confirmed','probable','guess')), evidence text, batch text,
  primary key (struct, offset, name));
""")

# Functions.
trace = next(s for s in pe.sections if s["name"] == ".trace")
tbase = pe.base + trace["vaddr"]
tcode = pe.read(trace["vaddr"], trace["vsize"])
rows, stubs = [], 0
for f in cat["functions"]:
    va, size = f["va"], f["size"]
    sec = section(va)
    impl = None
    if sec == ".trace" and 0 <= va - tbase <= len(tcode) - 5 and tcode[va - tbase] == 0xE9:
        t = va + 5 + struct.unpack_from("<i", tcode, va - tbase + 1)[0]
        if section(t) == ".impdata":
            impl, stubs = t, stubs + 1
    rows.append((va, size, sec, f["source"], impl, now))
db.executemany("insert into functions (pc_addr,size,section,catalog_source,impl_addr,updated) values (?,?,?,?,?,?)", rows)
starts = set(r[0] for r in rows)
impls = set(r[4] for r in rows if r[4])

import glob                                                          # noqa: E402
# Aoba seeds: pesrecomp's parse of the wiki text plus the guide's 7.2 list.
aoba = json.load(open(os.path.join(PESRECOMP, "out/aoba_symbols.json")))
guide = {0x1408CB0B0: "CheckStyleBitmask", 0x140A64030: "CheckStyleAtPosition", 0x1405B7470: "CardDecisionEngine",
         0x1405B7390: "IsDOGSO", 0x1405B6800: "ScoreToSeverity", 0x1405B82E0: "GetFoulThresholds",
         0x14092AF10: "StatModifierPipeline", 0x140512CD0: "EvaluateFatigueThreshold", 0x140A48A10: "GetPlayerData",
         0x140A48A30: "GetTeamData", 0x14050E4A0: "LiveJudge", 0x1405B8000: "CardEventPackager"}
seeds = {int(a, 16): (n, "pesrecomp out/aoba_symbols.json") for a, n in aoba["names"].items()}
for a, n in guide.items():
    seeds.setdefault(a, (n, "guide v3 section 7.2/9.5"))
# Names from the full text of Aoba's wiki PDF that pesrecomp's parse missed (db/seeds/aoba/*.tsv: addr, name, pages).
for path in sorted(glob.glob(os.path.join(REPO, "db/seeds/aoba/*.tsv"))):
    for line in open(path, encoding="utf-8"):
        if line.startswith("#") or not line.strip():
            continue
        addr, name, pages = line.rstrip("\n").split("\t")
        seeds.setdefault(int(addr, 16), (name, "Aoba wiki PDF p.%s (%s)" % (pages, os.path.basename(path))))
named = 0
for a, (n, ev) in sorted(seeds.items()):
    ok = a in starts
    db.execute("insert into seeds (build,addr,name,source,confidence,evidence,resolved,applied,note) values (?,?,?,?,?,?,?,?,?)",
               ("pc", a, n, "aoba", "probable", ev, int(ok), int(ok), None if ok else "not a catalogued start"))
    if ok:
        named += 1
        db.execute("update functions set name=?, confidence='probable', source='aoba', subsystem=?, evidence=? where pc_addr=?",
                   (n, None, json.dumps({"seed": ev}), a))
for a in aoba["unresolved"]:
    a = int(a, 16)
    if a in seeds:
        continue
    db.execute("insert into seeds (build,addr,name,source,confidence,evidence,resolved,applied,note) values (?,?,?,?,?,?,?,?,?)",
               ("pc", a, None, "aoba", "probable", "pesrecomp out/aoba_symbols.json unresolved",
                int(a in starts or a in impls), 0, "wiki address with no name parsed; data symbol or interior address"))

# Reviewed and unreviewed AI naming batches: db/seeds/*.tsv override Aoba names; the Aoba name stays in seeds.
import glob                                                          # noqa: E402
for path in sorted(glob.glob(os.path.join(REPO, "db/seeds/*.tsv"))):
    for line in open(path, encoding="utf-8"):
        if line.startswith("#") or not line.strip():
            continue
        addr, name, conf, reviewed, ev = line.rstrip("\n").split("\t")
        a = int(addr, 16)
        assert a in starts, "%s: %s is not a catalogued start" % (path, addr)
        db.execute("update functions set name=?, confidence=?, source='ai', subsystem=?, evidence=? where pc_addr=?",
                   (name, conf, name.split("_")[0], json.dumps({"batch": os.path.basename(path), "reviewed": reviewed, "note": ev}), a))
        db.execute("insert into seeds (build,addr,name,source,confidence,evidence,resolved,applied,note) values (?,?,?,?,?,?,?,?,?)",
                   ("pc", a, name, "ai", conf, ev, 1, 1, os.path.basename(path)))

# Data and struct seeds: db/seeds/data/*.tsv and db/seeds/structs/*.tsv.
def tsv(pattern):
    for path in sorted(glob.glob(os.path.join(REPO, pattern))):
        for line in open(path, encoding="utf-8"):
            if not line.startswith("#") and line.strip():
                yield os.path.basename(path), line.rstrip("\n").split("\t")


for batch, (addr, kind, name, conf, reviewed, ev) in tsv("db/seeds/data/*.tsv"):
    assert section(int(addr, 16)), "%s: %s is outside the image" % (batch, addr)
    db.execute("insert into data values (?,?,?,?,?,?,?)", (int(addr, 16), kind, name, conf, reviewed, ev, batch))
for batch, (struct_, off, size, name, typ, conf, ev) in tsv("db/seeds/structs/*.tsv"):
    db.execute("insert into fields values (?,?,?,?,?,?,?,?)", (struct_, int(off, 16), int(size, 0), name, typ, conf, ev, batch))

# Port tracking (guide 10.5): every named function is at least 'named'; db/seeds/ports/*.tsv records later stages.
db.execute("update functions set port_status='named' where name is not null")
for batch, (addr, status, fidelity, src, ev) in tsv("db/seeds/ports/*.tsv"):
    assert status in ("named", "reimplemented", "verified", "in host") and fidelity in ("exact", "behavioural", "approximate", "free"), batch
    cur = db.execute("update functions set port_status=?, fidelity=?, port_src=? where pc_addr=? and name is not null",
                     (status, fidelity, src, int(addr, 16)))
    assert cur.rowcount == 1, "%s: %s is not a named function" % (batch, addr)

# FootballLife: RE-INVENTORY.md section 1 table rows. Addresses only; never applied.
inv = open(os.path.join(REPO, "RE-INVENTORY.md"), encoding="utf-8").read().split("\n## 2.")[0]
fl = 0
for line in inv.splitlines():
    if not line.startswith("|") or line.startswith("|---"):
        continue
    cells = [c.strip() for c in line.strip("|").split("|")]
    for a in re.findall(r"0x14[0-9a-fA-F]{7}\b", cells[0]):
        db.execute("insert into seeds (build,addr,name,source,confidence,evidence,resolved,applied,note) values (?,?,?,?,?,?,?,?,?)",
                   ("fl2026", int(a, 16), None, "footballlife", "probable", " | ".join(cells)[:500],
                    int(int(a, 16) in starts), 0,
                    "FL_2026.exe address; resolved=1 means it is also a catalogued start in my exe "
                    "(FINDINGS 2026-11-02 FL check); not applied"))
        fl += 1

meta = {"exe_sha256": PINNED, "catalog": "pesrecomp analysis/catalog_cpy-1.07.json", "built": now,
        "functions": str(len(rows)), "impdata_stubs": str(stubs), "aoba_named": str(named), "fl2026_seeds": str(fl),
        "data_named": str(db.execute("select count(*) from data").fetchone()[0]),
        "fields": str(db.execute("select count(*) from fields").fetchone()[0])}
db.executemany("insert into meta values (?,?)", meta.items())
db.commit()
print(json.dumps(meta, indent=1))
unres = db.execute("select printf('0x%x',addr), name from seeds where source='aoba' and name is not null and resolved=0").fetchall()
print("aoba named seeds not at a catalogued start:", unres)
