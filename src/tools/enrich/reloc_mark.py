#!/usr/bin/env python3
"""Mark indirect references whose pointer slot is an ELF relocation (requirement 4, relocation awareness).

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/reloc_mark.py <ps4_ref.sqlite> [<eboot.elf>]

The PS4 IDA loader records no fixups, so indirect_refs.py could only range-check slot values. This reads the
R_X86_64_RELATIVE entries straight from the ELF's SCE dynamic tables (same parse as
private-reference/ps4-assess/ps4_post.py, which verified all 230,264 against the database), then sets
iref.reloc = 1 when the chain's last slot is a relocation target (pointer certain) and 0 otherwise (value looked
like a pointer but no relocation: possibly an integer or a hash). ptable gains reloc_slots.
"""
import hashlib
import importlib.util
import json
import sqlite3
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import PRIVATE  # noqa: E402

ELF = f"{PRIVATE}/pesrecomp/out/ps4/eboot.elf"
SHA = "d71d00c17b0dc63bae7df18f949c03052e4c5da847e3fc955eb5d1d4488dc0ed"


def relative_slots(b):
    spec = importlib.util.spec_from_file_location("imp", Path(__file__).resolve().parents[1] / "ida_import_ps4.py")
    imp = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imp)
    ph = imp.phdrs(b)
    dld = [p for p in ph if p[0] == 0x61000000][0][2]
    dynp = [p for p in ph if p[0] == 2][0]
    tags = {}
    for i in range(dynp[5] // 16):
        t, v = struct.unpack_from("<qQ", b, dynp[2] + 16 * i)
        tags.setdefault(t & 0xFFFFFFFF, v)
    out = set()
    for i in range(tags[0x61000031] // 24):
        off, info, _add = struct.unpack_from("<QQq", b, dld + tags[0x6100002F] + 24 * i)
        if info & 0xFFFFFFFF == 8:
            out.add(off)
    return out


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    ref, elf = sys.argv[1], (sys.argv[2] if len(sys.argv) > 2 else ELF)
    b = open(elf, "rb").read()
    if hashlib.sha256(b).hexdigest() != SHA:
        raise SystemExit("refusing: not the pinned PS4 ELF")
    rel = relative_slots(b)
    con = sqlite3.connect(ref, timeout=300)
    rows = con.execute("select rowid, chain from iref").fetchall()
    upd = []
    for rid, chain in rows:
        base, off = json.loads(chain)[-1].split("+")
        upd.append((1 if int(base, 16) + int(off) in rel else 0, rid))
    con.executemany("update iref set reloc=? where rowid=?", upd)
    cols = [r[1] for r in con.execute("pragma table_info(ptable)")]
    if "reloc_slots" not in cols:
        con.execute("alter table ptable add column reloc_slots integer")
    tabs = con.execute("select tab, slots from ptable").fetchall()
    con.executemany("update ptable set reloc_slots=? where tab=?",
                    [(sum(1 for i in range(n) if (t & 0xFFFFFFFFFFFFFFFF) + 8 * i in rel), t) for t, n in tabs])
    con.commit()
    print("R_X86_64_RELATIVE slots %d; iref rows %d, reloc-backed %d" % (len(rel), len(upd), sum(u[0] for u in upd)))
    print(con.execute("select kind, sum(reloc), count(*) from iref group by kind").fetchall())


if __name__ == "__main__":
    main()
