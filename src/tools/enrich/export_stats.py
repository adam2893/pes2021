#!/usr/bin/env python3
"""Export progress, throughput, completion estimate, storage and memory (read-only on the reference).

usage: python3 src/tools/enrich/export_stats.py [<ps4_ref.sqlite>] [--sample] [--loop SECONDS --for SECONDS]

Prints: rows per status; throughput over the last 10 and 60 minutes and the rolling completion estimate; time per
function split into ordinary and large functions (by byte size once the inventory exists, else by pseudocode lines);
storage of the reference, its WAL and the work copy's unpacked components (APFS clones share blocks only until they
diverge, so unpacked files and new sqlite pages are real usage); exporter RSS and system free memory.
--sample appends one line to export_stats.tsv next to the reference; --loop repeats it (bounded by --for).
"""
import os
import sqlite3
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import PRIVATE  # noqa: E402

REF = f"{PRIVATE}/enrichment/ps4_ref.sqlite"
TOTAL_FALLBACK = 169609  # IDA function count of the canonical PS4 database (docs/ida-ghidra-assessment.md 20)
LARGE_BYTES, LARGE_LINES = 4096, 400


def mb(p):
    return os.path.getsize(p) / 2 ** 20 if os.path.exists(p) else 0.0


def sample(ref):
    con = sqlite3.connect("file:%s?mode=ro" % ref, uri=True)
    st = dict(con.execute("select status, count(*) from dec where ea in (select ea from func) group by status").fetchall())
    done = sum(st.values())
    total = con.execute("select count(*) from func").fetchone()[0] or TOTAL_FALLBACK
    total = max(total, TOTAL_FALLBACK)
    now = time.strftime("%Y-%m-%dT%H:%M:%S")
    rate = {}
    for mins in (10, 60):
        t = time.strftime("%Y-%m-%dT%H:%M:%S", time.localtime(time.time() - 60 * mins))
        rate[mins] = con.execute("select count(*) from dec where ts > ?", (t,)).fetchone()[0] / (60.0 * mins)
    has_inv = con.execute("select count(*) from func").fetchone()[0] > 0
    if has_inv:
        q = ("select case when f.size >= %d then 'large' else 'ordinary' end, count(*), avg(d.ms), max(d.ms), "
             "sum(d.status in ('ok','partial')) from dec d join func f using(ea) group by 1" % LARGE_BYTES)
    else:
        q = ("select case when coalesce(lines,0) >= %d then 'large' else 'ordinary' end, count(*), avg(ms), max(ms), "
             "sum(status in ('ok','partial')) from dec group by 1" % LARGE_LINES)
    bands = {b: (n, a, m, u) for b, n, a, m, u in con.execute(q)}
    con.close()
    d = Path(ref).parent / "db"
    unpacked = sum(mb(p) for p in d.glob("eboot_work.*") if p.suffix != ".i64")
    rss = 0
    try:
        out = subprocess.run(["ps", "-axo", "rss,command"], capture_output=True, text=True).stdout
        rss = sum(int(l.split()[0]) for l in out.splitlines()[1:] if "ps4_export.py" in l and "timeout" not in l) / 1024
    except Exception:
        pass
    free = subprocess.run(["memory_pressure"], capture_output=True, text=True).stdout
    free = next((l.split(":")[1].strip() for l in free.splitlines() if "free percentage" in l), "?")
    eta_h = (total - done) / rate[60] / 3600 if rate[60] > 0 else None
    return {"ts": now, "done": done, "total": total, "status": st, "rate10": rate[10], "rate60": rate[60],
            "eta_h": eta_h, "bands": bands, "band_basis": "bytes>=%d" % LARGE_BYTES if has_inv else "lines>=%d" % LARGE_LINES,
            "ref_mb": mb(ref), "wal_mb": mb(ref + "-wal"), "unpacked_mb": unpacked, "rss_mb": rss, "free": free}


def show(s):
    print("%s  %d/%d (%.1f%%)  status %s" % (s["ts"], s["done"], s["total"], 100 * s["done"] / s["total"], s["status"]))
    print("rate %.1f/s (10 min)  %.1f/s (60 min)  ETA %s" % (s["rate10"], s["rate60"],
                                                          "%.1f h" % s["eta_h"] if s["eta_h"] else "n/a"))
    for b, (n, a, m, u) in sorted(s["bands"].items()):
        print("  %-8s n=%d usable=%d mean %.0f ms max %.0f ms (%s)" % (b, n, u, a or 0, m or 0, s["band_basis"]))
    print("storage: ref %.0f MB  wal %.0f MB  unpacked work copy %.0f MB;  exporter RSS %.0f MB; free memory %s" %
          (s["ref_mb"], s["wal_mb"], s["unpacked_mb"], s["rss_mb"], s["free"]))


def main():
    a = sys.argv[1:]
    ref = next((x for x in a if x.endswith(".sqlite")), REF)
    loop = int(a[a.index("--loop") + 1]) if "--loop" in a else 0
    until = time.time() + (int(a[a.index("--for") + 1]) if "--for" in a else 0)
    tsv = Path(ref).parent / "export_stats.tsv"
    while True:
        s = sample(ref)
        if "--sample" in a or loop:
            new = not tsv.exists()
            with open(tsv, "a") as fh:
                if new:
                    fh.write("ts\tdone\ttotal\trate10\trate60\teta_h\tref_mb\twal_mb\tunpacked_mb\trss_mb\tfree\n")
                fh.write("%s\t%d\t%d\t%.2f\t%.2f\t%s\t%.0f\t%.0f\t%.0f\t%.0f\t%s\n" % (
                    s["ts"], s["done"], s["total"], s["rate10"], s["rate60"],
                    "%.2f" % s["eta_h"] if s["eta_h"] else "", s["ref_mb"], s["wal_mb"], s["unpacked_mb"], s["rss_mb"],
                    s["free"]))
        if not loop or time.time() + loop > until:
            break
        time.sleep(loop)
    show(s)


if __name__ == "__main__":
    main()
