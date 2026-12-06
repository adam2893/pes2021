#!/usr/bin/env python3
"""Fail when FINDINGS.md cites a game address that has no name and no skip reason.

usage: python3 -I src/tools/check_names.py [repo]      (exit 0 ok, 1 gaps, 77 no db)

An address is covered when it is a named function, the .impdata body of a named stub,
a row in the data table, or listed in db/seeds/skip/*.tsv. The db is rebuilt from the
seed TSVs by seed_db.py; a db older than any seed file fails, so stale results never pass.
"""
import glob, os, re, sqlite3, sys

REPO = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DB = os.path.join(REPO, "db/functions.sqlite")
if not os.path.exists(DB):
    print("check_names: skipped (db/functions.sqlite not built)")
    sys.exit(77)

seeds = [p for p in glob.glob(os.path.join(REPO, "db/seeds/**/*.tsv"), recursive=True)
         if os.sep + "ps4" + os.sep not in p]  # PS4 namespace is not in the db (validated below instead)
stale = [os.path.relpath(p, REPO) for p in seeds if os.path.getmtime(p) > os.path.getmtime(DB)]
if stale:
    print("check_names: db older than %s; rerun seed_db.py then classify_relocated.py" % ", ".join(stale))
    sys.exit(1)

db = sqlite3.connect(DB)
covered = set()
for a, impl in db.execute("select pc_addr, impl_addr from functions where name is not null"):
    covered.add(a)
    if impl:
        covered.add(impl)
covered.update(a for (a,) in db.execute("select addr from data"))
for p in glob.glob(os.path.join(REPO, "db/seeds/skip/*.tsv")):
    for line in open(p, encoding="utf-8"):
        if line.strip() and not line.startswith("#"):
            covered.add(int(line.split("\t")[0], 16))

text = open(os.path.join(REPO, "FINDINGS.md"), encoding="utf-8").read()
cited = sorted(set(int(a, 16) for a in re.findall(r"\b0x14[0-9a-fA-F]{7}\b", text)))
gaps = [a for a in cited if a not in covered]
for a in gaps:
    print("unnamed: 0x%x" % a)
print("check_names: %d cited, %d covered, %d gaps" % (len(cited), len(cited) - len(gaps), len(gaps)))

# Every probe hook in tests/behaviour/probes.tsv must have a signature (db/sigs.tsv) so the DLL can resolve it.
sigs = set()
sig_path = os.path.join(REPO, "db/sigs.tsv")
if os.path.exists(sig_path):
    sigs = {l.split("\t")[1] for l in open(sig_path, encoding="utf-8") if l.strip() and not l.startswith("#")}
bad_probes = []
for line in open(os.path.join(REPO, "tests/behaviour/probes.tsv"), encoding="utf-8"):
    if line.strip() and not line.startswith("#"):
        pid, hook = line.split("\t")[:2]
        if hook not in sigs:
            bad_probes.append(pid)
            print("probe %s: hook %s has no signature in db/sigs.tsv" % (pid, hook))
# PS4 research namespace (db/seeds/ps4/*.tsv): separate confidences, never Windows addresses on the PS4 side.
CONF, EQ = {"confirmed", "probable", "guess"}, {"confirmed", "probable", "guess", "none"}
bad_ps4 = []
for p in glob.glob(os.path.join(REPO, "db/seeds/ps4/*.tsv")):
    for n, line in enumerate(open(p, encoding="utf-8"), 1):
        if not line.strip() or line.startswith("#"):
            continue
        f = line.rstrip("\n").split("\t")
        ok = (len(f) == 7 and re.fullmatch(r"0x[0-9a-fA-F]+", f[0]) and int(f[0], 16) < 0x10000000
              and f[2] in CONF and f[4] in EQ and f[5] in EQ
              and (f[3] == "-" or re.fullmatch(r"0x14[0-9a-fA-F]{7}", f[3]))
              and (f[3] != "-" or (f[4] == "none" and f[5] == "none"))
              and not (f[5] != "none" and f[4] == "none"))
        if not ok:
            bad_ps4.append("%s:%d" % (os.path.relpath(p, REPO), n))
            print("ps4 seed row invalid: %s:%d" % (os.path.relpath(p, REPO), n))
sys.exit(1 if gaps or bad_probes or bad_ps4 else 0)
