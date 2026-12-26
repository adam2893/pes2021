#!/usr/bin/env python3
"""Atomic publication of the PS4 reference for readers (requirement 7 of the fourth message).

usage: python3 src/tools/enrich/publish.py [<work.sqlite>] [<published.sqlite>]
       defaults: private-reference/enrichment/ps4_work.sqlite -> private-reference/enrichment/ps4_ref.sqlite

The enrichment tools write to the working database (WAL mode, long rebuilds). Readers (src/tools/ps4ref.py,
ref.py) open the published file. Publication: SQLite online backup of the working database into
<published>.tmp (a consistent snapshot even while a writer is active), switch the copy to rollback-journal mode
(so a stale <published>-wal left by an old reader is never applied to the new file), PRAGMA quick_check, record
meta 'published', then os.replace() onto the published name. A reader that already has the old file open keeps
reading the old inode; new readers see only complete snapshots. The published schema only ever gains tables or
columns (backward-compatible for older ps4ref.py, which checks for optional tables before using them).
"""
import json
import os
import sqlite3
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import PRIVATE  # noqa: E402

E = Path(PRIVATE, "enrichment")


def main():
    work = Path(sys.argv[1]) if len(sys.argv) > 1 else E / "ps4_work.sqlite"
    pub = Path(sys.argv[2]) if len(sys.argv) > 2 else E / "ps4_ref.sqlite"
    if work.resolve() == pub.resolve():
        raise SystemExit("work and published paths must differ")
    tmp = pub.with_name(pub.name + ".tmp")
    if tmp.exists():
        tmp.unlink()
    t0 = time.time()
    src = sqlite3.connect("file:%s?mode=ro" % work, uri=True)
    dst = sqlite3.connect(tmp)
    src.backup(dst)
    src.close()
    dst.execute("pragma journal_mode=delete")
    ok = dst.execute("pragma quick_check").fetchone()[0]
    if ok != "ok":
        dst.close()
        tmp.unlink()
        raise SystemExit("quick_check failed on the snapshot: %s (nothing published)" % ok)
    dst.execute("create table if not exists meta(k text primary key, v text)")
    dst.execute("insert or replace into meta values('published', ?)", (json.dumps(
        {"ts": time.strftime("%Y-%m-%dT%H:%M:%S"), "from": str(work), "seconds": round(time.time() - t0)}),))
    dst.commit()
    dst.close()
    os.replace(tmp, pub)
    print("published %s (%.0f MB) in %.0fs" % (pub, pub.stat().st_size / 2 ** 20, time.time() - t0))


if __name__ == "__main__":
    main()
